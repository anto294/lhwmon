# Tests of the app itself, everything but main() (lhwui): what drives the
# fans, raises the alerts, reads the sensors, writes the reports. No window
# is needed (offscreen). Same small harness as lhwcore_tests (no Qt Test),
# same synthetic trees; the settings go to a temporary folder.
add_executable(lhwui_tests
    test_ui_main.cpp
    test_fanmanager.cpp
    test_alertmanager.cpp
    test_sampler.cpp
    test_appimageupdater.cpp
    test_reportbuilder.cpp
    test_remoteservice.cpp
    test_stabilitypage.cpp
    test_sensorspage.cpp
    test_hotplug.cpp
    test_mainwindow.cpp
    test_diskbenchmarkpage.cpp
)
target_include_directories(lhwui_tests PRIVATE ${PROJECT_SOURCE_DIR}/tests)
target_link_libraries(lhwui_tests PRIVATE lhwui)
target_compile_definitions(lhwui_tests PRIVATE LHWMON_HELPER_PATH="$<TARGET_FILE:lhwmon-helper>")
add_dependencies(lhwui_tests lhwmon-helper)
add_test(NAME lhwui_tests COMMAND lhwui_tests)
set_tests_properties(lhwui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
