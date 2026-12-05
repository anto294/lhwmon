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
)
target_link_libraries(lhwcore_tests PRIVATE lhwcore)
add_test(NAME lhwcore_tests COMMAND lhwcore_tests)
