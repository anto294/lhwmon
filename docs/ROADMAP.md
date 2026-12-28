# Roadmap

lhwmon grows one feature at a time: each step is implemented, covered by
unit tests in `tests/` (synthetic `/sys` and `/proc` trees, see `FakeRoot`)
and checked in the running app before the next one starts.

Guiding rules for every step:

- **The UI never needs root.** Read what the kernel exposes to a normal
  user; anything that needs privileges (fan control, MSRs, raw SMART, SPD
  over SMBus, RAPL on recent kernels) goes through one privileged-operations
  interface, served either by a small polkit helper or directly when lhwmon
  already runs as root. The UI says clearly which values need it.
- **Fans fail safe.** Whenever lhwmon stops controlling a fan (exit, crash,
  helper crashed or stopped, sensor lost, readings that stop coming) the
  channel goes back to the firmware/automatic mode it was in before, or, when
  it cannot, runs at full speed.
- **No distribution-specific dependencies.** Read `/sys` and `/proc`
  directly; `dlopen` optional vendor libraries (NVML) at runtime; look up
  database files (`pci.ids`, `usb.ids`) in every known location with a
  bundled fallback.
- **Basic and Expert.** Every page shows its essentials in Basic mode and
  everything in Expert mode; a page with more than one screen of content is
  split into tabs at the top instead of one long scroll.
- **Missing hardware is normal.** Every reader returns "unknown" instead of
  failing; every page has a sensible empty state.

## Done

1. **Foundation.** Core library (`lhwcore`, no Qt) with root-prefixed
   `SysFs`, test harness, Qt 6 UI shell (sidebar, header, dark theme, own SVG
   icons), threaded sampler, English + Italian UI, AppImage packaging, CI.
2. **Summary.** Live tiles (CPU load, CPU temperature, memory, uptime and
   load) and identity cards (computer, motherboard, processor, graphics,
   storage, network).
3. **Sensors.** Every hwmon channel grouped by chip with friendly chip names
   (CPU, NVMe model, DIMM slot, Super I/O), Current / Min / Max / Average,
   sparkline history, unconnected channels hidden, filter, reset.
4. **Processor.** Live utilisation, average clock and temperature; per-core
   tiles (thread load, core clock, preferred cores from the firmware
   ranking, P/E core types); identification with x86-64 level; frequency
   driver, governor, EPP, boost, idle states; caches; instruction-set grid;
   CPU vulnerabilities and mitigations.

5. **Privileged operations.** `lhwmon-helper`, the only code that runs as
   root: started through pkexec (directly when lhwmon is already root),
   it serves a fixed set of validated requests on a pipe (fan mode and duty
   under `/sys/class/hwmon`, RAPL counters, allow-listed MSRs) and no paths
   or commands. Fail-safe restore of every touched fan on exit, crash,
   signal or a 10 s watchdog. Works from the AppImage (`--helper`); system
   packages install a polkit action. First user: CPU package power; SMART
   came with the Storage page.
   Alongside: Basic / Expert modes, tabs at the top of long pages, the
   access button in the header.

6. **Fan control.** Fans page: live overview and profiles (Firmware /
   Silent / Balanced / Performance / Full speed) for the motherboard
   headers; in Expert mode, per-fan firmware / fixed / curve with a
   draggable curve editor, any temperature source, hysteresis, minimum
   duty, zero-RPM stop, spin-up kick and step limits; calibration (full
   speed, stall and start duty, fan-to-output pairing). Settings per
   machine; 90 °C emergency full speed; lost sensor and exit restore the
   firmware mode.

7. **Memory page.** Overview: used / available / swap / module
   temperature, what fills the RAM (applications, cache, free), memory and
   swap history, the installed modules with their live temperature. Expert:
   every module's SPD (DDR4 with XMP profiles, DDR5 JEDEC data and XMP /
   EXPO presence) read without root from the `ee1004` / `spd5118` drivers,
   the `/proc/meminfo` breakdown, swap devices, zram and zswap.

8. **Motherboard & firmware page.** Board, firmware version and age,
   Secure Boot, TPM, firmware startup time, system and chassis. Expert:
   UEFI boot entries (order, the one that started, partition and file),
   boot loader, firmware / boot loader / resume times from the FPDT,
   Secure Boot mode, Super I/O chip with driver and port, TPM interface
   and hash banks, ACPI power profile, tables, RTC and watchdog, every
   readable SMBIOS field. No root needed.

9. **Graphics page.** Per GPU: load, temperatures, power and limit, video
   memory, clocks, fan, history; driver, video BIOS, PCIe link now and at
   most, NVIDIA performance state and clock limit reasons, video engines.
   amdgpu / i915 / xe / nouveau from sysfs, NVIDIA through NVML loaded at
   runtime (with a message for a missing library or a driver updated
   without a restart). Monitors from EDID: maker, model, date, size,
   native mode, refresh range, FreeSync, input, HDR.

