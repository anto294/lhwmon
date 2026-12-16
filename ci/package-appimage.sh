#!/usr/bin/env bash
# Packages a built lhwmon binary into an AppImage using linuxdeploy + its Qt
# plugin, which resolve and bundle every shared library and Qt plugin the
# binary actually needs. Build on the oldest distro you want to support
# (CI uses Ubuntu 24.04): the AppImage runs on systems with that glibc or newer.
set -euo pipefail

exe="$1"       # path to the built executable, e.g. build/lhwmon
arch="$2"      # x86_64 or aarch64 (linuxdeploy release arch suffix)
out_name="$3"  # AppImage base name, e.g. lhwmon-linux-x86_64

repo_root="$(pwd)"

# Nested AppImages (linuxdeploy) can't rely on FUSE in a CI container: this
# makes the AppImage runtime extract-and-run itself instead of mounting.
export APPIMAGE_EXTRACT_AND_RUN=1

workdir="$(mktemp -d)"
trap 'rm -rf "$workdir"' EXIT
appdir="$workdir/AppDir"
mkdir -p "$appdir/usr/bin" "$appdir/usr/share/lhwmon" dist

cp "$exe" "$appdir/usr/bin/"
# The privileged helper sits next to the app: pkexec runs "<AppImage>
# --helper", which mounts its own copy and execs usr/bin/lhwmon-helper.
helper="$(dirname "$exe")/lhwmon-helper"
cp "$helper" "$appdir/usr/bin/"

# The same desktop entry and AppStream metadata the system packages install.
app_id="io.github.anto294.lhwmon"
mkdir -p "$appdir/usr/share/metainfo"
cp "$repo_root/packaging/linux/$app_id.metainfo.xml" "$appdir/usr/share/metainfo/"
cp "$repo_root/img/icon/256.png" "$workdir/$app_id.png"
for size in 16 32 48 64 128 256 512; do
  theme_dir="$appdir/usr/share/icons/hicolor/${size}x${size}/apps"
  mkdir -p "$theme_dir"
  cp "$repo_root/img/icon/${size}.png" "$theme_dir/$app_id.png"
done
mkdir -p "$appdir/usr/share/icons/hicolor/scalable/apps"
cp "$repo_root/resources/icons/app.svg" "$appdir/usr/share/icons/hicolor/scalable/apps/$app_id.svg"

# Device names (GPU model, USB devices, ...) come from pci.ids and usb.ids.
# Distros keep them in different places and minimal installs may lack them,
# so the AppImage carries the build machine's copies as a fallback (the app
# prefers the system's own, which are usually newer). Looked up at
# usr/share/lhwmon/{pci,usb}.ids.
for name in pci.ids usb.ids; do
  for ids in /usr/share/hwdata/$name /usr/share/misc/$name /var/lib/usbutils/$name; do
    if [ -f "$ids" ]; then
      cp "$ids" "$appdir/usr/share/lhwmon/$name"
      break
    fi
  done
done

tools_dir="${LINUXDEPLOY_CACHE_DIR:-$workdir/tools}"
mkdir -p "$tools_dir"
[ -x "$tools_dir/linuxdeploy" ] || curl -fL -o "$tools_dir/linuxdeploy" \
  "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-${arch}.AppImage"
[ -x "$tools_dir/linuxdeploy-plugin-qt" ] || curl -fL -o "$tools_dir/linuxdeploy-plugin-qt" \
  "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-${arch}.AppImage"
chmod +x "$tools_dir"/linuxdeploy*

