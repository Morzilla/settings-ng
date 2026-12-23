include(ECMAddTests)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
ecm_add_test(nearbytest.cpp ../nearby.cpp TEST_NAME nearbytest LINK_LIBRARIES Qt::Test)
target_include_directories(nearbytest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
