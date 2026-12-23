# Settings NG: the history of the settings that change, with an undo; a small service of the user's session, off until
# the page "Check-up" (pages/control) turns it on
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS DBus Gui)

add_library(ng_history STATIC configfile.cpp configfile.h policy.cpp policy.h history.cpp history.h)
set_target_properties(ng_history PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(ng_history PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ng_history PUBLIC Qt::Core PRIVATE KF6::ConfigCore)

add_executable(ng-settings-history main.cpp tellers.cpp tellers.h
    # (the way of the page "Accessibility" to have KWin let go of a key held by the sticky ones)
    ${CMAKE_SOURCE_DIR}/pages/access/settings.cpp ${CMAKE_SOURCE_DIR}/pages/access/settings.h)
target_include_directories(ng-settings-history PRIVATE ${CMAKE_SOURCE_DIR}/pages/access)
target_link_libraries(ng-settings-history PRIVATE ng_history Qt::DBus Qt::Gui KF6::ConfigCore)
install(TARGETS ng-settings-history DESTINATION ${KDE_INSTALL_LIBEXECDIR})

# The unit names the program by its whole path, which is known only when installing ("cmake --install --prefix" can
# move the lot): it is written then, not when configuring.
install(CODE "
    set(libexec \"${KDE_INSTALL_LIBEXECDIR}\")
    set(units \"${KDE_INSTALL_SYSTEMDUSERUNITDIR}\")
    get_filename_component(libexec \"\${libexec}\" ABSOLUTE BASE_DIR \"\${CMAKE_INSTALL_PREFIX}\")
    get_filename_component(units \"\${units}\" ABSOLUTE BASE_DIR \"\${CMAKE_INSTALL_PREFIX}\")
    set(NG_HISTORY_EXEC \"\${libexec}/ng-settings-history\")
    configure_file(\"${CMAKE_CURRENT_SOURCE_DIR}/ng-settings-history.service.in\" \"${CMAKE_CURRENT_BINARY_DIR}/ng-settings-history.service\" @ONLY)
    file(INSTALL DESTINATION \"\${units}\" TYPE FILE FILES \"${CMAKE_CURRENT_BINARY_DIR}/ng-settings-history.service\")
")

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
