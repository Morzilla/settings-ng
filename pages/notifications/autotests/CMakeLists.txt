include(ECMAddTests)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
ecm_add_test(notifytest.cpp ../notifysettings.cpp ../senders.cpp
    TEST_NAME notifytest
    LINK_LIBRARIES Qt::Test Qt::Gui KF6::ConfigCore KF6::CoreAddons KF6::Service)
target_include_directories(notifytest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
