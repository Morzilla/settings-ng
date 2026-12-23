include(ECMAddTests)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
ecm_add_test(soundthemestest.cpp ../soundthemes.cpp
    TEST_NAME soundthemestest
    LINK_LIBRARIES Qt::Test KF6::ConfigCore)
target_include_directories(soundthemestest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
