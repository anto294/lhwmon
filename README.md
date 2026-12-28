# lhwmon

[![Latest release](https://img.shields.io/github/v/release/anto294/lhwmon?label=release&color=2dd4bf)](https://github.com/anto294/lhwmon/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/anto294/lhwmon/total?color=2dd4bf)](https://github.com/anto294/lhwmon/releases)
[![License: GPL v3+](https://img.shields.io/github/license/anto294/lhwmon?color=blue)](LICENSE)
[![Platform: Linux](https://img.shields.io/badge/platform-Linux-informational?logo=linux&logoColor=white)](#download)
[![Build](https://github.com/anto294/lhwmon/actions/workflows/build.yml/badge.svg)](https://github.com/anto294/lhwmon/actions/workflows/build.yml)
[![Test](https://github.com/anto294/lhwmon/actions/workflows/test.yml/badge.svg)](https://github.com/anto294/lhwmon/actions/workflows/test.yml)
[![Lint](https://github.com/anto294/lhwmon/actions/workflows/lint.yml/badge.svg)](https://github.com/anto294/lhwmon/actions/workflows/lint.yml)
[![Flatpak](https://github.com/anto294/lhwmon/actions/workflows/flatpak.yml/badge.svg)](https://github.com/anto294/lhwmon/actions/workflows/flatpak.yml)
[![GitHub stars](https://img.shields.io/github/stars/anto294/lhwmon?style=social)](https://github.com/anto294/lhwmon/stargazers)

**Website:** [drsprojects.app/lhwmon](https://drsprojects.app/lhwmon/) · **Docs:** [docs.drsprojects.app/lhwmon](https://docs.drsprojects.app/lhwmon/)

**Linux Hardware Monitor**: system information and live hardware sensors in
one modern desktop app, built with C++17 and Qt 6.

It reads what the kernel already exposes to a normal user (`/sys`, `/proc`),
so monitoring needs **no root access, no daemon and no extra system
packages**, and the same AppImage runs on any recent distribution.

<sub>If lhwmon is useful to you, a ⭐ on the repository helps others find it. Thank you!</sub>

What does need root (CPU package power on most distributions, drive health,
fan control, the charge limit of a laptop's battery, reading a whole drive for
the disk benchmark) goes through
`lhwmon-helper`, a small program started with pkexec when you click
**Standard access** in the top-right corner, or directly when lhwmon already
runs as root. The helper accepts only a fixed list of validated requests (no
paths, no commands), and every fan it touched goes back to how it was when
lhwmon exits, crashes, stops answering or can no longer read the sensors.

<p align="center">
  <img src="img/screenshots/summary.png" alt="The Summary page: load and temperature of the processor and of the graphics card, memory and uptime with their history, then the computer, motherboard, processor and graphics card">
</p>

<table>
  <tr>
    <td width="50%"><img src="img/screenshots/sensors.png" alt="The Sensors page: temperatures and fans of the processor, the motherboard and the memory, each with its current, minimum and maximum value and its history"><br><sub><b>Sensors</b>: every channel, live, with its history.</sub></td>
    <td width="50%"><img src="img/screenshots/graphs.png" alt="The Graphs page: the temperatures of the processor and of the graphics card on one chart, their load on another"><br><sub><b>Graphs</b>: the readings you choose, up to a week back.</sub></td>
  </tr>
  <tr>
    <td><img src="img/screenshots/fans.png" alt="The Tuning tab of the Fans page: a curve in the colours of the temperatures it goes through, the current one on it, and how the fan follows it"><br><sub><b>Fans</b>: a curve for each fan, from any temperature.</sub></td>
    <td><img src="img/screenshots/graphics.png" alt="The Graphics page: load, temperature, power, video memory, clock and fan of the graphics card, with the history of its load"><br><sub><b>Graphics</b>: load, power, memory and clocks of each card.</sub></td>
  </tr>
  <tr>
    <td><img src="img/screenshots/stability.png" alt="The Stability test page in Expert mode: the parts to test, threads, memory, instructions and temperature limits, with live charts below"><br><sub><b>Stability test</b>: every result is checked, not only the heat.</sub></td>
    <td><img src="img/screenshots/memory-light.png" alt="The Memory page in the light theme: memory in use, swap, temperature of the modules, what fills the RAM, the programs that take the most of it and its history"><br><sub><b>Memory</b>, in the light theme.</sub></td>
  </tr>
</table>

## Features

- **Summary**: load and temperature of the processor and of the graphics
  card, memory and uptime at a glance, plus the machine's identity (OS,
  kernel, motherboard, BIOS, CPU, caches, GPUs, drives, network interfaces).
- **Sensors**: every hwmon channel (CPU, GPU, motherboard Super I/O, DIMMs,
  NVMe and SATA drives, Wi-Fi/Ethernet chips, batteries) grouped by device
  with readable names, current / min / max / average values and a live
  history. Unconnected inputs are hidden by default. On over a hundred
  known motherboards the Super I/O channels get the board's own names and
  scaling ("+12V", "CPU_FAN"), from the board profiles of lm-sensors.
  Right-click a sensor
  or chip to rename, hide or move it, or to correct its value (multiplier
  and offset) and set its decimals; saved per machine. Temperatures in °C
  or °F, chosen in Settings.
- **Graphs**: drag any sensor, or CPU load and power, memory, GPU and
  network traffic, onto charts; windows from 1 minute to 1 week, wheel to
  zoom, drag to go back in time, values under the cursor; save a chart as
  PNG or its samples as CSV. The layout is kept per machine. The last hour is
  there reading by reading, the week before it a minute at a time (lowest,
  mean and highest), also from before lhwmon was last started. It is kept on
  your computer alone, in about 10 MB, and can be turned off in Settings.
- **Logging**: record any sensors to CSV or JSON Lines files, one row every
  1 to 3600 seconds, with markers you add while recording. A new file per
  session, optionally every day or past a size; the oldest can be deleted
  automatically. Recording can start when lhwmon opens. A recording opens in
  the graphs, several files of a long one together, with its markers.
- **Alerts**: when a sensor goes above or below a threshold for long enough,
  show a desktop notification, play the warning sound or run a command (with
  the reading in its environment). Hysteresis and a quiet time keep a reading
  that hovers around the threshold from firing again and again; a list keeps
  what happened. **Watch the drives** adds one for each file system that is
  almost full and for each drive whose health gets worse (health needs
  administrator access).
- **Tray and panel**: a tray icon that shows a reading of your choice
  (red while an alert is raised) and more readings on hover, with a menu
  to open the window, the panel or start recording; lhwmon can keep
  running there when the window is closed, or start there. A small
  borderless panel with a few readings stays on top of other windows.
  Set up in Settings, on its Tray and panel tab.
- **Processor**: per-core load and clock, the programs that use it the most,
  preferred cores, frequency driver, governor, energy preference and boost,
  idle states, caches, instruction-set extensions and x86-64 level, CPU
  vulnerabilities and mitigations, package power (its own counters, which
  most distributions keep for the administrator, or the graphics built into
  an AMD processor, which measure the whole chip).
- **Memory**: usage, what fills the RAM (applications, cache, free) and its
  history, the programs that take the most of it, swap, and the installed
  modules with their temperature. Expert mode adds each module's SPD data
  (manufacturer, part number, organisation, JEDEC timings and XMP profiles;
  DDR4 and DDR5), the full `/proc/meminfo` breakdown, swap devices, zram and
  zswap.
- **Graphics**: per card load, temperatures, power, video memory, clocks and
  fan with history (amdgpu, Intel and nouveau from sysfs; NVIDIA through
  the NVIDIA management library), and the connected monitors. Expert mode
  adds driver and firmware versions, PCIe link, what limits the clocks, and
  every monitor's EDID. A second card that the system has powered off, as
  laptops do, is left asleep. The load of Intel cards is put together from
  what each program had of them: with administrator access of all programs,
  without it of yours (`--serve` gives it only when it runs as root).
- **Storage**: per drive read and write speed, busy time, temperature,
  a health verdict with wear, hours in use and data written, and the
  space left on its file systems. Expert mode adds the full NVMe health log
  or SATA SMART attributes, identification, PCIe / SATA / USB link,
  activity since boot, and the partitions with what sits on them (LUKS,
  LVM, RAID included). Drive health needs administrator access; the rest
  does not.
- **Network**: how the machine reaches the internet (gateway, DNS, VPN),
  then per adapter download and upload speed with history, link speed or
  Wi-Fi signal, network, band and channel, and its addresses. Expert mode
  adds every interface's addresses (VPNs, containers and bridges
  included), the adapter's hardware, driver and firmware, PCIe or USB
  link, the speeds both ends support, Wi-Fi rates (standard, streams,
  MCS, channel width) and traffic counters. No administrator access needed.
- **Devices**: the PCI devices by kind with driver and live PCIe link, and
  what is plugged into the USB ports with speed and power, warning about a
  USB 3 device stuck at USB 2 speed. Expert mode adds the full PCI and USB
  trees with every detail of the selected device (ids, link power saving,
  power state, Resizable BAR, IOMMU group; USB version, power, sleep state,
  functions and drivers). No administrator access needed.
- **Power**: where the power comes from (mains, battery, UPS), the
  battery's charge, rate, time left, health and charge limit (which can be
  set, on laptops whose driver takes one, with administrator access, and stays
  when lhwmon closes), what the
  processor and graphics card draw with history, the batteries of wireless
  mice, keyboards and headsets, and the power-saving mode. Expert mode
  adds every figure of each battery and adapter, and the power settings in
  effect (firmware power mode, CPU governor and energy preference, sleep
  mode, hibernation, PCIe, USB and audio power saving).
- **Operating system**: distribution, version and installed packages; the
  kernel, its build, preemption model and whether it is tainted (and by
  which modules); desktop and version, display server, language, time
  zone, clock synchronisation; uptime, load and suspend count. Expert
  mode adds the kernel command line explained parameter by parameter, the
  build and security state (lockdown, security modules, taint flags),
  every loaded module with filter, and the boot history from
  `/var/log/wtmp` with boots that did not shut down cleanly marked.
- **Motherboard**: board, firmware version and age, Secure Boot, TPM and
  firmware startup time. Expert mode adds the UEFI boot entries, boot loader
  and boot times, the Super I/O sensor chip, TPM details, ACPI tables and
  every readable SMBIOS field.
- **Fans**: every fan header live (speed, duty, what drives it) and one-click
  profiles (Firmware, Silent, Balanced, Performance, Full speed). Expert
  mode adds per-fan tuning: fixed duty or a temperature curve with a
  draggable editor, any temperature sensor as source, hysteresis, minimum
  duty, zero-RPM stop, spin-up kick and speed-change limits, plus a
  calibration that measures each fan (stall and start duty, full speed) and
  finds which speed reading belongs to which output. Settings are kept per
  machine; above 90 °C (its own sensor or the processor) every controlled
  fan runs flat out, fixed speed included, and fans go back to firmware
  control when lhwmon closes, or when the readings stop coming. Works with
  motherboards and with the laptops whose controller Linux can drive
  (ThinkPad, Dell, HP, Framework, ...), and with graphics cards. Radeon RX
  9000 cards take no speed, only a curve that they then follow by themselves,
  and that with their driver's overdrive option on: Diagnostics says how.
- **Diagnostics**: why a sensor is missing, and how to fix it. Checks the
  processor temperature driver, the motherboard's Super I/O chip (driver
  not loaded, or blocked by an ACPI resource conflict), drive temperatures
  (`drivetemp`), the processor's energy counters and NVIDIA readings
  (management library missing, reboot after a driver update, nouveau), what
  the driver of a Radeon needs before its fan can be set, and gives the
  commands to copy. The Sensors page links to it.
- **Report**: everything the pages show in one file, as a web page (HTML),
  plain text or JSON, saved or copied to paste into a forum post. Serial
  numbers, MAC addresses, UUIDs, network addresses and the names of people,
  computers, networks, volumes and wireless devices are left out, wherever
  they turn up, unless you untick the option. Expert
  mode picks the parts and shows a preview. `lhwmon --report file.html`
  writes one without opening the window.
- **Stability test**: full load on the processor (integer and floating
  point, with AVX2/FMA where available), its caches, a large share of the
  memory and the graphics card (OpenGL), and every result is checked, so an
  unstable overclock, undervolt or faulty memory shows up as errors and not
  only as heat. Live charts of temperature, clock, power and load;
  throttling detection (thermal throttle counters, clock falling under
  load, NVIDIA limit reasons); a safety stop at a temperature limit, which
  suits the processor unless you choose one; then a verdict, the events and
  the minimum, average and maximum of the sensors.
  The graphics card's memory has its own test, and errors the hardware
  reports by itself (machine checks, ECC memory, PCI Express) count too.
  Expert mode sets threads, memory share, steady or variable load, separate
  limits for processor and graphics card, and stop on error.
  Besides a custom choice of parts there are targeted tests for
  overclocking: most heat (small Fourier transforms in the caches with
  fused multiply-add), large data (transforms bigger than the caches: memory
  controller and memory), mixed, most power (register-blocked matrix
  multiplication near the processor's peak), core by core (one core at a
  time at its highest boost clock, with a result for each core, for
  per-core curve offsets and undervolts), variable load (the full load
  switched on and off for the power delivery), memory and caches, graphics
  card, and the whole system at once. Expert mode picks the vector
  instructions (AVX-512, AVX2 + FMA or SSE2) and the time per core.
  `lhwmon --stability-test 600` runs one from the command line,
  `--stability-preset` picks which.
- **Benchmarks**: memory read, write, copy and latency; L1, L2 and L3
  cache bandwidth and latency; integer and floating-point speed on one and
  on all threads; AES-256 (with the processor's AES instructions) and
  SHA3-256; compression and decompression. Every test checks its own
  results. Each run is saved and compared with an earlier one, test by
  test; the Saved tab puts any two side by side, and Expert mode names,
  deletes, imports and exports runs (to compare machines), picks the tests,
  the threads and the time per test. `lhwmon --benchmark` runs them all
  from the command line.
- **Score** (experimental): one number for how fast the computer is, to
  compare it with others or with itself after a change, from one core, all
  cores and the memory. Nine jobs that work as real programs do (compiling,
  compression, scripts, a database, encryption, text, images, paths,
  calculation), the same machine code and the same answers on every
  computer, in a little more than a minute. The report says where the
  points come from and whether something disturbed it; the file, shown
  before it is saved, holds no name, serial number or address, and the one
  taken with a release is sealed against changes. lhwmon sends nothing: the
  files of others are added by hand. `lhwmon --score` runs it from the
  command line. The rules are public: [docs/SCORE.md](docs/SCORE.md).
- **Disk benchmark**: sequential reads in 1 MiB blocks (8 at a time and
  one at a time), random reads in 4 KiB blocks (32 at a time and one at a
  time) and access time, straight from the drive past every cache, with
  IOPS and mean and slowest response in Expert mode. Reading never changes
  the drive (through the helper when it is not readable directly). Writing
  is measured only when asked for twice, and only in a temporary file in a
  folder of that drive, created already deleted, so nothing is left behind
  even after a crash; everything written is read back and checked. Runs are
  saved and compared with the same drive's earlier ones; Expert mode picks
  the tests, the time per test, the size of the test file and the folder.
- **Monitor test**: full-screen patterns on any screen, drawn in the
  panel's own pixels at any scaling: black and white level, gamma (1.8 to
  2.6), grey ramps, sharpness and small text, grid and circles, edges
  (overscan), colour bars and ramps, solid colours for dead or stuck pixels,
  uniformity and backlight bleed, and moving blocks with the frame rate
  actually shown. Each pattern says what to look for. `lhwmon
  --monitor-test <pattern>` opens one from the command line.
- **Remote monitoring**: `lhwmon --serve 9100` runs without a window (no
  display needed) and serves every reading over HTTP, for Prometheus
  (`/metrics`) and as JSON (`/api/v1/metrics`, `/api/v1/sensors` named as in
  the app, `/api/v1/report` for the whole machine without identifiers).
  Every request needs a token. See [Remote monitoring](#remote-monitoring).
- **Light and dark themes**, or the one the desktop is set to, followed as it
  changes (chosen in Settings, or `--theme`). Every quantity has a colour of
  its own, the same on every page, and lines and bars that of their values.
  The colours are checked for contrast, and the lines of a graph for colour
  blindness. With **high contrast**, when the desktop asks for it or chosen
  in Settings, text and edges are sharper and the backgrounds plain, in both
  themes.
- **Movement that costs little**: bars, lines and highlights slide to their new
  place, only in the window in use and never during a test or a benchmark. It
  follows the desktop's setting to reduce movement, or the one in Settings.
- **Basic and Expert modes** (switch at the bottom of the sidebar): Basic
  keeps the essentials (live overviews, temperatures and fans), Expert shows
  every tab and channel. Pages with more to show are split into tabs at the
  top (Ctrl+PgUp / Ctrl+PgDown). The sidebar's sections close and open
  with a click on their name, and stay as you left them. Ctrl+Tab goes to
  the next page, Ctrl+Shift+Tab to the one before.
- **Settings** in one page: theme, contrast, animations, mode, language,
  temperature unit, how often readings refresh and whether the graphs keep
  them, starting at login, being in the applications menu (for the AppImage,
  which has no package to put it there), where lhwmon keeps its data, **a
  copy of the settings** in a file, to restore after a reinstallation (if its
  alerts run commands, they are shown first), and **Reset app**, which puts
  everything back as on the first start (optionally deleting saved results
  and the remote token too; recorded files are never touched) and starts
  lhwmon again.
- **Plug and unplug**: a drive, a fan controller, a network adapter, a
  monitor or any other device with sensors shows up on its pages as soon as
  it is there, with the names, corrections and fan settings it had, and
  leaves them when it is unplugged; the same goes for the sensors of a
  driver loaded meanwhile. lhwmon has to start again only for an external
  graphics card, and for the details of the memory modules once their driver
  is loaded.
- **One window**: starting lhwmon while it runs brings its window forward
  (out of the tray, on `--page` if given) instead of opening a second copy.
- English and Italian UI: the desktop's language, or one chosen in
  Settings.

[docs/ROADMAP.md](docs/ROADMAP.md) tells how lhwmon got here, step by step;
new ideas go to the [issues](https://github.com/anto294/lhwmon/issues).

## Download

**The AppImage is the recommended way to run lhwmon**: one file, every
feature, nothing to install, and it updates itself.

| How | For | Good to know |
|---|---|---|
| [**AppImage**](#appimage) (recommended) | any recent distribution | every feature; updates itself from the bell |
| [Distribution packages](#distribution-packages) | Debian, Ubuntu, Fedora, openSUSE, Arch Linux | ready-built `.deb`, `.rpm` and Arch packages; every feature; a new version is installed by hand |
| [Package repository](#package-repository) (experimental) | Debian, Ubuntu, Fedora, openSUSE, Arch Linux | the same packages through `apt`, `dnf`, `zypper` and `pacman`, updated with the system |
| [Flatpak](#flatpak) (not recommended) | any distribution with Flatpak | no fan control, charge limit, drive health, root-only sensors, disk space or disk benchmark |

### AppImage

Prebuilt AppImages for x86_64 and arm64 are attached to each
[release](https://github.com/anto294/lhwmon/releases):

```sh
chmod +x lhwmon-linux-x86_64.AppImage
./lhwmon-linux-x86_64.AppImage
```

They are built on Ubuntu 24.04, so they run on distributions with glibc 2.39
or newer (Ubuntu 24.04+, Debian 13+, Fedora 40+, openSUSE Tumbleweed, Arch,
...). On distributions without FUSE 2, run them with
`--appimage-extract-and-run`.

### Distribution packages

Each [release](https://github.com/anto294/lhwmon/releases) also carries
the program already compiled for each distribution, as packages for x86_64
and arm64 that install like any other and pull in Qt from the distribution:

| Distribution | Package | Install |
|---|---|---|
| Debian 13 | `lhwmon_<version>-1.debian13_<arch>.deb` | `sudo apt install ./lhwmon_*debian13_amd64.deb` |
| Ubuntu 24.04 | `lhwmon_<version>-1.ubuntu24.04_<arch>.deb` | `sudo apt install ./lhwmon_*ubuntu24.04_amd64.deb` |
| Ubuntu 26.04 | `lhwmon_<version>-1.ubuntu26.04_<arch>.deb` | `sudo apt install ./lhwmon_*ubuntu26.04_amd64.deb` |
| Fedora 44, 45 | `lhwmon-<version>-1.fc<N>.<arch>.rpm` | `sudo dnf install ./lhwmon-*.fc*.rpm` |
| openSUSE Tumbleweed | `lhwmon-<version>-1.tumbleweed.<arch>.rpm` | `sudo zypper install --allow-unsigned-rpm ./lhwmon-*.tumbleweed.*.rpm` |
| openSUSE Leap 16.0, 16.1 | `lhwmon-<version>-1.leap<N>.<arch>.rpm` | `sudo zypper install --allow-unsigned-rpm ./lhwmon-*.leap*.rpm` |
| Arch Linux | `lhwmon-<version>-1-x86_64.pkg.tar.zst` | `sudo pacman -U lhwmon-*-x86_64.pkg.tar.zst` |
| Arch Linux, from source | `lhwmon-<version>-aur.tar.gz` (the `PKGBUILD`) | `tar xf lhwmon-*-aur.tar.gz && cd lhwmon && makepkg -si` |

Unlike the AppImage, they install the administrator helper with its polkit
action: fan control and root-only sensors ask for the password through the
desktop's own prompt, which says what it is for and remembers it for a
few minutes. The Arch `PKGBUILD` builds from the release's source on your
machine, like an AUR package (x86_64 and arm64); the ready-built Arch
package is for x86_64. The packaging is in `packaging/debian`, `packaging/rpm` and
`packaging/aur`; `ci/build-deb.sh`, `ci/build-rpm.sh` and
`ci/build-aur.sh` build them in a container of the distribution. The
Ubuntu still in development is built and run as well, so a coming release
that breaks the package shows up before it is out; between releases the
AppImage and the Flatpak run there too.

### Package repository

**Experimental**: if it gives you trouble, use the AppImage or a package
from the release.

On Debian 13, Ubuntu 24.04 and 26.04, Fedora 44 and 45, openSUSE Leap and
Tumbleweed, and Arch Linux (x86_64),
[packages.drsprojects.app](https://packages.drsprojects.app) has the packages
above for `apt`, `dnf`, `zypper` and `pacman`, signed. Add it once, with
the few lines [its page](https://packages.drsprojects.app/#add) gives for your
system; then

```sh
sudo apt install lhwmon      # Debian, Ubuntu
sudo dnf install lhwmon      # Fedora
sudo zypper install lhwmon   # openSUSE
sudo pacman -S lhwmon        # Arch Linux
```

installs lhwmon, and new versions come with the system's own updates, within a
day of the release.

### Flatpak

**Not recommended**: the sandbox takes features away, so prefer the AppImage
or a package. The Flatpak reads the same sensors and system information, but

- it never grants administrator access: no fan control, drive health or
  root-only sensors;
- it does not see the system's mounts: no mount points or free space on the
  Storage page, no disk benchmark.

If that is enough for you,
[packages.drsprojects.app](https://packages.drsprojects.app) has it, signed,
for x86_64 and aarch64. Add it once; updates then come with `flatpak update`:

```sh
flatpak remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
flatpak remote-add --user --if-not-exists drsprojects https://packages.drsprojects.app/flatpak/drsprojects.flatpakrepo
flatpak install --user drsprojects io.github.anto294.lhwmon
flatpak run io.github.anto294.lhwmon
```

The KDE runtime comes from Flathub.

### Updates

The bell at the bottom of the sidebar lights up when a newer version is
out; click it for the file made for your system, the release notes, or to
skip that version. lhwmon asks GitHub for the latest release once a day,
sends nothing about the computer, and never downloads or installs anything
unless you ask. Turn the daily check off in Settings; `lhwmon --check-update`
asks from a terminal.

The AppImage can replace itself: "Update and restart" in the same menu. It
downloads the new version next to the current one, checks that it is the
file the project signed and that it starts on this system, then swaps them
and starts again. The previous version stays next to it as
`<name>.AppImage.old`: to go back, give it the old name. If anything goes
wrong on the way, nothing changes. Versions up to 0.7.0 have no such button:
update those by hand once. The Flatpak, and the packages where the
[package repository](#package-repository) was added, are updated by the
system's own tools: the bell gives the command.

### Checking a download

Every release lists the SHA-256 of each file in `SHA256SUMS`; check a
download with `sha256sum -c SHA256SUMS --ignore-missing`. From 0.8.0 on,
GitHub also signs where the files come from: `gh attestation verify <file>
--repo anto294/lhwmon` tells that this repository built it.

`SHA256SUMS.sig` is the Ed25519 signature of `SHA256SUMS`, in base64; the
public key is `packaging/appimage/update-key.pub`. The AppImage checks it by
itself before it updates; to do it by hand:

```sh
base64 -d SHA256SUMS.sig > sig
openssl pkeyutl -verify -rawin -pubin -inkey packaging/appimage/update-key.pub -in SHA256SUMS -sigfile sig
```

## Building

Prerequisites: CMake >= 3.20, a C++17 compiler, Qt >= 6.4 (`Widgets`, `Svg`,
`DBus`, `Network`, `LinguistTools`).

| Distribution | Packages |
|---|---|
| Arch | `cmake qt6-base qt6-svg qt6-tools` |
| Debian / Ubuntu | `cmake g++ qt6-base-dev qt6-svg-dev qt6-tools-dev qt6-l10n-tools` |
| Fedora | `cmake gcc-c++ qt6-qtbase-devel qt6-qtsvg-devel qt6-qttools-devel` |
| openSUSE | `cmake gcc-c++ qt6-base-devel qt6-svg-devel qt6-linguist-devel` |

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/lhwmon
```

`-DLHWMON_BUILD_APP=OFF` builds only the hardware library (`lhwcore`) and its
tests, without Qt.

### AppImage build

```sh
ci/package-appimage.sh build/lhwmon x86_64 lhwmon-linux-x86_64
```

writes `dist/lhwmon-linux-x86_64.AppImage` (downloads the tools it
needs and checks them; set `LINUXDEPLOY_CACHE_DIR` to keep them). For an
AppImage meant for other machines, build on the oldest distribution you want to
support, as the CI does.

### Flatpak build

```sh
flatpak install --user flathub org.kde.Sdk//6.11 org.flatpak.Builder
flatpak run org.flatpak.Builder --user --install --force-clean \
  build-flatpak packaging/flatpak/io.github.anto294.lhwmon.yml
```

Releases carry the Flatpak for x86_64 and aarch64, and
[packages.drsprojects.app](https://packages.drsprojects.app) serves them.

### Command line

`man lhwmon` describes them all, once lhwmon is installed from a package.

| Option | |
|---|---|
| `--page <id>` | Open a page (`summary`, `sensors`, `graphs`, `logging`, `alerts`, `processor`, `memory`, `graphics`, `storage`, `network`, `board`, `devices`, `power`, `os`, `fans`, `diagnostics`, `stability`, `benchmark`, `disk-benchmark`, `score`, `monitor-test`, `report`, `settings`), or a tab of it (`processor/details`, `memory/modules`, `graphics/monitors`, `storage/health`, `network/adapters`, `board/boot`, `fans/tuning`, `settings/tray`, ...) |
| `--mode <basic\|expert>` | Interface mode (saved for the next start) |
| `--theme <system\|light\|dark>` | Theme: follow the desktop, light or dark (saved for the next start) |
| `--interval <ms>` | Refresh interval for this run (otherwise the one chosen in Settings, 1000 at first): 250 to 5000, or to 60000 with `--serve` |
| `--report <file>` | Write a report (`.html`, `.txt` or `.json`) without opening the window, then quit; identifiers are left out |
| `--report-identifiers` | Keep serial numbers, MAC addresses and other identifiers in the `--report` file |
| `--benchmark` | Run every benchmark, print the results and save them with the others, then quit: exit code 0 done, 1 a test computed wrong results, 2 it could not run |
| `--score` | Take the score of this computer (a little more than a minute), print it and keep it with the others, then quit: exit code 0 done, 1 an answer came out wrong, 2 it could not be taken |
| `--score-file <file>` | With `--score`: also write its file, to compare it elsewhere |
| `--monitor-test <pattern>` | Open a monitor test pattern full screen (black-level, gamma, grid, red, motion, ...); with `--screenshot`, the picture is of the pattern |
| `--stability-preset <test>` | The test `--stability-test` runs: `custom`, `heat`, `large`, `blend`, `power`, `cores`, `variable`, `memory`, `gpu`, `gpu-memory` or `system` (saved for the next time) |
| `--stability-test <seconds>` | Run the stability test with the loads last chosen on its page, then quit: exit code 0 no errors, 1 errors, 2 it could not run, or not all of it, 3 stopped for safety (too hot, or the temperatures could no longer be read) |
| `--serve <[host:]port>` | Remote monitoring: no window, serve the readings over HTTP until stopped (see below) |
| `--serve-new-token` | With `--serve`: make a new token, replacing the old |
| `--check-update` | Ask GitHub whether a newer version is out, print the answer, then quit: exit code 0 up to date, 1 a newer version is out, 2 it could not be checked |
| `--screenshot <file>` | Save a PNG of the window after a few samples, then quit |
| `--debug-file <file>` | Write what the kernel says about the hardware to a text file (`-`: the terminal) to attach to a problem report, then quit; identifiers are left out |
| `--sysroot <path>` | Read another machine: `/sys` and `/proc` under a directory, or a file written by `--debug-file` (testing) |
| `--window-size <WxH>` | Initial window size, e.g. `1320x860` |

### Remote monitoring

```sh
lhwmon --serve 9100              # every interface
lhwmon --serve 127.0.0.1:9100    # this machine only
```

No window and no display are needed, so it runs on a server too. The first
start makes a random token in `~/.config/lhwmon/remote-token` (readable by
its owner only); `LHWMON_TOKEN` in the environment takes its place, and
`--serve-new-token` replaces it. Every request carries the token, as
`Authorization: Bearer <token>` or as the password of a browser's login
(any user name):

```sh
curl -H "Authorization: Bearer $(cat ~/.config/lhwmon/remote-token)" http://host:9100/metrics
```

The server speaks plain HTTP: the token and the readings cross the network
unencrypted. On a network you do not trust, listen on `127.0.0.1` and reach
it through an SSH tunnel (`ssh -L 9100:127.0.0.1:9100 host`) or a reverse
proxy with TLS.

| Path | |
|---|---|
| `/metrics` | Every reading in the Prometheus text format: processor load, clocks, temperature and power; memory and swap; every hardware monitoring sensor; graphics cards; drives and file systems; network traffic; batteries |
| `/api/v1/metrics` | The same as JSON |
| `/api/v1/sensors` | Every sensor as the app names and groups it, with its unit and value |
| `/api/v1/report` | The whole machine with the latest readings, as the report's JSON, identifiers left out |
| `/health` | `ok`, with no token: for health checks |

A Prometheus job:

```yaml
scrape_configs:
  - job_name: lhwmon
    authorization:
      credentials_file: /etc/prometheus/lhwmon-token
    static_configs:
      - targets: ["host:9100"]
```

Processor power, on machines where its counters are readable by root
only, is served only when lhwmon runs as root (or when the processor is an
AMD one with graphics built in, which tell it to everyone).

## How it works

- `src/core/` (`lhwcore`): plain C++17 readers for hwmon, `/proc/stat`,
  `/proc/meminfo`, DMI, `/proc/cpuinfo`, CPU topology, cpufreq/cpuidle and
  CPU vulnerabilities, DRM/PCI devices
  (`pci.ids`), block devices and network interfaces. Every read goes through
  `lhw::SysFs`, whose root prefix lets the unit tests run against synthetic
  trees.
- `src/ui/`: the Qt application. A `Sampler` reads every live value on its
  own thread once per interval (some sensor drivers take milliseconds per
  read) and hands a snapshot to the pages.
- `src/helper/` (`lhwmon-helper`): the only code that runs as root, a line
  protocol on stdin/stdout over `lhw::priv::Executor` (see
  `src/core/Privileged.h`). System packages install it in `libexec`
  (`/usr/lib/lhwmon` on Debian and Arch) with a polkit action
  (`packaging/linux/*.policy.in`); the AppImage runs itself through pkexec
  with `--helper`.
- `tools/import-board-profiles.py` turns the board configurations of
  [lm-sensors](https://github.com/lm-sensors/lm-sensors) (`configs/`, GPL)
  into `src/core/BoardProfilesData.inc`: channel labels, linear scaling and
  unwired inputs, matched by the DMI board vendor and name.

## Support the project

lhwmon is free software, made in spare time. If it is useful to you, the
simplest way to say so is to ⭐ **star the repository**: it helps other
Linux users find it. To support its development, use the **Sponsor**
button at the top of this page. Bug reports and ideas are welcome in the
[issues](https://github.com/anto294/lhwmon/issues); **About** in the app
(the version number at the bottom of the sidebar) copies the system
details a report needs.

When a reading is missing or wrong, attach a **debug file** (on the Report
page, or `lhwmon --debug-file debug.txt`): what the kernel says about the
hardware, as plain text you can read first, without serial numbers,
addresses or names. `lhwmon --sysroot debug.txt` opens it on another
computer as if it were that machine, so the problem can be fixed, and
covered by a test, without having the hardware.

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).
