# Changelog

Notable changes to lhwmon, release by release. Format loosely follows
[Keep a Changelog](https://keepachangelog.com/).

## [Unreleased]

### Added

- **Summary** page: live CPU load, CPU temperature, memory and uptime tiles,
  plus computer, motherboard, processor, graphics, storage and network cards.
- **Sensors** page: every hardware monitoring channel the kernel exposes
  (temperatures, fans, voltages, currents, power, fan control), grouped by
  chip with readable names, with current, minimum, maximum and average values
  and a history sparkline. Inputs with nothing connected are hidden (and can
  be shown again); sensors can be filtered by name; min/max can be reset.
- English and Italian user interface.
- AppImage for x86_64 and arm64.
