include(ECMAddTests)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
ecm_add_test(screenstest.cpp ../places.cpp ../state.cpp ../uses.cpp ../wayback.cpp
    TEST_NAME screenstest
    LINK_LIBRARIES Qt::Test Qt::Gui KF6::Screen)
include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)
ng_use_screen_names(screenstest)
target_include_directories(screenstest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
