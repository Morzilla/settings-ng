include(ECMAddTests)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
ecm_add_test(clocktest.cpp ../byhand.cpp ../timeservice.cpp ../written.cpp ../zones.cpp
    TEST_NAME clocktest
    LINK_LIBRARIES Qt::Test Qt::DBus KF6::ConfigCore KF6::I18n KF6::I18nLocaleData ICU::i18n ICU::uc)
target_include_directories(clocktest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
