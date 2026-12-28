# Unit tests for lhwcore. Self-contained: no test framework and no Qt, so
# they build wherever lhwcore does. Each test builds the /sys or /proc
# files it needs in a temp dir (see FakeRoot in TestSupport.h).
add_executable(lhwcore_tests
    test_main.cpp
    test_sysfs.cpp
    test_hwmon.cpp
    test_proc.cpp
    test_programs.cpp
    test_sysinfo.cpp
    test_devices.cpp
    test_series.cpp
    test_cpu.cpp
    test_privileged.cpp
    test_fancontrol.cpp
    test_memory.cpp
    test_firmware.cpp
    test_gpu.cpp
    test_drmusage.cpp
    test_gpusleep.cpp
    test_storage.cpp
    test_network.cpp
    test_debugfile.cpp
    test_devicetree.cpp
    test_devicewatch.cpp
    test_power.cpp
    test_osinfo.cpp
    test_sensorsettings.cpp
    test_history.cpp
    test_longhistory.cpp
    test_sensorlog.cpp
    test_alerts.cpp
    test_diagnostics.cpp
    test_boardprofiles.cpp
    test_report.cpp
    test_stress.cpp
    test_bench.cpp
    test_diskbench.cpp
    test_json.cpp
    test_score.cpp
    test_monitortest.cpp
    test_remote.cpp
    test_palette.cpp
    test_appsettings.cpp
    test_singleinstance.cpp
    test_ed25519.cpp
    test_updates.cpp
    test_hardwareerrors.cpp
)
target_link_libraries(lhwcore_tests PRIVATE lhwcore)
# Where the score comes from, compiled here to be compared with the frozen code
# lhwmon carries (src/core/score/jobs.cpp).
target_sources(lhwcore_tests PRIVATE ../src/core/score/jobs.cpp ../src/core/score/compiler.cpp)
set_source_files_properties(../src/core/score/jobs.cpp PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")
# End-to-end test spawns the real helper against a synthetic tree.
add_dependencies(lhwcore_tests lhwmon-helper)
target_compile_definitions(lhwcore_tests PRIVATE LHWMON_HELPER_PATH="$<TARGET_FILE:lhwmon-helper>"
                           LHWMON_SCORE_RULES="${PROJECT_SOURCE_DIR}/docs/SCORE.md")
add_test(NAME lhwcore_tests COMMAND lhwcore_tests)
set_tests_properties(lhwcore_tests PROPERTIES ENVIRONMENT
    "LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/lsan.supp:print_suppressions=0")
# The frozen code of the score: another byte is another scale.
add_test(NAME score_frozen
         COMMAND ${CMAKE_COMMAND} -DDIR=${PROJECT_SOURCE_DIR}/src/core/score
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/check-frozen.cmake)
