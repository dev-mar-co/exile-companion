find_package(Qt6 6.8 REQUIRED COMPONENTS Test)

function(ec_add_test name)
    cmake_parse_arguments(ARG "" "" "SOURCES;LIBRARIES" ${ARGN})
    add_executable(${name} ${ARG_SOURCES})
    target_link_libraries(${name} PRIVATE ${ARG_LIBRARIES} Qt6::Test ec_options)
    target_compile_definitions(${name} PRIVATE
        EC_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
        EC_DATA="${PROJECT_SOURCE_DIR}/data/en")
endfunction()

foreach(name IN ITEMS keycombo itemtext settings gamedata statmatcher itemparser pricing modifiersearch comparison tradequery
        ratelimiter imageaccess tradeanswers tradesite listingsearch bulksearch rates historystore)
    ec_add_test(tst_${name} SOURCES unit/tst_${name}.cpp LIBRARIES ec_services)
    add_test(NAME ${name} COMMAND tst_${name})
endforeach()
foreach(name IN ITEMS panelrules itemcapture pricecheck itemhistory)
    ec_add_test(tst_${name} SOURCES unit/tst_${name}.cpp LIBRARIES ec_app)
    add_test(NAME ${name} COMMAND tst_${name})
endforeach()
set_tests_properties(panelrules itemcapture pricecheck itemhistory PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# Runs the application against a stand-in for the game, on a private X server.
# It never touches the desktop session.
find_program(EC_XVFB_RUN xvfb-run)
find_program(EC_OPENBOX openbox)
find_program(EC_XDOTOOL xdotool)
if(UNIX AND NOT APPLE AND EC_XVFB_RUN AND EC_OPENBOX AND EC_XDOTOOL)
    ec_add_test(fakegame SOURCES integration/fakegame.cpp LIBRARIES Qt6::Widgets)
    foreach(name IN ITEMS overlay_x11 pricepanel_x11)
        ec_add_test(tst_${name} SOURCES integration/tst_${name}.cpp LIBRARIES ec_app ec_appplugin)
        target_compile_definitions(tst_${name} PRIVATE
            EC_FAKEGAME="$<TARGET_FILE:fakegame>" EC_OPENBOX="${EC_OPENBOX}" EC_XDOTOOL="${EC_XDOTOOL}")
        add_dependencies(tst_${name} fakegame)
        add_test(NAME ${name}
            COMMAND ${EC_XVFB_RUN} -a -s "-screen 0 1920x1080x24" $<TARGET_FILE:tst_${name}>)
        set_tests_properties(${name} PROPERTIES TIMEOUT 90
            ENVIRONMENT "QT_QPA_PLATFORM=xcb;QT_QUICK_BACKEND=software")
    endforeach()
else()
    message(STATUS "The X11 overlay test needs xvfb-run, openbox and xdotool: skipped")
endif()
