# Settings NG: the sound page of the mock-up of 2026-12-21, on Plasma's own audio module (org.kde.plasma.private.volume);
# KDE's full page stays, as the advanced one
kcmutils_add_qml_kcm(kcm_ngsound SOURCES ngsound.cpp)
target_link_libraries(kcm_ngsound PRIVATE Qt::Quick KF6::CoreAddons KF6::KCMUtilsQuick)