# linuxdeploy-plugin-qt bundles only the xcb platform plugin by default: on
# a Wayland session Qt would then fall back to XWayland. Bundle the Wayland
# plugins too when the build machine has them (Qt <= 6.6 ships
# libqwayland-egl.so + libqwayland-generic.so, newer Qt a single libqwayland.so).
qmake_bin="$(command -v qmake6 || command -v qmake || true)"
if [ -n "$qmake_bin" ]; then
  export QMAKE="$qmake_bin"
  qt_plugins_dir="$("$qmake_bin" -query QT_INSTALL_PLUGINS)"
  wayland_plugins="$(find "$qt_plugins_dir/platforms" -maxdepth 1 -name 'libqwayland*.so' -printf '%f;' 2>/dev/null || true)"
  if [ -n "$wayland_plugins" ]; then
    echo "Bundling Wayland platform plugins: ${wayland_plugins%;}"
  fi
  # And the one without a screen: lhwmon names it to whoever runs --report,
  # --screenshot or --serve on a machine that has none.
  export EXTRA_PLATFORM_PLUGINS="${wayland_plugins}libqoffscreen.so"

  # Desktop installs often carry third-party Qt plugins: KDE's
  # kimageformats alone pulls in OpenEXR, libaom, libheif, ... (tens of MB
  # the app never uses, and some with optional libraries missing, on which
  # linuxdeploy-plugin-qt aborts). Give the plugin a mirror of the plugin
  # dir (symlinks, nothing copied) that keeps only Qt's own image format and
  # icon engine plugins (libq*.so: SVG, PNG, ...) and drops anything with an
  # unresolved dependency, through a qmake wrapper that reports the mirror
  # as QT_INSTALL_PLUGINS.
  filtered="$workdir/qt-plugins"
  skipped=""
  while IFS= read -r -d '' so; do
    rel="${so#"$qt_plugins_dir"/}"
    case "$rel" in
      imageformats/libq*.so | iconengines/libq*.so) ;;
      imageformats/* | iconengines/*) continue ;;
    esac
    if ldd "$so" 2>/dev/null | grep "not found" >/dev/null; then
      skipped="$skipped $rel"
      continue
    fi
    mkdir -p "$filtered/$(dirname "$rel")"
    ln -s "$so" "$filtered/$rel"
  done < <(find "$qt_plugins_dir" -name '*.so' -print0)
  [ -n "$skipped" ] && echo "Skipping Qt plugins with missing dependencies:$skipped"
  cat > "$workdir/qmake" <<WRAP
#!/usr/bin/env bash
if [ "\$1" = "-query" ] && [ "\${2:-}" = "QT_INSTALL_PLUGINS" ]; then echo "$filtered"; exit 0; fi
"$qmake_bin" "\$@" | sed "s|^QT_INSTALL_PLUGINS:.*|QT_INSTALL_PLUGINS:$filtered|"
WRAP
  chmod +x "$workdir/qmake"
  export QMAKE="$workdir/qmake"
fi

# The strip bundled in linuxdeploy predates the .relr.dyn section that
# rolling distros (Arch, Fedora) now emit, and fails on their libraries.
# Release binaries are already stripped by CMake/distros, so skip it there.
if ! strip --version >/dev/null 2>&1 || readelf -S "$(ldd "$exe" | awk '/libc.so/ {print $3}')" 2>/dev/null | grep relr.dyn >/dev/null; then
  export NO_STRIP=1
fi
# SVG icons (app icon, the UI's own line icons) need the svg image format
# and icon engine plugins; Qt6::Svg linkage makes the plugin deploy them.

cd "$workdir"
PATH="$tools_dir:$PATH" "$tools_dir/linuxdeploy" \
  --appdir "$appdir" \
  --executable "$appdir/usr/bin/$(basename "$exe")" \
  --executable "$appdir/usr/bin/lhwmon-helper" \
  --desktop-file "$repo_root/packaging/linux/$app_id.desktop" \
  --icon-file "$workdir/$app_id.png" \
  --plugin qt

# OpenSSL, whole or not at all. libcrypto comes along for other libraries, but
# Qt opens libssl by itself, so linuxdeploy does not see it: Qt would take the
# system's, which asks for the libcrypto of its own version and is refused
# where that is another one. The names without a version are what Qt tries
# first: with them here it never mixes these with the system's.
for crypto in "$appdir"/usr/lib/libcrypto.so.*; do
  [ -e "$crypto" ] || continue
  soversion="${crypto##*.so.}"
  ssl="$(ldconfig -p | awk -v name="libssl.so.$soversion" '$1 == name && !found { print $NF; found = 1 }')"
  [ -n "$ssl" ] || { echo "no libssl.so.$soversion to go with $(basename "$crypto")" >&2; exit 1; }
  "$tools_dir/linuxdeploy" --appdir "$appdir" --library "$ssl"
  ln -s "libssl.so.$soversion" "$appdir/usr/lib/libssl.so"
  ln -s "libcrypto.so.$soversion" "$appdir/usr/lib/libcrypto.so"
done

"$tools_dir/linuxdeploy" --appdir "$appdir" --output appimage
cd - >/dev/null

mv "$workdir"/lhwmon*.AppImage "dist/${out_name}.AppImage"
echo "Wrote dist/${out_name}.AppImage"
