# Tests of the app itself, everything but main() (lhwui): what drives the
# fans, raises the alerts, reads the sensors, writes the reports. No window
# is needed (offscreen). Same small harness as lhwcore_tests (no Qt Test),
# same synthetic trees; the settings go to a temporary folder.
add_executable(lhwui_tests
    test_ui_main.cpp
    test_fanmanager.cpp
    test_alertmanager.cpp
    test_drivealerts.cpp
    test_sampler.cpp
    test_appimageupdater.cpp
    test_appcontrol.cpp
    test_reportbuilder.cpp
    test_remoteservice.cpp
    test_stabilitypage.cpp
    test_sensorspage.cpp
    test_hotplug.cpp
    test_mainwindow.cpp
    test_layout.cpp
    test_diskbenchmarkpage.cpp
    test_scorepage.cpp
    test_powerpage.cpp
    test_graphs.cpp
    test_look.cpp
    test_summarypage.cpp
    test_programscard.cpp
    test_settingscopy.cpp
)
target_include_directories(lhwui_tests PRIVATE ${PROJECT_SOURCE_DIR}/tests)
target_link_libraries(lhwui_tests PRIVATE lhwui)
target_compile_definitions(lhwui_tests PRIVATE LHWMON_HELPER_PATH="$<TARGET_FILE:lhwmon-helper>")
add_dependencies(lhwui_tests lhwmon-helper)
# The Italian texts, the longest: for the test of the layout.
set(LHWMON_ITALIAN "${CMAKE_CURRENT_BINARY_DIR}/lhwmon_it.qm")
add_custom_command(OUTPUT "${LHWMON_ITALIAN}"
    COMMAND Qt6::lrelease -silent "${PROJECT_SOURCE_DIR}/i18n/lhwmon_it.ts" -qm "${LHWMON_ITALIAN}"
    DEPENDS "${PROJECT_SOURCE_DIR}/i18n/lhwmon_it.ts")
add_custom_target(lhwui_tests_italian DEPENDS "${LHWMON_ITALIAN}")
add_dependencies(lhwui_tests lhwui_tests_italian)
target_compile_definitions(lhwui_tests PRIVATE LHWMON_ITALIAN="${LHWMON_ITALIAN}")
add_test(NAME lhwui_tests COMMAND lhwui_tests)
set_tests_properties(lhwui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
