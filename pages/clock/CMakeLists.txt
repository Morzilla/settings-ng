# Settings NG: Date & time, on systemd's service for them (org.freedesktop.timedate1), which asks for the password by
# itself; KDE's page stays, for the rest
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS DBus)
# (the names of cities, countries and hours in the user's language, as Plasma's own clock has them)
find_package(ICU REQUIRED COMPONENTS i18n uc)
include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)

set(clock_logic byhand.cpp byhand.h timeservice.cpp timeservice.h written.cpp written.h zones.cpp zones.h)
kcmutils_add_qml_kcm(kcm_ngclock SOURCES ngclock.cpp ngclock.h ${clock_logic})
ng_use_common_qml(kcm_ngclock)
# (the button that does what one came for, of the page "Look"; the row that goes to another page, of "Accessibility")
qt_add_resources(kcm_ngclock "nglook_kcm_ngclock" PREFIX "/kcm/kcm_ngclock" BASE "${CMAKE_SOURCE_DIR}/pages/look/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/look/ui/MainButton.qml" "${CMAKE_SOURCE_DIR}/pages/look/ui/Tones.qml")
qt_add_resources(kcm_ngclock "ngaccess_kcm_ngclock" PREFIX "/kcm/kcm_ngclock" BASE "${CMAKE_SOURCE_DIR}/pages/access/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/access/ui/GoRow.qml")
target_link_libraries(kcm_ngclock PRIVATE Qt::Quick Qt::DBus KF6::ConfigCore KF6::CoreAddons KF6::I18nLocaleData KF6::KCMUtilsQuick ICU::i18n ICU::uc)

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
