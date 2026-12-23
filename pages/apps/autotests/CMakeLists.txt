include(ECMAddTests)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
ecm_add_test(appstest.cpp ../uses.cpp ../associations.cpp
    TEST_NAME appstest
    LINK_LIBRARIES ng_history Qt::Test KF6::ConfigCore KF6::CoreAddons KF6::Service)
target_include_directories(appstest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
