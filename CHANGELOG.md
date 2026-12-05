# Changelog

Notable changes to lhwmon, release by release. Format loosely follows
[Keep a Changelog](https://keepachangelog.com/).

## [Unreleased]

### Added

- **Administrator access**: the button in the top-right corner (in place of
  the old "LIVE" label) starts `lhwmon-helper` through polkit; when lhwmon
  runs as root it is used directly. The helper only accepts a fixed set of
  validated requests and puts every fan it touched back to its previous
  state when lhwmon exits, crashes or stops answering for 10 seconds.
- **Basic and Expert modes**, switched at the bottom of the sidebar and
  remembered: Basic shows the live overviews, temperatures and fans; Expert
  every tab and every sensor channel. `--mode basic|expert` on the command
  line.
- Pages with a lot to show are split into **tabs at the top** (Processor:
  Overview, Details, Security), with a short fade when switching pages or
  tabs. `--page processor/details` opens a tab directly.
- **Processor** page: CPU package power from RAPL, read directly where the
  distribution allows it and through the helper otherwise.

### Changed

- The Processor page tiles reflow to the window width instead of needing a
  horizontal scroll bar on narrow windows.

## [v0.1.0] - 2026-12-05

### Added

- **Summary** page: live CPU load, CPU temperature, memory and uptime tiles,
  plus computer, motherboard, processor, graphics, storage and network cards.
- **Sensors** page: every hardware monitoring channel the kernel exposes
  (temperatures, fans, voltages, currents, power, fan control), grouped by
  chip with readable names, with current, minimum, maximum and average values
  and a history sparkline. Inputs with nothing connected are hidden (and can
  be shown again); sensors can be filtered by name; min/max can be reset.
- **Processor** page: live utilisation, average clock and temperature; a
  tile per physical core with each thread's load and the core clock, with the
  firmware's preferred cores marked; identification (signature, microcode,
  x86-64 level, SMT, hybrid core types), clocks and power (frequency driver
  and mode, governor, energy preference, boost, idle states), caches, a
  supported / not supported grid of instruction-set extensions, and the
  kernel's report of CPU vulnerabilities and their mitigations.
- `--window-size WxH` command-line option.
- English and Italian user interface.
- AppImage for x86_64 and arm64.
