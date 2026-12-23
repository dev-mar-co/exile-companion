cmake_minimum_required(VERSION 3.25)
project(ExileCompanion VERSION 0.1.0 LANGUAGES CXX
    DESCRIPTION "Price checking companion for Path of Exile 2")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(EC_BUILD_TESTS "Build the automated tests" ON)
option(EC_WARNINGS_AS_ERRORS "Treat warnings in our code as errors" OFF)
option(EC_SANITIZE "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickTemplates2 Widgets LinguistTools)
qt_standard_project_setup(REQUIRES 6.8 I18N_SOURCE_LANGUAGE en I18N_TRANSLATED_LANGUAGES pt_BR)

include(cmake/CompilerOptions.cmake)

add_subdirectory(src/core)
add_subdirectory(src/services)
add_subdirectory(src/platform)
add_subdirectory(src/app)
add_subdirectory(tools)

# The data pack is a set of files of its own, so that it can be updated alone.
# In the build tree it lies beside the executables, as on Windows.
add_custom_target(ec_data ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
        ${PROJECT_SOURCE_DIR}/data ${CMAKE_BINARY_DIR}/bin/data
    COMMENT "Copying the data pack")

if(EC_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

include(GNUInstallDirs)
install(TARGETS exile-companion RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(UNIX AND NOT APPLE)
    install(DIRECTORY data/en DESTINATION ${CMAKE_INSTALL_DATADIR}/exile-companion/data)
    install(FILES data/NOTICE DESTINATION ${CMAKE_INSTALL_DATADIR}/exile-companion/data)
    install(FILES packaging/linux/exile-companion.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES resources/icons/exile-companion.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
endif()
