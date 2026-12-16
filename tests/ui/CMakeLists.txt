# Tests of the parts of the app that need Qt but no window: what drives the
# fans, raises the alerts and reads the sensors. Same small harness as
# lhwcore_tests (no Qt Test), same synthetic trees; the settings go to a
# temporary folder. Only the sources under test are compiled again.
set(UI ${PROJECT_SOURCE_DIR}/src/ui)
add_executable(lhwui_tests
    test_ui_main.cpp
    test_fanmanager.cpp
    test_alertmanager.cpp
    test_sampler.cpp
    test_appimageupdater.cpp
    ${UI}/AlertManager.cpp
    ${UI}/AppImageUpdater.cpp
    ${UI}/Channels.cpp
    ${UI}/FanManager.cpp
    ${UI}/Format.cpp
    ${UI}/Privileges.cpp
    ${UI}/Sampler.cpp
    ${UI}/SensorLogger.cpp
    ${UI}/SensorPrefs.cpp
    ${UI}/SystemProfile.cpp
)
target_include_directories(lhwui_tests PRIVATE ${PROJECT_SOURCE_DIR}/tests ${PROJECT_SOURCE_DIR}/src ${UI})
target_link_libraries(lhwui_tests PRIVATE lhwcore Qt6::Widgets Qt6::DBus Qt6::Network)
target_compile_definitions(lhwui_tests PRIVATE LHWMON_HELPER_PATH="$<TARGET_FILE:lhwmon-helper>")
add_dependencies(lhwui_tests lhwmon-helper)
add_test(NAME lhwui_tests COMMAND lhwui_tests)
set_tests_properties(lhwui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