10. **Storage page.** Per drive: read / write speed, busy time,
    temperature, health verdict with wear, hours and data written, space
    left on its file systems. Expert: NVMe health log or SATA SMART
    attributes (read by the helper through the NVMe admin ioctl and ATA
    pass-through, no smartctl needed), identification, PCIe / SATA / USB
    link, activity since boot, partitions through LUKS / LVM / RAID with
    file systems and mount points from udev's database, no root needed.
11. **Network page.** Internet route, gateway, DNS and VPNs; per adapter
    live download / upload, link speed or Wi-Fi signal, band, channel and
    rate, addresses. Expert: every interface's addresses, hardware, driver
    and firmware (ethtool), supported and partner link speeds, Wi-Fi
    details from nl80211 (standard, MCS, streams, width, beacon signal),
    traffic counters. No root needed.
12. **Devices page.** PCI devices by kind with driver and live link, USB
    devices with speed and power (USB 3 at USB 2 speed flagged). Expert:
    the PCI tree (ids, subsystem, link now and at most, ASPM, power state,
    Resizable BAR, memory windows, IOMMU group, interrupt) and the USB tree
    (controller > root hub > hubs > devices; speed, USB version, power,
    sleep state, serial, functions and drivers), live on hotplug. Names
    from `pci.ids` / `usb.ids`, both bundled in the AppImage. No root
    needed.
13. **Power page.** Power source (mains, battery, UPS), battery charge,
    rate, time left, health (wear), cycles and charge limit, processor
    (RAPL) and graphics card power with history, wireless device
    batteries, power-saving summary. Expert: every figure of each battery,
    adapter (USB-C PD) and UPS, and the power settings (platform profile,
    governor and energy preference, boost, sleep mode, hibernation, PCIe
    ASPM, USB and audio autosuspend). No root needed.
14. **Operating system page.** Distribution, version, installed packages
    (pacman, dpkg, apk, Flatpak, Snap); kernel build, preemption and taint
    with the modules behind it; desktop version, session, language, time
    zone, clock sync; uptime, load, suspend count, init system. Expert:
    command line explained, build and security (lockdown, LSMs, taint
    flags), loaded modules with filter, boot history from wtmp with
    unclean shutdowns flagged. No root needed.
15. **Sensor customisation.** Rename, hide and reorder sensors and chips
    (right-click menu); per-sensor multiplier and offset with a live
    preview, decimals; °C/°F for every page; saved per machine, keyed by
    the stable sensor ids. Corrections are for display only: fan control
    uses the readings as reported.
16. **Graph workspace.** Graphs page: every sensor plus CPU load, clock
    and power, memory, GPU (NVML or sysfs) and network traffic; drag
    channels onto charts (one unit per chart), the last hour kept;
    1 min to 1 hour windows, wheel zoom, drag to pan, cursor readout;
    PNG and CSV export; layout saved per machine.
17. **Logging.** Logging page: any channels of the graph workspace to
    CSV or JSON Lines, every 1-3600 s; a file per session with start/end
    events and user markers; split daily or by size, oldest deleted past
    a count; optional start with the app.
18. **Alerts.** Alerts page: any channel above/below a threshold for a
    duration, with hysteresis and a quiet time; desktop notification
    (org.freedesktop.Notifications), warning sound, a shell command with
    the reading in its environment; live state, recent history, markers
    in a running log.
19. **Tray and compact panel.** Tray icon (StatusNotifierItem) drawing
    any channel's reading, red while an alert is raised, chosen readings
    in its tooltip, menu for the window, panel, recording and quit; close
    to tray, start in tray. Borderless always-on-top panel with chosen
    readings in a column or a row, three text sizes, background opacity,
    dragged anywhere, position kept on X11.
20. **Diagnostics: "why is this sensor missing?"** Diagnostics page, one
    check per area without root: CPU temperature driver, Super I/O chip of
    a desktop board (driver not loaded, or loaded and blocked by an ACPI
    resource conflict), `drivetemp` for SATA drives, root-only RAPL
    counters, NVIDIA without NVML, after a driver update or on nouveau;
    the fix as commands to copy. Linked from the Sensors page.
21. **Board label profiles.** The board configurations of lm-sensors
    (137 Super I/O profiles: ASRock, ASUS, Biostar, Gigabyte, Intel, MSI,
    Supermicro) imported by a script: labels, linear scaling (limits
    included) and unwired inputs, matched by DMI board vendor and name
    (MSI by its MS-xxxx code); user names and corrections still win.

22. **Report.** Report page and `--report <file>`: every page's data as
    self-contained HTML, aligned plain text or JSON (stable English keys),
    parts chosen in Expert mode with a preview; a privacy option, on by
    default, that leaves out serial numbers, MAC addresses, UUIDs, network
    addresses and the names of people, computers, networks, volumes and
    wireless devices, also inside free text.
