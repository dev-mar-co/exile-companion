# Developer tool: shows how an item text is understood, without the interface.
qt_add_executable(ec-cli ec_cli.cpp)
target_link_libraries(ec-cli PRIVATE ec_core ec_services ec_options)
target_compile_definitions(ec-cli PRIVATE EC_VERSION="${PROJECT_VERSION}")
set_target_properties(ec-cli PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
