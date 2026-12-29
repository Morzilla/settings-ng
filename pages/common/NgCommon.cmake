# The parts that Settings NG's own pages share (cards, rows, colours): QML files that go into each page's plugin beside
# its own, so that a page uses them by name with no module to install.
set(NG_COMMON_QML_DIR ${CMAKE_CURRENT_LIST_DIR})

function(ng_use_common_qml target)
    file(GLOB files CONFIGURE_DEPENDS "${NG_COMMON_QML_DIR}/*.qml" "${NG_COMMON_QML_DIR}/*.svg")
    qt_add_resources(${target} "ngcommon_${target}" PREFIX "/kcm/${target}" BASE "${NG_COMMON_QML_DIR}" FILES ${files})
    ng_compile_qml(${target} BASE ${NG_COMMON_QML_DIR} FILES ${files})
    # (and the page's own, which kcmutils_add_qml_kcm has put in the plugin already)
    set(own ${CMAKE_CURRENT_SOURCE_DIR}/ui)
    file(GLOB_RECURSE files CONFIGURE_DEPENDS "${own}/*.qml" "${own}/*.js" "${own}/*.mjs")
    ng_compile_qml(${target} BASE ${own} FILES ${files})
endfunction()

# Files of another page that this one shows too: ng_borrow_qml(<target> <the other page's ui folder> <names…>)
function(ng_borrow_qml target base)
    list(TRANSFORM ARGN PREPEND "${base}/" OUTPUT_VARIABLE files)
    file(RELATIVE_PATH from ${CMAKE_SOURCE_DIR} ${base})
    string(MAKE_C_IDENTIFIER "${from}" from)
    qt_add_resources(${target} "borrowed_${from}_${target}" PREFIX "/kcm/${target}" BASE "${base}" FILES ${files})
    ng_compile_qml(${target} BASE ${base} FILES ${files})
endfunction()

# The page's QML and scripts, compiled while the program is built. Without this every file of a page (twenty to fifty) is
# read and compiled the first time the page is opened, a good part of the wait after an installation: KCMUtils puts a page's
# files in its plugin as they are, and Qt's own way (qt_add_qml_module) wants them in a module, at another address. So the
# same tool is run here on each file, with the address the page has (qrc:/kcm/<page>/…).
# Only byte code, which needs to know nothing of the types used. The sources stay in the plugin too, and are compiled when
# the page is opened, as before, if Qt has become another version than the one the page was built with.
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Qml)

function(ng_compile_qml target)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "BASE" "FILES")
    set(out ${CMAKE_CURRENT_BINARY_DIR}/compiled_${target})
    # (the name of the second file is not ours to choose: by it the tool knows that it has to write the list of the others)
    set(loader ${out}/${target}_qmlcache_loader.cpp)
    get_target_property(begun ${target} NG_QML_ADDRESSES)
    if(NOT begun)
        file(GENERATE OUTPUT ${out}/addresses.rsp CONTENT "$<JOIN:$<TARGET_PROPERTY:${target},NG_QML_ADDRESSES>,\n>\n")
        add_custom_command(OUTPUT ${loader}
            COMMAND Qt6::qmlcachegen --resource-name qmlcache_${target} -o ${loader} @${out}/addresses.rsp
            DEPENDS ${out}/addresses.rsp Qt6::qmlcachegen
            VERBATIM)
        set_source_files_properties(${loader} PROPERTIES SKIP_AUTOGEN ON)
        # (what comes of the files is compiled in one go: some six hundred small sources otherwise, a minute or more each time)
        file(GENERATE OUTPUT ${out}/pages.cpp CONTENT "$<JOIN:$<TARGET_PROPERTY:${target},NG_QML_UNITS>,\n>\n")
        set_source_files_properties(${out}/pages.cpp PROPERTIES GENERATED ON SKIP_AUTOGEN ON)
        target_sources(${target} PRIVATE ${loader} ${out}/pages.cpp)
        target_link_libraries(${target} PRIVATE Qt6::Qml)
    endif()
    list(FILTER ARG_FILES INCLUDE REGEX "\\.(qml|js|mjs)$")
    foreach(file ${ARG_FILES})
        file(RELATIVE_PATH name ${ARG_BASE} ${file})
        string(MAKE_C_IDENTIFIER "${name}" unit)
        set(unit ${out}/${unit}.cpp)
        add_custom_command(OUTPUT ${unit}
            COMMAND ${CMAKE_COMMAND} -E make_directory ${out}
            COMMAND Qt6::qmlcachegen --bare --only-bytecode --resource-path /kcm/${target}/${name} -o ${unit} ${file}
            DEPENDS ${file} Qt6::qmlcachegen
            VERBATIM)
        set_property(SOURCE ${out}/pages.cpp APPEND PROPERTY OBJECT_DEPENDS ${unit})
        set_property(TARGET ${target} APPEND PROPERTY NG_QML_UNITS "#include \"${unit}\"")
        set_property(TARGET ${target} APPEND PROPERTY NG_QML_ADDRESSES /kcm/${target}/${name})
    endforeach()
endfunction()

# What a screen is called (see screennames.h).
function(ng_use_screen_names target)
    target_sources(${target} PRIVATE ${NG_COMMON_QML_DIR}/screennames.cpp ${NG_COMMON_QML_DIR}/screennames.h)
    target_include_directories(${target} PRIVATE ${NG_COMMON_QML_DIR})
endfunction()

# What the computer has (a battery, a touchpad, a Wi-Fi card…): for a page that speaks of them only where they are there.
function(ng_use_computer_parts target)
    find_package(Qt6 CONFIG REQUIRED COMPONENTS DBus)
    target_sources(${target} PRIVATE ${CMAKE_SOURCE_DIR}/app/computerparts.cpp ${CMAKE_SOURCE_DIR}/app/computerparts.h)
    target_include_directories(${target} PRIVATE ${CMAKE_SOURCE_DIR}/app)
    target_link_libraries(${target} PRIVATE Qt::DBus KF6::CoreAddons)
endfunction()
