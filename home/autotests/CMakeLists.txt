include(ECMAddTests)
include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test)
ecm_add_test(pathstest.cpp ../secondscreen.cpp ../batterysaver.cpp ../../pages/power/powersettings.cpp
    TEST_NAME pathstest
    LINK_LIBRARIES Qt::Test Qt::DBus Qt::Gui Qt::Qml KF6::ConfigCore KF6::Service KF6::Screen)
ng_use_screen_names(pathstest)
target_include_directories(pathstest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/.. ${CMAKE_SOURCE_DIR}/pages/power)
target_compile_definitions(pathstest PRIVATE -DHEADPHONES="${CMAKE_CURRENT_SOURCE_DIR}/../ui/headphones.mjs" -DBATTERY="${CMAKE_CURRENT_SOURCE_DIR}/../ui/battery.mjs")

ecm_add_test(partstest.cpp ${CMAKE_SOURCE_DIR}/app/computerparts.cpp
    TEST_NAME partstest
    LINK_LIBRARIES Qt::Test Qt::DBus Qt::Gui KF6::CoreAddons)
ng_use_screen_names(partstest)
target_include_directories(partstest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/.. ${CMAKE_SOURCE_DIR}/app)

# (what the home puts together, on the same sources as the pages it comes from)
set(pages ${CMAKE_SOURCE_DIR}/pages)
ecm_add_test(summarytest.cpp ../computer.cpp ../netlink.cpp ../brightness.cpp ../nightlight.cpp ../attention.cpp ../recentchanges.cpp ../toppages.cpp ../pagevalues.cpp
    ${pages}/power/powersettings.cpp ${pages}/power/batteries.cpp ${pages}/night/kwinlight.cpp ${pages}/night/nightrules.cpp
    ${pages}/control/checks.cpp ${pages}/control/changes.cpp ${pages}/control/names.cpp ${pages}/look/themes.cpp
    ${CMAKE_SOURCE_DIR}/app/computerparts.cpp
    TEST_NAME summarytest
    LINK_LIBRARIES ng_history Qt::Test Qt::DBus Qt::Gui KF6::ConfigCore KF6::ConfigGui KF6::CoreAddons KF6::Service KF6::Screen KNightTime)
ng_use_screen_names(summarytest)
target_include_directories(summarytest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/.. ${pages}/power ${pages}/night ${pages}/control ${pages}/look ${CMAKE_SOURCE_DIR}/app)
