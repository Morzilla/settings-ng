include(ECMAddTests)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
ecm_add_test(looktest.cpp ../lookundo.cpp ../themes.cpp
    TEST_NAME looktest
    LINK_LIBRARIES ng_history Qt::Test Qt::Gui KF6::ConfigCore KF6::ConfigGui KF6::CoreAddons)
target_include_directories(looktest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
