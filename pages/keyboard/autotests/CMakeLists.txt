include(ECMAddTests)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
ecm_add_test(keyboardtest.cpp ../keyrules.cpp ../layouts.cpp ../keymap.cpp TEST_NAME keyboardtest LINK_LIBRARIES Qt::Test KF6::ConfigCore PkgConfig::XkbCommon)
target_include_directories(keyboardtest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
