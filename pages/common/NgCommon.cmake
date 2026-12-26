# The parts that Settings NG's own pages share (cards, rows, colours): QML files that go into each page's plugin beside
# its own, so that a page uses them by name with no module to install.
set(NG_COMMON_QML_DIR ${CMAKE_CURRENT_LIST_DIR})

function(ng_use_common_qml target)
    file(GLOB files CONFIGURE_DEPENDS "${NG_COMMON_QML_DIR}/*.qml" "${NG_COMMON_QML_DIR}/*.svg")
    qt_add_resources(${target} "ngcommon_${target}" PREFIX "/kcm/${target}" BASE "${NG_COMMON_QML_DIR}" FILES ${files})
endfunction()

# What the computer has (a battery, a touchpad, a Wi-Fi card…): for a page that speaks of them only where they are there.
function(ng_use_computer_parts target)
    find_package(Qt6 CONFIG REQUIRED COMPONENTS DBus)
    target_sources(${target} PRIVATE ${CMAKE_SOURCE_DIR}/app/computerparts.cpp ${CMAKE_SOURCE_DIR}/app/computerparts.h)
    target_include_directories(${target} PRIVATE ${CMAKE_SOURCE_DIR}/app)
    target_link_libraries(${target} PRIVATE Qt::DBus KF6::CoreAddons)
endfunction()