23. **Stability test.** Checked loads on processor (integer, floating point
    with AVX2/FMA), caches, memory and GPU (OpenGL off-screen), live charts,
    throttling detection (throttle counters, clock drop under load, NVIDIA
    reasons), safety stop at a temperature limit, verdict with events and
    sensor peaks; `--stability-test <seconds>` with an exit code. Targeted
    tests for overclocking: most heat, large data, mixed, most power
    (linear algebra), core by core, variable load, memory, GPU, whole
    system; vector instructions chosen in Expert mode.
24. **Benchmarks.** Memory and cache bandwidth and latency, integer and
    floating point on one and all threads, AES-256 and SHA3-256,
    compression; every result self-checked, runs saved and compared (any
    two side by side, import and export); `--benchmark`.
25. **Disk benchmark.** Sequential and random reads at several depths and
    access time, direct from the whole drive (through the helper when
    needed); writes only after two confirmations, to an already-deleted
    temporary file, read back and checked; runs saved and compared.

26. **Monitor test patterns.** Black and white level, gamma, grey ramps,
    sharpness, grid, edges (overscan), colour bars and ramps, solid colours
    for dead pixels and uniformity, motion with the measured frame rate;
    `--monitor-test <pattern>`.
27. **Remote monitoring.** `--serve [host:]port`: no window, every reading
    over HTTP for Prometheus (`/metrics`) and as JSON (metrics, sensors,
    report), with a token on every request.

28. **Light theme.** Light, dark or the desktop's setting, followed live
    through the desktop portal; contrast checked by the tests; `--theme`.

29. **Distribution packages.** `.deb` for Debian 13 and Ubuntu 24.04 and
    26.04 (the Ubuntu in development built and run too, as an early
    warning), `.rpm` for Fedora, the AUR package for Arch, each built in its
    distribution's container with the tests, installed in a fresh one and
    run; attached to every release, the PKGBUILD ready for the AUR.

30. **Settings.** One page for the app's own settings: theme, mode,
    language, units, refresh interval, start at login, data folders, and
    Tray and panel as its second tab; Reset app back to the first start; a
    manual page kept in step with `--help` by the tests.

31. **One window, tidy sidebar.** Starting lhwmon again brings the running
    window forward instead of opening a second copy; the sidebar's
    sections close and open and stay as left.

32. **Update bell.** Lights up when a newer version is out, with the
    download made for this system; nothing is sent about the computer and
    nothing installs itself; `--check-update`. Packages for openSUSE
    Tumbleweed and Leap 16.0.

33. **Debug file.** What the kernel says about the hardware, without
    identifiers, in one text file to attach to a report; `--sysroot` opens
    it as if it were that machine.

34. **Sleeping graphics cards.** A second card is not woken up to be read,
    and an idle one is left alone long enough to power down.

35. **Stability test, second round.** Graphics memory test, errors the
    hardware reports in the verdict, an "Incomplete" verdict, steady or
    variable load, a limit of its own for the graphics card; benchmarks
    that reach what the processor can do.

36. **The AppImage updates itself.** At the press of a button, only with a
    file the project signed (Ed25519) and that starts on this system; the
    previous version stays next to it.

37. **Package repository.** The packages and the Flatpak come from
    packages.drsprojects.app too (experimental), with the system's
    own updates; releases say who built them (signed provenance); packages
    for Fedora 44 and openSUSE Leap 16.1.

38. **Devices that come and go.** Drives, sensors, fan controllers, network
    adapters, PCI devices and monitors plugged in while lhwmon runs appear on
    their pages, keep their settings and leave when they are unplugged;
    `--serve` tells of them too.

39. **A week of graphs.** The readings of the last seven days, a minute at a
    time, from one start of lhwmon to the next; recordings open in the graphs.

40. **More to set, more to read.** The charge limit of a laptop's battery; the
    fan curve of Radeon cards that take no speed; the load of Intel graphics
    from what each program uses; the AppImage in the applications menu.

41. **A new look.** A colour for every quantity, the same on every page, with
    gradients along the line of the app's icon; lines and bars in the colours
    of their values; movement that follows the readings, only in the window in
    use; contrast and colour blindness checked.

42. **What weighs, what fails, what to keep.** The programs that use the
    processor and the memory the most; the graphics card on the Summary page;
    alerts on the drives at a click; a copy of the settings to restore; high
    contrast.

43. **A score.** One number to compare computers with, and what is behind it:
    nine jobs as frozen machine code, the same answers everywhere, public
    rules ([SCORE.md](SCORE.md)); a file sealed by the official builds, that
    others can add; `--score`. Experimental until many people use it.

## Next

Every planned step is done. New ideas and requests go to the
[issues](https://github.com/anto294/lhwmon/issues).
