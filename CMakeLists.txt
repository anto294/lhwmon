cmake_minimum_required(VERSION 3.20)
project(lhwmon VERSION 0.11.1 LANGUAGES CXX ASM)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(LHWMON_BUILD_APP "Build the Qt application (needs Qt6)" ON)
# Off for the Flatpak: no new privileges in the sandbox, so the helper and
# its polkit action would only be dead weight.
option(LHWMON_INSTALL_HELPER "Install lhwmon-helper and its polkit action" ON)
include(CTest)  # BUILD_TESTING, on by default

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra)
endif()

# Hardware readers (/sys, /proc, DMI, hwmon, pci.ids, ...): plain C++17 with
# no Qt dependency, shared by the app and the unit tests. Every reader goes
# through lhw::SysFs, whose root prefix lets the tests run against synthetic
# /sys trees instead of the machine they build on.
add_library(lhwcore STATIC
    src/core/SysFs.cpp
    src/core/Hwmon.cpp
    src/core/ProcStats.cpp
    src/core/Programs.cpp
    src/core/SystemInfo.cpp
    src/core/PciIds.cpp
    src/core/Devices.cpp
    src/core/Format.cpp
    src/core/Series.cpp
    src/core/CpuDetails.cpp
    src/core/Rapl.cpp
    src/core/Privileged.cpp
    src/core/FanControl.cpp
    src/core/Memory.cpp
    src/core/Firmware.cpp
    src/core/Gpu.cpp
    src/core/DrmUsage.cpp
    src/core/GpuSleep.cpp
    src/core/Edid.cpp
    src/core/Storage.cpp
    src/core/Network.cpp
    src/core/DebugFile.cpp
    src/core/DeviceTree.cpp
    src/core/DeviceWatch.cpp
    src/core/Power.cpp
    src/core/OsInfo.cpp
    src/core/SensorSettings.cpp
    src/core/Clock.cpp
    src/core/History.cpp
    src/core/LongHistory.cpp
    src/core/SensorLog.cpp
    src/core/Alerts.cpp
    src/core/Smart.cpp
    src/core/Diagnostics.cpp
    src/core/BoardProfiles.cpp
    src/core/Report.cpp
    src/core/Stress.cpp
    src/core/Bench.cpp
    src/core/DiskBench.cpp
    src/core/Json.cpp
    src/core/Score.cpp
    src/core/ScoreFile.cpp
    src/core/ScoreRunner.cpp
    src/core/ScoreWork.cpp
    src/core/MonitorTest.cpp
    src/core/Remote.cpp
    src/core/Palette.cpp
    src/core/AppSettings.cpp
    src/core/SingleInstance.cpp
    src/core/Ed25519.cpp
    src/core/Updates.cpp
    src/core/HardwareErrors.cpp
)
target_include_directories(lhwcore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/core)
# The timed work of the score, as machine code made once for everybody: see
# src/core/score/jobs.cpp and docs/SCORE.md. Without it (another processor)
# lhwmon has no score.
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$" AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_sources(lhwcore PRIVATE src/core/score/x86-64-v3.s src/core/score/x86-64-v1.s)
    target_compile_definitions(lhwcore PUBLIC LHWMON_SCORE_X86)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$" AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_sources(lhwcore PRIVATE src/core/score/aarch64.s)
    target_compile_definitions(lhwcore PUBLIC LHWMON_SCORE_ARM)
