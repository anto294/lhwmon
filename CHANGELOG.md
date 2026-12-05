# Changelog

Notable changes to lhwmon, release by release. Format loosely follows
[Keep a Changelog](https://keepachangelog.com/).

## [Unreleased]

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
