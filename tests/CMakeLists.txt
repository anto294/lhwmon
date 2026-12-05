# Unit tests for lhwcore. Self-contained: no test framework and no Qt, so
# they build wherever lhwcore does. Each test builds the /sys or /proc
# files it needs in a temp dir (see FakeRoot in TestSupport.h).
add_executable(lhwcore_tests
    test_main.cpp
    test_sysfs.cpp
    test_hwmon.cpp
    test_proc.cpp
    test_sysinfo.cpp
    test_devices.cpp
    test_series.cpp
    test_cpu.cpp
    test_privileged.cpp
    test_fancontrol.cpp
    test_memory.cpp
    test_firmware.cpp
)
target_link_libraries(lhwcore_tests PRIVATE lhwcore)
# End-to-end test spawns the real helper against a synthetic tree.
add_dependencies(lhwcore_tests lhwmon-helper)
target_compile_definitions(lhwcore_tests PRIVATE LHWMON_HELPER_PATH="$<TARGET_FILE:lhwmon-helper>")
add_test(NAME lhwcore_tests COMMAND lhwcore_tests)
