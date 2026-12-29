include(ECMAddTests)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
ecm_add_test(windowstest.cpp ../rules.cpp ../edges.cpp ../effects.cpp ../layouts.cpp ../../access/settings.cpp
    TEST_NAME windowstest
    LINK_LIBRARIES Qt::Test Qt::Gui KF6::ConfigCore KF6::CoreAddons)
target_include_directories(windowstest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)

ecm_add_test(undotest.cpp ../ngwindows.cpp ../kwinlink.cpp ../rules.cpp ../edges.cpp ../effects.cpp ../layouts.cpp ../../access/settings.cpp
    TEST_NAME windowsundotest
    LINK_LIBRARIES Qt::Test Qt::Gui Qt::DBus KF6::ConfigCore KF6::CoreAddons KF6::I18n KF6::KCMUtilsQuick)
target_include_directories(windowsundotest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)

# (an effect of KWin's to be found on the disk: its name and nothing else)
add_library(ng_test_blur MODULE plugin/plugin.cpp)
target_link_libraries(ng_test_blur PRIVATE Qt::Core)
set_target_properties(ng_test_blur PROPERTIES PREFIX "" OUTPUT_NAME better_blur_dx LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/plugins/kwin/effects/plugins)
# (and one nobody has heard of)
add_library(ng_test_newblur MODULE plugin/plugin.cpp)
target_link_libraries(ng_test_newblur PRIVATE Qt::Core)
set_target_properties(ng_test_newblur PROPERTIES PREFIX "" OUTPUT_NAME somebodys_blur_ng LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/newer/kwin/effects/plugins)
add_dependencies(windowstest ng_test_blur ng_test_newblur)
target_compile_definitions(windowstest PRIVATE NG_TEST_PLUGINS="${CMAKE_CURRENT_BINARY_DIR}/plugins" NG_TEST_NEWER="${CMAKE_CURRENT_BINARY_DIR}/newer")
