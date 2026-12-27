include(ECMAddTests)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
ecm_add_test(pageturntest.cpp ../pageturn.cpp ../pageturn.h
    TEST_NAME pageturntest
    LINK_LIBRARIES Qt::Test Qt::Core)
target_include_directories(pageturntest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
