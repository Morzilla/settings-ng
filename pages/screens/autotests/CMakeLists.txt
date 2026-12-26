include(ECMAddTests)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
ecm_add_test(screenstest.cpp ../names.cpp ../places.cpp ../state.cpp ../uses.cpp ../wayback.cpp
    TEST_NAME screenstest
    LINK_LIBRARIES Qt::Test Qt::Gui KF6::Screen)
target_include_directories(screenstest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
