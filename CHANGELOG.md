# Changelog

Notable changes to lhwmon, release by release. Format loosely follows
[Keep a Changelog](https://keepachangelog.com/).

## [Unreleased]

### Added

- **Score** (experimental), a page in Tools: one number for how fast the computer
  is, to compare it with others or with itself after a change; 1000 points are
  about a Ryzen 5 5600X. Behind it one core, all cores and memory, from nine jobs
  that work as real programs do: compiling, compression, scripts, a database,
  encryption, text, images, paths and calculation. It takes a little more than a
  minute, and says when something disturbed it. The rules are in
  [docs/SCORE.md](docs/SCORE.md), and will get better until many people use it.
- A score can be saved as a file, shown first, without a name, serial number or
  address in it: to compare it elsewhere, or in the lhwmon of somebody else.
  lhwmon sends nothing. The files taken with a release are sealed: one that was
  changed is recognised.
- `lhwmon --score` takes it from the command line, and `--score-file <file>` also
  writes its file.

### Fixed

- Benchmarks: on ARM processors the floating point speed came out about five times
  too low. Earlier runs there cannot be compared with new ones.

## [v0.11.1] - 2026-12-28

### Fixed

- A dialog no longer leaves a coloured rectangle on the window behind it. It was
  the outline of what has the keyboard, which now also shows only to whoever
  uses it: a dialog opened with a click has none.
- AppImage: on Wayland its windows and notifications have lhwmon's icon also
  when another tool put it in the applications menu; there was a generic one.
- Dialogs are as high as their texts take: on a small screen, or an enlarged
  one, the last lines of About lhwmon and of an alert were cut. The window, the
  first time, is no larger than the screen.
- The first graphs, the compact panel and the recordings begin with the graphics
  cards that tell their temperature and load. Those that do not, as many Intel
  ones, had lines without a value.
- What is empty says why, or is not there: the saved benchmarks, the swap, what
  the driver of a graphics card does not report, the fan profiles of a computer
  without a fan to control.
- A long tooltip takes more lines instead of one across the screen, the menu of
  a sensor begins with its name, which was left blank, and the buttons of the
  Logging page stay at the end of the line.
- The date of the BIOS is written in full on the Summary page and in the report:
  "09/11/2026" was the 11th of September.
- A new alert on a percentage starts from 90 %, on anything else from the
  reading of the moment. Dialogs that ask for a file begin in a folder that is
  there. The drives of a virtual machine are no longer called "0x1af4".

## [v0.11.0] - 2026-12-27

### Added

- Processor and Memory: the five programs that use the processor or the memory
  the most, those of one application counted together. They are looked for only
  while the page is in sight, and without administrator access.
- Alerts: "Watch the drives" adds an alert for each file system over 90 % and
  one for each drive whose health gets worse or that is nearly worn out, which
  is read with administrator access.
- Settings: a copy of the settings in a file, to restore after a reinstallation
  or to go back to. It holds everything chosen in lhwmon, but not the token of
  remote monitoring. What is kept for each computer, such as sensor names and
  fan profiles, goes back to the computer it was of. If the alerts of a copy run
  commands, lhwmon shows them and asks whether to keep them.
- High contrast, in the dark and in the light theme: sharper text and edges on
  plain backgrounds. lhwmon follows the desktop's setting, and Settings has a
  choice of its own.
- Summary: load and temperature of the graphics card. With more than one it is
  the one with the most memory among those awake; a card that is powered off is
  left asleep.

### Fixed

- Reset app: the question before it showed `<br>` between the files to remove.
- The preview of a report has an edge like the other boxes.

## [v0.10.0] - 2026-12-27

### Added

- Graphs go back a week instead of an hour, and to before lhwmon was started:
  6 hours, 1 day and 1 week next to the shorter spans. Past the last hour there
  is a point a minute, with the lowest, the mean and the highest of each: the
  line is the mean, the band around it the rest. It is kept on this computer
  alone, in about 10 MB, and can be turned off in Settings.
- Recordings open in the graphs, from the Graphs page or from the Logging page
  right after recording: CSV and JSON Lines, several files of a long one
  together, with the markers.
- Power: the charge limit of a laptop's battery can be set, for example at
  80 %, and so can the way it is charged where the maker offers more than one
  (Dell, IdeaPad). For laptops whose Linux driver allows it; asks for
  administrator access.
- Graphics: the load of Intel cards and of graphics built into Intel
  processors, with that of the video engine. It comes from what each program
  uses of them: of all programs with administrator access, of yours without.
- Fans: Radeon RX 9000 cards, whose driver takes no fan speed, can be given a
  fixed duty or a curve, which the card then follows by itself; so can RX 7000
  cards that refuse a speed. Their driver needs its overdrive option for that,
  which the Diagnostics page explains.
- The AppImage can put itself in the applications menu, from Settings. Its
  entries there and at login follow it when it is moved or renamed.

### Changed

- A new look. Every quantity has a colour that fades into the next one, the same
  on every page: loads go from teal through violet to pink, temperatures from
  calm to too hot, memory is violet, power pink, fans are sky blue. Lines and
  bars take the colour of their values, a fan's curve that of the temperatures
  it goes through, and the cards and the window have a faint light of their
  own. Help texts are easier to read, in both themes.
- What follows the readings moves instead of jumping. The bars slide, the lines
  of the charts come out from under a pen, the highlight of a page or tab goes
  to the next one, pages come in, and the fans on the Fans page turn. Things
  move only in the window in use, and never during a stability test or a
  benchmark, so as not to weigh on what is measured. lhwmon follows the
  desktop's setting to reduce movement, and Settings has a choice of its own.
- Colours that many people cannot tell apart are no longer next to each other:
  what is written or sent is violet, no longer pink, and the lines of a graph
  come in an order checked for colour blindness.
- Small charts have round numbers on their scale, and keep it while the
  readings fit.
- Logging out while lhwmon is open closes it as its menu does: a recording
  gets its end, and the last minutes of the graphs are not lost.
- A fan that its driver only shows says so, instead of offering settings that
  are then refused.

### Fixed

- Alerts: one that comes back within its quiet time, and is still on when that
  is over, is given out then. It was not, until it had ended once. The time the
  computer sleeps no longer counts towards "for at least".
- What was chosen for a device that is not plugged in is kept. Editing an alert
  about it, another setting of a fan that follows its temperature, or of the
  tray that shows it, moved the choice to another sensor; moving the chips of
  the Sensors page sent it to the end of the list.
- Graphs: a line reaches the newest reading; it ended at the one before. A
  sensor keeps its colour when another is taken off the chart. In the light
  theme, two of the colours could hardly be seen.
- Memory, in a small window: long names of the modules no longer make the page
  scroll sideways, and the free part shows in the light theme.
- A change of theme is over in a moment, where it could take a second or more.
  It also made some pages save their settings again, once for each row of their
  lists.
- Lists that are filled again while people look at them (the peaks of the
  stability test, the kernel modules, the alerts) stay where they were scrolled
  to.
- Report: with two Wi-Fi adapters connected, each has its own part. In JSON they
  had the same names, and one hid the other.
- Benchmarks: a rename, a deletion or an import that cannot be saved says so.
- Logging, in a narrow window: the buttons no longer push the page wider than
  the window while recording, and "Start recording" is no longer cut after it.
- Stability test: billions of memory errors are no longer shown as a negative
  number.

## [v0.9.1] - 2026-12-26

### Added

- The window can be used without a mouse: Ctrl+Tab and Ctrl+Shift+Tab change
  page, the arrows do in the sidebar once Tab has reached it and go through
  the table of the sensors, and what has the keyboard is outlined. For those
  who have the screen read out, every field says what it is for.

### Fixed

- Sensors: a probe that its chip reports as broken shows no value, and fans
  that follow one, or one that has come loose, go back to the firmware instead
  of slowing down. Limits that nobody has set (65261 °C, on many NVMe drives)
  are no longer shown, nor used for the colour of the temperature.
- Fans, on Dell laptops: a fan given back to the firmware because lhwmon did
  not answer for a while is taken again as soon as it does.
- Laptops with an AMD processor: what its graphics measure is the power of the
  whole chip, and was shown as that of the graphics alone. It is now the
  processor's, also without administrator access: on the Power and Processor
  pages, in the graphs, in the logs and in the stability test.
- Devices: a USB 3 device on a USB 2 port, or behind a USB 2 cable or hub, is
  pointed out (Linux 6.9 and later). lhwmon looked for it, but such a device
  calls itself USB 2.1 there and was never recognised.
- Power: a USB-C adapter that adjusts its voltage (PPS) is plugged in; it was
  taken for unplugged. A battery that does not count its charge cycles no
  longer says 0.
- Network: Wi-Fi 7 connections that use several bands at once show the band,
  the channel and the width of each. They showed none.
- Processor: when cores are taken offline while lhwmon runs (a game mode that
  parks them), the load and clock of the others stay with their core, on the
  page, in the report and in `/metrics`. They moved to the core before. Cores
  put online later appear.
- Processor: the governor, the energy preference, the boost and the limits
  follow the power profile. The page and the report showed those of when
  lhwmon was started.
- Processor: the low-power cores of recent Intel laptops have their name, and
  the star marks the best cores of their kind, not every performance core.
- Graphics: the power of Intel Arc cards that only measure their chip, and the
  sustained limit instead of the short one.
- Summary: whether the network is connected, and its speed, are those of now.
  Started at login, before the network was up, lhwmon said "not connected"
  until it was closed.
- Summary: of two drives unplugged together, one could stay in the list until
  something else was plugged in or out.
- Drive health: USB sticks and cards are no longer asked for data they do not
  have; some get stuck on the question. A drive that has died no longer keeps
  the health of the others from being read.
- Storage: ZFS volumes and other disks that exist only in software (bcache,
  DRBD) are no longer listed as drives.
- Disk benchmark: on a very busy computer a test could run out of time before
  reading anything, and still count as done.
- Narrow windows: whatever the language and the font, no page scrolls sideways
  any more, no button loses its text and nothing lies on something else. The
  settings, the stability test, the sensors, the devices and the fans did.
- On desktops in Arabic, Hebrew or Persian the window, which is in English, is
  no longer laid out from right to left, with the numbers of the charts cut.
- The strip of colour to the left of the chosen page is gone (Debian 13).
- An update of the AppImage does not restart lhwmon while a dialog is open.
- Starting lhwmon again while the first copy is frozen says so (exit code 1);
  it used to say that the window was shown. `--sysroot` with a folder that is
  not there is an error, and a wrong `--interval` is told.

## [v0.9.0] - 2026-12-26

### Added

- Fans: the profiles also drive the fans of the laptops whose controller
  Linux can drive (ThinkPad, Dell, HP, Acer, Framework, GPD, OneXPlayer and
  others). They were on the Fans page, but no profile changed them.
- Sensors: the power of AMD graphics cards that only give it as an average.
- Devices plugged in while lhwmon runs appear by themselves, on every page and
  in `--serve`: drives and their file systems, sensors, fan controllers,
  network adapters, PCI devices and monitors, and the sensors of a driver
  loaded meanwhile. They keep the names, corrections and fan settings they
  had, and leave when they are unplugged. Before, lhwmon had to be started
  again (it still has to for an external graphics card, and for the details
  of the memory modules after their driver is loaded).

### Changed

- `--stability-test` ends with exit code 2 when a part of the test did not
  run ("Incomplete"), and no longer with 0.
- Stability test: the desktop Ryzen 7000 and 9000 are stopped at 100 °C and
  no longer at 95, unless you chose a limit yourself. Under full load they
  work at 95 °C by design, so the test ended as soon as they got there. Their
  laptop versions, which work at up to 100 °C, are stopped at 105; the 7000X3D,
  which keep to 89, still at 95.
- Processor cores have the same numbers on every page and in the report; the
  stability test counted them from 1, the Processor page from 0.
- Reports: the name of an encrypted or logical volume has a column of its
  own, left out with the other identifiers.

### Fixed

- Fans: when the readings stop coming (a failing drive or a sensor that hangs
  whoever reads it), the fans go back to the firmware after 15 seconds, and
  the curves take over again once the readings are back. Before, they stayed
  at the last speed. The stability test stops for the same reason.
- Fans: one that cannot be given back to the firmware runs at full speed, says
  so and is tried again; lhwmon used to consider it done.
- Fans: one whose speed is refused goes back to the firmware for a while,
  instead of keeping the last speed that went through.
- Fans: the administrator helper gives them back even when it crashes itself.
- Fans and sensors: a device unplugged and plugged in again is followed under
  its new number; lhwmon went on using the old one, which the system may have
  given to another chip.
- Fans, on Dell laptops: the firmware takes its fans back when lhwmon closes.
  Where it drives all of them or none, lhwmon drives them all too, instead of
  leaving the others at the speed of that moment.
- Fans: the calibration also stops for the temperature of what the fan cools
  (a graphics card), and when no temperature can be read.
- Processor temperature of the first Ryzen X (1600X, 1700X, 1800X, 2700X) and
  Threadrippers: it was 10 to 27 °C above the real one, on every page and for
  the 90 °C at which the fans go to full speed.
- Processor: ARM boards with two kinds of cores show them all (an RK3588 has
  8, lhwmon said 4); hybrid processors show the caches of each kind of core;
  the highest clock is the fastest core's.
- Benchmarks: on recent Intel processors, whose cores have a large L2 and a
  small share of the L3, the L3 speed was that of the L2. Where cores differ,
  each now gets the amount of data that suits it. On those processors only
  compare L3 results made from this version on.
- Drives: an NVMe drive that can have several controllers was listed twice, and
  without temperature, serial number and health.
- Drives: a volume unmounted while lhwmon runs no longer shows the space of
  the file system above it.
- Disk benchmark: the check at the end covers everything that was written, the
  random writes too, and no longer blames the drive for blocks that were never
  written. The folder for the write tests is on the chosen drive also when
  `/home` is a link or a network share.
- Drive health: a disk in light standby is left asleep too.
- Power: laptops with two batteries count both; with one at rest the page said
  "Mains".
- Alerts: a notification service that hangs no longer freezes lhwmon, fans
  included; notifications show lhwmon's icon.
- Closing lhwmon no longer waits for a drive or a sensor that does not answer.
- Tray: started at login, lhwmon waits for the desktop's tray instead of going
  without it for the whole session.
- Private reports: serial numbers, UUIDs and MAC addresses are left out also
  where they are part of something else (the firmware's boot entries, network
  interfaces and sensors named after an address, encrypted volumes), and so are
  user names, disk labels and the names of wireless devices.
- Graphs, recording and the compact panel: a sensor chosen there is no longer
  forgotten when lhwmon runs for a while without its device. The settings of
  a fan controller that is not plugged in are kept too.
- Network: an adapter with no cable is left asleep; lhwmon woke it up at every
  reading. A default route that only refuses traffic is not shown as the way
  to the internet.
- `/metrics`: a fan that stops goes on being reported, at 0.
- Sensors: a fan that stood still when lhwmon started appears once it turns;
  the number of decimals chosen for a sensor applies at once in graphs, tray
  and panel; a temperature that can no longer be read shows a dash and not
  the last value.
- Vulnerabilities: two texts of the kernel for a vulnerable processor were
  shown as "Unknown".

## [v0.8.1] - 2026-12-17

### Added

- Package for openSUSE Leap 16.1, next to the one for Leap 16.0.
- On openSUSE too, where the packages come from
  <https://packages.drsprojects.app>, the bell gives the command that
  installs the new version.
- README: pictures of the pages.

### Changed

- README: the AppImage is the recommended download and the Flatpak is not,
  for what its sandbox takes away; the packages and the package repository
  (experimental) are in the same table.
- The packages for Fedora are built for each release by its number: a new
  Fedora no longer takes the place of the one before it.

## [v0.8.0] - 2026-12-16

### Added

- The AppImage can update itself: "Update and restart" in the bell's menu
  downloads the new version, checks that the project signed it and that it
  starts on this system, puts it in place of the current one and starts
  again. The previous version stays next to it, with `.old` at the end of
  its name. A test, a recording or a fan calibration under way is never cut
  short: lhwmon then waits for you to choose the moment.
- Releases carry `SHA256SUMS.sig`, the Ed25519 signature of `SHA256SUMS`.
- The files of a release carry a signed build provenance: `gh attestation
  verify` tells that this repository built them, from that tag.
- Releases carry the Flatpak too, for x86_64 and aarch64.
- Package for Fedora 44, next to the one for Fedora 45.
- Where the packages come from <https://packages.drsprojects.app>, the bell
  gives the command of the package manager that installs the new version.

### Changed

- The Flatpak repository is at <https://packages.drsprojects.app>, with the
  packages for `apt`, `dnf` and `pacman`, and no longer on GitHub Pages.

### Fixed

- `SHA256SUMS` lists the `.deb` packages with the names they are downloaded
  with.
- AppImage: the check for updates works on every distribution. Up to 0.7.0
  it failed ("TLS initialization failed") wherever OpenSSL is newer than
  the one of Ubuntu 24.04, so there the bell never lit up.
- AppImage: restarting from Settings (a new language, a reset) no longer
  leaves the previous copy's mount behind.

## [v0.7.0] - 2026-12-16

### Added

- A bell at the bottom of the sidebar lights up when a newer version is
  out, with the download made for this system (distribution package or
  AppImage), the release notes, and "Skip this version". lhwmon asks
  GitHub once a day, sends nothing about the computer and installs nothing
  by itself; Settings turns the check off.
- `--check-update` asks from a terminal (exit code 1: a newer version).
- Packages for openSUSE Tumbleweed and Leap 16.0, x86_64 and arm64.
- Debug file, for when a reading is missing or wrong: what the kernel says
  about the hardware in one text file to attach to a report, saved from the
  Report page or with `--debug-file`. Serial numbers, addresses and names
  are left out, and lhwmon sends nothing by itself. `--sysroot` opens it as
  if it were that machine.
- Stability test: a graphics memory test (`--stability-preset gpu-memory`, or
  the "Graphics memory" load in a custom test) fills the card's memory
  with patterns and reads them back.
- Stability test: the errors the hardware itself reports while it runs are
  in the verdict: machine checks, ECC memory, PCI Express. Those corrected
  by the hardware only warn.
- Stability test, new choices in Expert mode: steady or variable load, a
  separate temperature limit for the graphics card, and keeping the
  desktop responsive.

### Changed

- lhwmon now also needs Qt's Network module.
- A second graphics card, as in many laptops, is left to sleep. lhwmon
  does not read it while the system keeps it powered off (asking would
  wake it up), and pauses the readings of an idle one for a few seconds,
  so that it can power down. The Graphics page says when it is asleep.
- Check boxes show a check mark, not just a filled square, and lists and
  number fields have visible arrows, in both themes.
- Benchmarks: the floating-point, AES-256 and SHA3-256 tests now reach what
  the processor can do; they reported a fraction of it. Their older
  results are not compared with the new ones.
- Benchmarks: a run warns when other programs were using the processor
  meanwhile, which makes the results lower than they should be.
- Stability test: a test of which a part could not run ends as
  "Incomplete", with the reason, and no longer as "Passed"; OpenGL without
  a graphics card (software rendering) is recognised and declared.
- Releases carry a SHA256SUMS file to check every download against.
- Continuous integration also checks that every string is translated
  (Italian, English plural forms), runs shellcheck and actionlint on every
  push, checks the formatting of the fuzz targets, and fails a version
  bump that misses the AppStream metadata or CHANGELOG.md.
- The Flatpak repository is published only when the signing key is the
  one users already trust; the release action is pinned to a commit.
- Reset app removes only locations named after lhwmon (or inside a folder
  that is): a wrong path can never take a home folder with it.
- The remote token file is made readable by its owner only again if it
  was found with looser permissions.
- `lhwmon-helper --watchdog-ms` takes 1000 to 60000 and refuses anything
  else.
- README and man page: the remote server speaks plain HTTP; on an
  untrusted network, use an SSH tunnel or a reverse proxy with TLS.
- README: the ready-built Arch package, checking downloads with
  SHA256SUMS, a Flatpak build badge; a repeated paragraph removed.
- The man page says lhwmon never needs root (it may still run as root),
  and lists the memory-module cache.
- The AppStream description lists the main features, in English and
  Italian.
- Tests for fan control, alerts and the sampler, run on every push with
  the memory sanitizers; the audit runs every week and measures how much
  of the code the tests cover.

### Fixed

- The remote server no longer uses a whole processor core when the
  program runs out of open files: it waits a moment and tries again.
- Charts: the scale labels at the top and bottom edges are no longer cut.
- A drive that is slow to answer, or failing, no longer holds up anything
  else: the administrator helper asks drives in the background, so during
  a disk benchmark or a drive health check the window, the other readings
  and the fan curves keep going.
- Closing the window, or waiting, while the administrator password prompt
  is open no longer freezes lhwmon or its readings.
- Fans, Tuning tab: it shows a fan's new settings as soon as a profile is
  applied; before, it kept the old ones, and the next change there put
  them back. Removing a curve's point while dragging it no longer
  crashes.
- Reports made for sharing also leave out asset tags and, when lhwmon
  runs as root, the serial numbers and UUID of the firmware tables.
- Names given by devices, drives and networks are always shown as plain
  text, never read as markup.
- The links to the distribution's website and documentation open when
  clicked.
- Graphs: a chart or CSV file that cannot be saved says so.
- A USB device swapped for another in the same port between two readings
  is noticed.
- Batteries that give a design voltage of zero show their energy.
- The AppImage carries Qt's offscreen plugin: `--report` and
  `--screenshot` with QT_QPA_PLATFORM=offscreen work on a machine without
  a display, where they used to abort.
- Fan control takes a channel back when the firmware, a resume from sleep
  or the helper's own watchdog returned it to automatic; before, speeds
  were sent with no effect.
- Fan control: the 90 °C emergency holds when the temperatures can no
  longer be read, rather than ending.
- Losing administrator access during a fan calibration ends it, instead
  of leaving the page waiting for it.
- Stability test: the safety stop looks at the sensor's own reading too,
  so a correction given to the sensor cannot delay it; errors found in
  the last moments are in the verdict and the exit code; the core-by-core
  test blames the right core when a first result is the wrong one, and
  counts only time really spent on each core.
- Processor power no longer shows an absurd peak after a sleep.
- A file system on a RAID or an LVM over several drives is listed once in
  reports and in `/metrics`, where the duplicate made Prometheus refuse
  everything.
- Names that are not valid UTF-8 (a mount point, a drive) no longer break
  `/metrics` and JSON reports.
- `--interval` with the window goes up to 5000 ms, as in Settings: fan
  curves and safety stops follow it. `--serve` still takes up to 60000.
- A file in the recordings folder with a huge number in its name no longer
  crashes the recording.
- Sensors the driver leaves unnamed get their generated name in the
  interface's language ("Ventola 1", "Controllo ventola 2") rather than
  always in English.
- English plurals read properly ("1 test", "4 devices" instead of
  "device(s)"), also in languages without their own translation.
- The button that removes a chart has a name for screen readers.
- Graphs, alerts and rates no longer go wrong when the system clock is
  set back (a first time sync, a manual change): sample times never go
  backwards, and network, disk and processor-power rates, the fan
  controller's step and the periodic drive-health and remote-report
  reads are timed with the boot clock.
- A disk's busy share reads unknown, not 100 %, after its counters reset.
- A /sys number with a leading zero is read as decimal (010 is 10), not
  octal.
- Error messages from the helper, the disk benchmark and the remote
  server are built in a thread-safe way.
- Fan control: the 90 °C emergency (every controlled fan at full speed)
  now covers fans at a fixed speed too, and watches the processor besides
  each fan's own sensor; it lasts until things are 5 °C cooler, so the
  fans do not pump around the limit.
- Stability test: without a processor temperature it says at the start
  that it cannot stop itself on heat, and a temperature that disappears
  during the test (a driver failing, a sensor hanging) stops the test
  rather than leaving the load unguarded.
- The autostart entry writes a backslash or a newline in the program's
  path as a desktop entry must, so an odd AppImage path cannot break it.
- A graph of a reading with a huge value that barely moves (around
  10^17) no longer hangs the window while drawing its scale.

## [v0.6.0] - 2026-12-09

### Added

- **Settings page** (under Application in the sidebar): theme, mode,
  language, temperature unit, refresh interval, starting at login and
  where lhwmon keeps its data, in one place, with Tray and panel as its
  second tab. The interface language can be
  chosen (the desktop's, English or Italian) instead of always following
  the desktop; the refresh interval, until now only `--interval`, is saved
  and applies at once; starting at login writes the desktop's autostart
  entry (for the AppImage, the AppImage file; in the Flatpak, the desktop's
  own settings do it).
- **Reset app**: puts lhwmon back as on its first start (every setting,
  per-machine sensor names, graphs, alerts, recording, tray, panel and fan
  profiles, the cache, starting at login), optionally the saved benchmark
  results and the remote monitoring token too, then starts it again.
  Recorded files are never touched; fans go back to the firmware first.
- **Manual page** (`man lhwmon`), installed by the .deb, .rpm and Arch
  packages; a test keeps it in step with `--help`.
- **Distribution packages**: `.deb` for Debian 13, Ubuntu 24.04 and
  26.04, `.rpm` for Fedora (x86_64 and arm64 each) and the Arch package,
  attached to every release next to the AppImages, with the Arch
  `PKGBUILD` ready for the AUR. They install the administrator helper
  where the system keeps such programs, with its polkit action, so fan
  control and root-only sensors ask for the password through the
  desktop's own prompt.
  Each is built in a container of its distribution, with the unit tests,
  then installed in a fresh one with only the dependencies it declares
  and run there.
- **Light theme**, and a theme that follows the desktop's light or dark
  setting (through the desktop portal, which Flatpak, GNOME and KDE all
  offer), switching as soon as the desktop does: chosen in Settings
  (desktop, light, dark), or with `--theme system|light|dark`. The
  theme changes in place, without restarting. The colours of both are
  checked by the tests for contrast: body text at least 7:1, secondary
  text 4.5:1, status colours 3:1, on every background.
- **Remote monitoring**: `--serve [host:]port` runs with no window and no
  display and serves the readings over HTTP: `/metrics` in the Prometheus
  text format (processor load, clocks, temperature and power, memory and
  swap, every hardware monitoring sensor that is wired, graphics cards,
  drives and file systems, network traffic, batteries; base units,
  counters for totals), `/api/v1/metrics` the same as JSON,
  `/api/v1/sensors` every sensor as the app names it, `/api/v1/report` the
  whole machine without identifiers, `/health` for health checks. Every
  other request needs the token, as a Bearer token or a browser's password;
  it is made at random on first use in `~/.config/lhwmon/remote-token`
  (owner only), or taken from `LHWMON_TOKEN`; `--serve-new-token` replaces
  it. IPv4 and IPv6, one request per connection, size and time limits.
- **Monitor test** page (Tools): full-screen patterns on the chosen screen,
  drawn in device pixels so a line is one pixel of the panel at any
  scaling: black level and white level (16 near-black and near-white
  steps), gamma (1-pixel stripes around patches for 1.8 to 2.6), grey ramps
  (smooth and in 64, 32 and 16 bands), sharpness (1-pixel lines and checks,
  text from 20 to 8 pixels), grid and circles fitted to the resolution,
  edges with marks every 10 pixels for overscan, colour bars, colour ramps,
  nine solid colours for dead or stuck pixels, uniformity and backlight
  bleed, and moving blocks at three speeds with the frame rate actually
  shown next to the screen's. A help line says what to look for; arrows,
  clicks and Esc move through them. Expert mode shows the screen's scale,
  size and pixel density. `--monitor-test <pattern>` opens one from the
  command line.
- **Disk benchmark** page (Tools): sequential reads in 1 MiB blocks (8 in
  flight and one), random reads in 4 KiB blocks (32 in flight and one) and
  access time, read straight from the whole drive with direct I/O, so no
  cache of the system flatters the result; IOPS, mean and slowest response
  in Expert mode. Reading never changes anything; when the drive is not
  readable by the user it goes through the helper (new `disk-read` request,
  read-only, whole drives only, protocol version 3). Writing is off until
  asked for twice, the box and then a confirmation at start, and goes only
  to a temporary file in a folder on that drive, created already deleted
  (O_TMPFILE) and with its space reserved up front, never past a safety
  margin of free space; afterwards everything written is read back and
  checked, and data that comes back different is reported as such. Runs are
  saved and compared with the same drive's earlier ones; Expert mode picks
  the tests, the time per test, the size of the test file and the folder.
- **Benchmarks** page (Tools): memory read, write and copy bandwidth and
  latency; L1, L2 and L3 cache bandwidth and latency (sized from the
  processor's caches); integer and double-precision multiply-add speed on
  one thread and on all; AES-256 in counter mode (AES-NI or the ARMv8
  crypto extension where present) and SHA3-256; LZ77 compression and
  decompression. Every test checks its own results, so a machine that
  computes wrong gets "Wrong result" and not a number. Each finished run is
  saved and compared with an earlier one, test by test, as a percentage
  (better in green, worse in red); the Saved tab puts any two runs side by
  side. Expert mode picks the groups, the threads and the time per test,
  and names, deletes, imports and exports runs to compare machines.
  `--benchmark` runs them all from the command line and prints the results.
- **Stability test** page (Tools): the processor (integer and floating
  point, with AVX2 and FMA where the processor has them), its caches, a
  large share of the free memory and the graphics card (an OpenGL shader
  drawn off-screen) at full load, with every result checked: calculations
  must give the same answer as at the start, memory and cache must read
  back what was written, the GPU's picture must match its first frame.
  Live charts of temperature, clock, power and load for processor and
  graphics card; throttling detection (Intel thermal throttle counters, the
  processor clock falling more than 10 % below its best under the same
  load, NVIDIA clock limit reasons); a safety stop at a temperature limit
  (95 °C by default). At the end a verdict, the events with their times and
  the minimum, average and maximum of every sensor during the test. Expert
  mode sets the threads, the share of memory, the limit and whether to stop
  at the first error, and shows the checked rounds of each load.
  `--stability-test <seconds>` runs one from the command line, with an exit
  code for scripts.
- **Targeted stability tests** for overclocking, next to the custom choice
  of parts: most heat (small Fourier transforms inside the caches, in turn
  with fused multiply-add), large data (transforms bigger than the caches,
  for the memory controller and the memory), mixed, most power (a
  register-blocked matrix multiplication near the processor's peak
  speed), core by core (a single thread moved from core to core, each at
  its highest boost clock, with every core's time and errors on the
  Results tab), variable load (the full load switched on and off in steps
  from 0.1 to 2 seconds), memory and caches, graphics card, and the whole
  system (processor and graphics card at once). The transforms are run
  back and the matrix products checked against a checksum, so even a first
  wrong answer counts. Expert mode chooses the vector instructions
  (AVX-512, AVX2 + FMA or SSE2) and the time per core;
  `--stability-preset` picks the test on the command line.

### Changed

- **Sidebar sections close and open** with a click on their name
  (Overview, Hardware, Software, Control, Tools, Application); lhwmon
  remembers which are closed, and opens one again when a page in it is
  asked for (`--page`, the tray menu).
- **One window per user**: starting lhwmon again (from the menu, a
  terminal, at login) brings the running window forward, out of the tray
  or minimised, on the page given with `--page`, and quits, instead of
  opening a second copy with its own sensors, alerts and fan control. A
  test run from the command line (`--stability-test`, `--benchmark`,
  `--monitor-test`) says lhwmon is already running and exits with 2;
  `--report`, `--screenshot`, `--sysroot` and `--serve` run apart. The lock
  is let go by the system when lhwmon exits or crashes, and works across
  the Flatpak's sandboxes.
- The temperature unit is chosen in Settings: its switch at the bottom of
  the sidebar is gone.
- **Tray and panel** moved into Settings, as its second tab
  (`--page settings/tray`; `--page desktop` still leads there).

### Fixed

- `--help` and `--version` describe themselves in Italian too (Qt's own
  descriptions were English only).
- `--version` and `--help` work without a display (over SSH, in a
  container), and starting the window without one now says so and exits
  instead of aborting with a core dump.
- The AVX2/FMA code of the stability test's floating-point load was only
  picked on processors the compiler knew as Haswell or newer Intel ones:
  AMD processors ran the plain copy. It is now chosen by the instructions
  the processor has.

## [v0.5.0] - 2026-12-08

### Added

- **Flatpak**, for x86_64 and aarch64, from lhwmon's own signed repository
  on GitHub Pages: `flatpak remote-add --user lhwmon
  https://anto294.github.io/lhwmon/lhwmon.flatpakrepo`, then `flatpak
  install --user lhwmon io.github.anto294.lhwmon`, or one click on the
  install page. It reads the host's OS release, kernel modules, systemd,
  hardware databases and package counts, not the runtime's. Fan control,
  drive health and root-only sensors need administrator access, which a
  sandbox never grants: the app says so and points to the AppImage. The
  sandbox does not see mount points or free space either.

- **Report** page (Tools): everything the pages show in one file, as a web
  page (HTML, readable in light and dark), plain text (for a forum post or
  an email) or JSON (for scripts): summary, operating system, motherboard
  and firmware, processor, memory and its modules, graphics cards and
  monitors, drives with their partitions and health, network, PCI and USB
  devices, power, and every sensor reading. Save it or copy it. Serial
  numbers, MAC addresses, UUIDs, the host name, network addresses and the
  Wi-Fi network name are left out unless you untick the option (in JSON
  their keys are dropped). Expert mode picks the parts and shows a preview
  of exactly what will be saved. `--report <file>` writes one from the
  command line without opening the window (`--report-identifiers` keeps
  the identifiers).
- **Board profiles**: on over a hundred known motherboards (ASRock, ASUS,
  Biostar, Gigabyte, Intel, MSI, Supermicro) the Super I/O channels get
  the board's own names and scaling, so `in4` reads "+12V" at 12 V instead
  of "Voltage 4" at 1 V, and inputs the board does not wire are hidden
  like unused channels. The profiles are the board configurations of
  lm-sensors, converted by `tools/import-board-profiles.py`; names and
  corrections you set still take precedence. The chip's tooltip and the
  Motherboard page say which profile is in use.
- **Diagnostics** page (new Tools group): why a sensor is missing, and how
  to fix it. One check per area, all without root: the processor
  temperature driver (k10temp, coretemp); the Super I/O chip of a desktop
  board, with its likely driver (it87 on Gigabyte, nct6775 on ASUS, MSI,
  ASRock) or, when the driver is loaded and found nothing, the ACPI
  resource conflict and its fix; `drivetemp` for SATA drives; energy
  counters only the administrator can read; NVIDIA cards without the
  management library (with the install command on Arch, Debian, Ubuntu
  and Fedora), waiting for a reboot after a driver update, or on nouveau.
  Fixes are shown as commands to copy; "Check again" runs the checks after
  you apply them. The Sensors page shows how many fixes there are.
- **About** window, from the version number at the bottom of the sidebar
  or the tray menu: version, build, system and desktop, where settings
  are kept, licence and credits; links to the project, its issues and
  releases, and how to support it; "Copy system details" for bug reports.

### Fixed

- Faster start: the memory modules' SPD EEPROMs, which take over a second
  each to read, are kept in the user's cache (`~/.cache/lhwmon`); later
  starts only check a few identifying bytes of each module (about 0.1 s)
  and read it again in full only when it changed. On a PC with four DDR4
  modules the window now appears in about 1 second instead of 6.

## [v0.4.0] - 2026-12-08

### Added

- **Tray and panel** page. A tray icon shows the reading of a sensor you
  pick (the processor temperature at first) and turns red while an alert
  is raised; hovering it lists the panel's readings. Click it to show or
  hide the window, middle click for the panel; its menu also starts and
  stops recording. Closing the window can keep lhwmon running in the
  tray, and lhwmon can start there. The compact panel is a small
  borderless window with the readings you tick, in a column or a row,
  in three text sizes and with a see-through background; it stays on top
  of other windows, is dragged anywhere and shows alerts in red.
- **Alerts** page. An alert watches any sensor (or CPU, memory, GPU and
  network figure): above or below a threshold, for at least so many
  seconds. Then it shows a desktop notification, plays the warning sound
  and/or runs a command, which gets the sensor, value and threshold in
  its environment; optionally again when the reading is back to normal.
  "Ends when back by" (hysteresis) and a quiet time keep a hovering
  reading from firing again and again. The page shows each alert's
  reading and state live, and what happened recently; alerts also go
  into a running log as markers.
- **Logging** page. Tick any sensors (the same list as the Graphs page)
  and record them to CSV, for spreadsheets, or JSON Lines, for scripts:
  one row every 1 to 3600 seconds, with local times and the names,
  corrections and temperature unit you chose. Each recording opens a new
  file and notes its start and end; markers ("game started") can be added
  while it runs. Files can also be split every day or past a size, and the
  oldest deleted beyond a count. Recording can start when lhwmon opens.
- **Graphs** page. Drag sensors onto charts, along with processor load,
  clock and power, memory in use, graphics card temperature, load, power,
  clocks and fan (NVIDIA included) and network traffic. Charts group
  channels of the same unit and keep the last hour. Choose a window from
  1 minute to 1 hour, zoom with the wheel, drag to look back, read every
  value under the cursor, double-click to follow live again. Each chart
  saves as a PNG image or its samples as a CSV file. The layout is kept
  per machine.
- Sensor customisation. Right-click a sensor to rename, hide or move it,
  or open its settings (also with a double-click): a multiplier and an
  offset to correct the reading, with a preview of the result, and the
  number of decimals. Chips can be renamed, hidden and moved too. Hidden
  items come back with the "Hidden" switch. Everything is saved per
  machine. Corrections change the values shown on every page; fan control
  keeps using the readings as the chip reports them.
- Temperatures in °C or °F, on every page, switched at the bottom of the
  sidebar.
- **Power** page. Overview: where the power comes from (mains, battery or
  UPS, with the USB-C adapter's rating), the battery's charge, charge or
  discharge rate, time left, health against its original capacity, charge
  cycles and charge limit; processor and graphics card power with a
  history chart; the batteries of wireless mice, keyboards and headsets;
  and the power-saving mode (firmware power mode, processor energy
  preference, boost, sleep mode). Expert mode adds a Batteries tab with
  every figure of each battery, adapter and UPS, and a Settings tab with
  the power settings in effect (frequency driver and governor, energy
  preference and its choices, sleep modes, hibernation, PCIe link, USB and
  sound card power saving). No administrator access needed.
- **Operating system** page. Overview: the distribution with its version,
  editions, links and installed packages (pacman, dpkg, apk, Flatpak,
  Snap); the kernel with its build date, preemption model, loaded modules
  and whether it is tainted, naming the modules responsible; desktop and
  its version, display server, computer name, language, time zone and
  clock synchronisation; start time, uptime, load, threads, suspend count
  and init system with its version. Expert mode adds a Kernel tab (the
  command line with what each parameter does, compiler, linker and build
  options, lockdown, security modules, every taint flag explained), a
  Modules tab (every loaded module with size, users, version and flags,
  filterable and sortable) and a Boots tab (the boot history from
  `/var/log/wtmp`, with boots that ended without a clean shutdown
  flagged). No administrator access needed.

## [v0.3.0] - 2026-12-06

### Added

- **Memory** page. Overview: memory in use, available, swap and module
  temperature tiles; what fills the RAM (applications and system, cache,
  free); memory and swap history; the installed modules (size, type,
  maker and part number, rated speed and XMP) with their live temperature.
  Expert mode adds a Modules tab with everything each module's SPD says
  (DDR4 including XMP profiles, DDR5 JEDEC data and XMP / EXPO presence),
  read without administrator access, and a Details tab with the
  `/proc/meminfo` breakdown, swap devices, zram and zswap.
- **Motherboard** page. Overview: the board, the firmware version with its
  date and age, Secure Boot state, the TPM, the firmware startup time, and
  the motherboard, firmware and system details (vendor placeholders such
  as "To be filled by O.E.M." are hidden). Expert mode adds a Boot tab
  (UEFI boot entries in boot order with the one that started this boot,
  their partition and file, the boot loader, firmware and boot loader
  times, resume time, Secure Boot mode) and a Platform tab (Super I/O
  sensor chip with its driver and port, TPM interface and hash banks, ACPI
  power profile, real-time clock and watchdog, ACPI tables, every
  readable SMBIOS field). All of it without administrator access.
- **Graphics** page. Overview, per card: load, temperature (with hotspot
  and memory), power against its limit, video memory, core and memory
  clocks, fan, and the load history; plus the connected monitors. Expert
  mode adds a Details tab (identification, driver and video BIOS versions,
  memory, maximum clocks, PCIe link now and at most, NVIDIA performance
  state and what holds the clocks back, video encoder and decoder use) and
  a Monitors tab decoding each display's EDID (maker, model, manufacture
  date, size, native mode, refresh range and FreeSync, input, HDR).
  amdgpu, i915, xe and nouveau are read from sysfs; NVIDIA cards through
  the NVIDIA management library when installed, with a clear message when
  it is missing or the driver was updated without a restart.
- **Storage** page. Overview, per drive: read and write speed with
  history, busy time, temperature, a health verdict (Good, Needs
  attention, Failing) with the wear, hours in use and data written, and
  the space left on each mounted file system. Expert mode adds a Health
  tab (the whole NVMe health log: spare blocks, endurance used, data
  read and written, power cycles, unsafe shutdowns, data errors, every
  temperature sensor; or the SATA SMART attributes with their limits and
  the last self-test) and a Drives tab (model, serial, firmware, PCIe /
  SATA / USB link, controller, sector size, partition table, scheduler,
  activity since boot including TRIM, and the partitions with type, file
  system, label and mount point, through LUKS, LVM and RAID). Everything
  but drive health works without administrator access.
- **Network** page. Overview: how the machine reaches the internet
  (interface and gateway for IPv4 and IPv6, DNS servers behind
  systemd-resolved, active VPN tunnels), then per adapter download and
  upload speed with history, the link speed, or for Wi-Fi the signal,
  network name, band, channel and link rate, and its addresses. Expert
  mode adds an Addresses tab (every interface including VPNs, containers
  and bridges, with state, MAC, MTU and each address with its scope) and
  an Adapters tab (device name, driver and firmware version, PCIe or USB
  link, the speeds the adapter and the other end support with a note when
  the link runs slower, auto-negotiation, connector, link changes; for
  Wi-Fi the access point, channel width, signal and beacon strength, send
  and receive rates with standard, streams, MCS and guard interval,
  transmit power, connection time and resent frames; traffic, packets,
  errors and drops since boot). Read from sysfs, ethtool and nl80211,
  without administrator access.
- **Devices** page. Overview: the PCI devices that matter, by kind
  (graphics, storage, network, audio, USB controllers, others), each with
  its driver and live PCIe link (and the link it can do), a warning for a
  device without a driver; and what is plugged into the USB ports (kind,
  maker, speed, power drawn), with a note when a USB 3 device runs at
  USB 2 speed. Expert mode adds a PCI tab (the whole tree behind each
  bridge, with ids, subsystem, driver, link now and at most, link power
  saving, power state, Resizable BAR, memory windows, IOMMU group and
  interrupt) and a USB tab (controller, root hubs, hubs and devices by
  port, with speed, supported USB version, power, sleep state, serial
  number, functions and their drivers). USB devices plugged in or removed
  show up live. Names from `pci.ids` and `usb.ids` (the AppImage carries
  both). No administrator access needed.
- Administrator helper: NVMe health log and SATA SMART requests (protocol
  version 2).
- Summary: the Memory row names the modules ("4 × 16 GB DDR4").

### Fixed

- Decimal numbers read from the kernel ("2.5 GT/s", "1.5" Mbit/s USB
  speed) were cut at the point under a language with a decimal comma,
  such as Italian: a PCIe 1.0 link showed as "2,0 GT/s".
- Summary: the chassis type is now translated.
- Tile grids: an added tile that did not change the column count (the
  sixth of six) was not shown.

## [v0.2.0] - 2026-12-05

### Added

- **Fans** page. Overview: every fan header live with its speed, duty and
  what drives it, and profiles for the motherboard headers (Firmware,
  Silent, Balanced, Performance, Full speed). Tuning (Expert mode): per fan,
  firmware control, a fixed duty or a temperature curve edited by dragging
  points, following any temperature sensor, with hysteresis, minimum duty,
  optional zero-RPM stop, spin-up kick and limits on how fast the speed
  changes. Calibration measures a fan's full speed, stall and start duty and
  finds which speed reading belongs to the output. Settings are saved per
  machine. Fail-safe: above 90 °C every controlled fan runs at full speed;
  a lost temperature hands the fan back to the firmware; closing lhwmon (or
  a crash) restores every fan.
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
