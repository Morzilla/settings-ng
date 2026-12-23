# Settings NG: its first page, a module of its own (in place of KDE's Quick Settings)
find_package(PlasmaActivitiesStats ${PROJECT_DEP_VERSION} REQUIRED)
find_package(KF6 REQUIRED COMPONENTS KCMUtils)
find_package(KF6Screen ${PROJECT_DEP_VERSION} REQUIRED)

kcmutils_add_qml_kcm(kcm_ngsettingshome SOURCES nghome.cpp nghome.h reading.cpp reading.h
    secondscreen.cpp secondscreen.h batterysaver.cpp batterysaver.h
    # (PowerDevil's settings: the same reading and writing as the page "Power & battery")
    ${CMAKE_SOURCE_DIR}/pages/power/powersettings.cpp ${CMAKE_SOURCE_DIR}/pages/power/powersettings.h
    # (what there is to look at: the same checks as the page "Check-up")
    ${CMAKE_SOURCE_DIR}/pages/control/checks.cpp ${CMAKE_SOURCE_DIR}/pages/control/checks.h
    # (light, dark or automatic: the same choice as the page "Look")
    ${CMAKE_SOURCE_DIR}/pages/look/themes.cpp ${CMAKE_SOURCE_DIR}/pages/look/themes.h
    ${CMAKE_SOURCE_DIR}/pages/look/lookundo.cpp ${CMAKE_SOURCE_DIR}/pages/look/lookundo.h)
target_include_directories(kcm_ngsettingshome PRIVATE ${CMAKE_SOURCE_DIR}/app ${CMAKE_BINARY_DIR}/app ${CMAKE_SOURCE_DIR}/pages/control ${CMAKE_SOURCE_DIR}/pages/look ${CMAKE_SOURCE_DIR}/pages/power)
target_link_libraries(kcm_ngsettingshome PRIVATE
    ng_history
    Qt::Quick
    Qt::DBus
    KF6::I18n
    KF6::KCMUtilsQuick
    KF6::ConfigCore
    KF6::ConfigGui
    KF6::CoreAddons
    KF6::KCMUtils
    KF6::Service
    KF6::Screen
    Plasma::ActivitiesStats
)
target_compile_definitions(kcm_ngsettingshome PRIVATE -DPROJECT_VERSION="${PROJECT_VERSION}")

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
