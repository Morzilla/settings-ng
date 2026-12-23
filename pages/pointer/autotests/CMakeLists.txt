include(ECMAddTests)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
ecm_add_test(pointertest.cpp ../devices.cpp TEST_NAME pointertest LINK_LIBRARIES Qt::Test)
target_include_directories(pointertest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
