include(ECMAddTests)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
ecm_add_test(pathstest.cpp ../secondscreen.cpp ../batterysaver.cpp ../../pages/power/powersettings.cpp
    TEST_NAME pathstest
    LINK_LIBRARIES Qt::Test Qt::DBus Qt::Gui Qt::Qml KF6::ConfigCore KF6::Service KF6::Screen)
target_include_directories(pathstest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/.. ${CMAKE_SOURCE_DIR}/pages/power)
target_compile_definitions(pathstest PRIVATE -DHEADPHONES="${CMAKE_CURRENT_SOURCE_DIR}/../ui/headphones.mjs" -DBATTERY="${CMAKE_CURRENT_SOURCE_DIR}/../ui/battery.mjs")
