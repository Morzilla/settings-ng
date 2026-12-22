include(ECMAddTests)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
ecm_add_test(powertest.cpp ../batteries.cpp ../powersettings.cpp
    TEST_NAME powertest
    LINK_LIBRARIES Qt::Test Qt::DBus KF6::ConfigCore KF6::Service)
target_include_directories(powertest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
