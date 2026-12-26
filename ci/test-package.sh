#!/usr/bin/env bash
# Installs a built package in a fresh container of its distribution, with
# the dependencies it declares and nothing else, and runs it there:
#
#   ci/test-package.sh dist/lhwmon_0.5.0-1~debian13_amd64.deb
set -euo pipefail

pkg="$1"
case "$pkg" in
  *.deb)
    export DEBIAN_FRONTEND=noninteractive
    ci/apt-mirror.sh
    apt-get update
    apt-get install -y "./$pkg" ;;
  *.rpm)
    if command -v zypper >/dev/null; then
      ci/zypper-refresh.sh
      [[ "$pkg" == *.tumbleweed.* ]] && zypper --non-interactive dist-upgrade
      zypper --non-interactive install --allow-unsigned-rpm --recommends "./$pkg"
    else
      dnf -y install "./$pkg"
    fi ;;
  *.pkg.tar.zst)
    pacman -Syu --noconfirm
    pacman -U --noconfirm "$pkg" ;;
  *)
    echo "unknown package: $pkg" >&2; exit 2 ;;
esac

# No display in the container.
export QT_QPA_PLATFORM=offscreen
lhwmon --version
lhwmon --help >/dev/null

# The check for updates reaches GitHub over https (any answer from it will
# do: shared runners are often over its limit of requests, and it has its
# own bad moments). Asked again when nothing comes back: the network has them
# too.
reached=
for pause in 15 30 0; do
  answer=$(lhwmon --check-update 2>&1) || true
  echo "$answer"
  case "$answer" in
    *"up to date"* | *"is available"* | *"HTTP 403"* | *"HTTP 429"* | *"HTTP 5"??*) reached=1; break ;;
  esac
  sleep "$pause"
done
[ -n "$reached" ] || { echo "the check for updates does not work" >&2; exit 1; }

# The manual page is in the package (container images may skip
# installing /usr/share/man, so the package itself is read). Not grep -q:
# it stops reading at the match, and pipefail would then report the
# listing's broken pipe.
case "$pkg" in
  *.deb) dpkg-deb --contents "$pkg" ;;
  *.rpm) rpm -qlp "$pkg" ;;
  *) pacman -Qlp "$pkg" ;;
esac | grep 'share/man/man1/lhwmon\.1' >/dev/null || { echo "no manual page in $pkg" >&2; exit 1; }

# The polkit action must name the helper the package installed.
policy=/usr/share/polkit-1/actions/io.github.anto294.lhwmon.policy
helper=$(sed -n 's|.*exec.path">\(.*\)</annotate>.*|\1|p' "$policy")
echo "helper: $helper"
test -x "$helper"
for dir in /usr/libexec /usr/lib/lhwmon; do
  [ "$helper" = "$dir/lhwmon-helper" ] && found=1
done
[ -n "${found:-}" ] || { echo "the app does not look for the helper at $helper" >&2; exit 1; }

test -f /usr/share/applications/io.github.anto294.lhwmon.desktop
test -f /usr/share/metainfo/io.github.anto294.lhwmon.metainfo.xml
test -f /usr/share/icons/hicolor/scalable/apps/io.github.anto294.lhwmon.svg

# The installed app: a report of the container's machine.
lhwmon --report /tmp/report.json
test -s /tmp/report.json
lhwmon --report /tmp/report.html
test -s /tmp/report.html
echo "installed and ran: $pkg"