endif()
# What an official build seals the scores with, from ci/score-seal.sh: in the
# environment, or in a file for builds that see nothing of it (the Flatpak).
set(LHWMON_SCORE_SEAL "$ENV{LHWMON_SCORE_SEAL}")
if(NOT LHWMON_SCORE_SEAL AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/score-seal.txt")
    file(STRINGS score-seal.txt LHWMON_SCORE_SEAL LIMIT_COUNT 1)
endif()
if(LHWMON_SCORE_SEAL AND NOT LHWMON_SCORE_SEAL MATCHES "^${PROJECT_VERSION}:[A-Za-z0-9._-]+:[A-Za-z0-9+/=]+:[A-Za-z0-9+/=]+$")
    message(FATAL_ERROR "LHWMON_SCORE_SEAL is not a seal for lhwmon ${PROJECT_VERSION}")
endif()
configure_file(src/core/ScoreSeal.h.in generated/ScoreSeal.h @ONLY)
target_include_directories(lhwcore PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
# NVML is opened with dlopen (libc on glibc 2.34+, libdl before).
find_package(Threads REQUIRED)
target_link_libraries(lhwcore PUBLIC ${CMAKE_DL_LIBS} Threads::Threads)

# The only part that runs as root (through pkexec): lhwcore and libc, no Qt.
add_executable(lhwmon-helper src/helper/main.cpp)
target_link_libraries(lhwmon-helper PRIVATE lhwcore)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

# libFuzzer targets for the parsers (clang only; see fuzz/CMakeLists.txt).
option(LHWMON_BUILD_FUZZERS "Build the libFuzzer targets in fuzz/" OFF)
if(LHWMON_BUILD_FUZZERS)
    add_subdirectory(fuzz)
endif()

# -DLHWMON_BUILD_APP=OFF builds just lhwcore and its tests, without Qt.
if(NOT LHWMON_BUILD_APP)
    return()
endif()

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Svg DBus Network LinguistTools)

# Everything but main(): a library, so that the app and its tests compile it
# once and the tests can reach all of it.
add_library(lhwui STATIC
    src/ui/Motion.cpp
    src/ui/Theme.cpp
    src/ui/Icons.cpp
    src/ui/Format.cpp
    src/ui/Widgets.cpp
    src/ui/Sampler.cpp
    src/ui/SystemProfile.cpp
    src/ui/SummaryPage.cpp
    src/ui/SensorsPage.cpp
    src/ui/SensorPrefs.cpp
    src/ui/ChannelPicker.cpp
    src/ui/Channels.cpp
    src/ui/CompactPanel.cpp
    src/ui/Desktop.cpp
    src/ui/DesktopPage.cpp
    src/ui/GraphsPage.cpp
    src/ui/GraphChart.cpp
    src/ui/HistoryKeeper.cpp
    src/ui/Recording.cpp
    src/ui/SensorLogger.cpp
    src/ui/LoggingPage.cpp
    src/ui/AlertManager.cpp
    src/ui/AlertsPage.cpp
    src/ui/AboutDialog.cpp
    src/ui/ProcessorPage.cpp
    src/ui/ProgramsCard.cpp
    src/ui/MemoryPage.cpp
    src/ui/BoardPage.cpp
    src/ui/GraphicsPage.cpp
    src/ui/StoragePage.cpp
    src/ui/NetworkPage.cpp
    src/ui/DevicesPage.cpp
    src/ui/PowerPage.cpp
    src/ui/ChargeDialog.cpp
    src/ui/OsPage.cpp
    src/ui/Privileges.cpp
    src/ui/FanManager.cpp
    src/ui/FansPage.cpp
    src/ui/DiagnosticsPage.cpp
    src/ui/ReportBuilder.cpp
    src/ui/ReportPage.cpp
    src/ui/GpuStress.cpp
    src/ui/StabilityPage.cpp
    src/ui/BenchmarkPage.cpp
    src/ui/DiskBenchmarkPage.cpp
    src/ui/ScoreChart.cpp
    src/ui/ScorePage.cpp
    src/ui/ScoreStore.cpp
    src/ui/MonitorTestPage.cpp
    src/ui/RemoteService.cpp
    src/ui/AppControl.cpp
    src/ui/AppImageUpdater.cpp
    src/ui/UpdateChecker.cpp
    src/ui/SettingsCopy.cpp
    src/ui/SettingsPage.cpp
    src/ui/MainWindow.cpp
)
target_include_directories(lhwui PUBLIC src src/ui)
# The entry in the desktop's menu, for an AppImage to put itself there.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS packaging/linux/io.github.anto294.lhwmon.desktop)
file(READ packaging/linux/io.github.anto294.lhwmon.desktop LHWMON_DESKTOP_ENTRY)
configure_file(src/ui/DesktopEntry.h.in generated/DesktopEntry.h @ONLY)
target_include_directories(lhwui PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(lhwui PUBLIC lhwcore Qt6::Widgets Qt6::Svg Qt6::DBus Qt6::Network)
# Single source of the version number (project() above).
target_compile_definitions(lhwui PUBLIC LHWMON_VERSION="${PROJECT_VERSION}")

add_executable(lhwmon src/main.cpp resources/resources.qrc)
target_link_libraries(lhwmon PRIVATE lhwui)
add_dependencies(lhwmon lhwmon-helper)

# UI language: English is written directly in the code (tr() calls);
# Italian is the one extra translation, compiled at build time and embedded
# as a resource (:/i18n/lhwmon_it.qm), so nothing extra needs deploying.
# lhwmon_en.ts holds only the English plural forms ("1 test", "2 tests"),
# also the fallback for any language without its own translation.
if(Qt6_VERSION VERSION_GREATER_EQUAL 6.7)
    qt_add_translations(lhwmon
        SOURCE_TARGETS lhwmon lhwui
        TS_FILES i18n/lhwmon_it.ts
        PLURALS_TS_FILE i18n/lhwmon_en.ts
    )
else()
    # Older Qt has no plurals-only file: both compile the same way, but
    # update the translations (lhwmon_lupdate) with Qt 6.7 or later, or
    # lhwmon_en.ts fills up with every other string.
    qt_add_translations(lhwmon
        TS_FILES i18n/lhwmon_it.ts i18n/lhwmon_en.ts
    )
endif()

# Installed layout for system packages and the AppImage: binary in bin/,
# desktop entry, AppStream metadata and the icon set under the app id.
include(GNUInstallDirs)
set(LHWMON_APP_ID io.github.anto294.lhwmon)
install(TARGETS lhwmon RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
# System packages: the helper in libexec plus a polkit action naming it, so
# the password prompt says what it is for and is remembered for a while.
if(LHWMON_INSTALL_HELPER)
    install(TARGETS lhwmon-helper RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
    configure_file(packaging/linux/${LHWMON_APP_ID}.policy.in ${CMAKE_CURRENT_BINARY_DIR}/${LHWMON_APP_ID}.policy @ONLY)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${LHWMON_APP_ID}.policy
            DESTINATION ${CMAKE_INSTALL_DATADIR}/polkit-1/actions)
endif()
install(FILES packaging/linux/lhwmon.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
install(FILES packaging/linux/${LHWMON_APP_ID}.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES packaging/linux/${LHWMON_APP_ID}.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES resources/icons/app.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps RENAME ${LHWMON_APP_ID}.svg)
foreach(size 16 32 48 64 128 256 512)
    install(FILES img/icon/${size}.png
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps RENAME ${LHWMON_APP_ID}.png)
endforeach()

# The manual page documents every option of --help, and only those.
if(BUILD_TESTING)
    add_subdirectory(tests/ui)
    add_test(NAME manpage
             COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/check-manpage.sh
                     $<TARGET_FILE:lhwmon> ${CMAKE_CURRENT_SOURCE_DIR}/packaging/linux/lhwmon.1)
    # --help reads the saved language: a settings folder of the build's own.
    set_tests_properties(manpage PROPERTIES ENVIRONMENT "XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/test-config")
endif()
