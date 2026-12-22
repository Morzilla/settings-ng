include(ECMAddTests)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
ecm_add_test(locktest.cpp ../locksettings.cpp ../lockfacts.cpp ${CMAKE_SOURCE_DIR}/pages/look/themes.cpp
    TEST_NAME locktest
    LINK_LIBRARIES Qt::Test Qt::Gui KF6::ConfigCore KF6::ConfigGui KF6::CoreAddons)
target_include_directories(locktest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/.. ${CMAKE_SOURCE_DIR}/pages/look)
