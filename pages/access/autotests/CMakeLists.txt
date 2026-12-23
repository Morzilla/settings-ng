include(ECMAddTests)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Test Qml)
ecm_add_test(accesstest.cpp ../settings.cpp ../sight.cpp ../reader.cpp
    TEST_NAME accesstest
    LINK_LIBRARIES Qt::Test Qt::Gui Qt::DBus Qt::Qml KF6::ConfigCore)
target_include_directories(accesstest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_compile_definitions(accesstest PRIVATE COLOURS_FILE="${CMAKE_CURRENT_SOURCE_DIR}/../ui/colours.mjs")
