# The parts that Settings NG's own pages share (cards, rows, colours): QML files that go into each page's plugin beside
# its own, so that a page uses them by name with no module to install.
set(NG_COMMON_QML_DIR ${CMAKE_CURRENT_LIST_DIR})

function(ng_use_common_qml target)
    file(GLOB files CONFIGURE_DEPENDS "${NG_COMMON_QML_DIR}/*.qml")
    qt_add_resources(${target} "ngcommon_${target}" PREFIX "/kcm/${target}" BASE "${NG_COMMON_QML_DIR}" FILES ${files})
endfunction()
