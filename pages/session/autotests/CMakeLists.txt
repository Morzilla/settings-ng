include(ECMAddTests)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
ecm_add_test(sessiontest.cpp ../shapes.cpp ../commands.cpp ../parts.cpp ../entries.cpp ../sessionrules.cpp ../units.cpp
    TEST_NAME sessiontest
    LINK_LIBRARIES ng_history Qt::Test KF6::ConfigCore KF6::CoreAddons KF6::Service)
target_include_directories(sessiontest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
