include(ECMAddTests)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
ecm_add_test(nighttest.cpp ../nightrules.cpp TEST_NAME nighttest LINK_LIBRARIES Qt::Test Qt::DBus KF6::ConfigCore KNightTime)
target_include_directories(nighttest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
