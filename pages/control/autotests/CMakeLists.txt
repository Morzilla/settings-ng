include(ECMAddTests)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
ecm_add_test(controltest.cpp ../checks.cpp ../names.cpp
    TEST_NAME controltest
    LINK_LIBRARIES ng_history Qt::Test Qt::DBus Qt::Gui KF6::ConfigCore KF6::CoreAddons)
target_include_directories(controltest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
