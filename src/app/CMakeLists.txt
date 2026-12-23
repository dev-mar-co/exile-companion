# The application as a library, so that the tests can use the real thing.
qt_add_library(ec_app STATIC)

set(ec_qml
    ../ui/Theme.qml
    ../ui/Words.qml
    ../ui/components/AppButton.qml
    ../ui/components/CheckMark.qml
    ../ui/components/Chip.qml
    ../ui/components/ChoiceFlow.qml
    ../ui/components/Notice.qml
    ../ui/components/NumberField.qml
    ../ui/components/ScrollMark.qml
    ../ui/price/ItemFilterChip.qml
    ../ui/price/ItemCardView.qml
    ../ui/price/ItemTitle.qml
    ../ui/price/LeagueChoice.qml
    ../ui/price/ModifierPicker.qml
    ../ui/price/ListingItem.qml
    ../ui/price/ListingOptions.qml
    ../ui/price/OfferList.qml
    ../ui/price/PricePanel.qml
    ../ui/price/PriceResults.qml
    ../ui/price/SellerCell.qml
    ../ui/price/StatFilterItem.qml
    ../ui/components/AppText.qml
    ../ui/components/AppSwitch.qml
    ../ui/components/AppIcon.qml
    ../ui/components/AppTextField.qml
    ../ui/components/Card.qml
    ../ui/history/CompareView.qml
    ../ui/history/HistoryItem.qml
    ../ui/components/HotkeyField.qml
    ../ui/components/PageView.qml
    ../ui/components/SegmentedControl.qml
    ../ui/components/SettingRow.qml
    ../ui/components/SidebarItem.qml
    ../ui/components/StatusDot.qml
    ../ui/pages/AboutPage.qml
    ../ui/pages/HistoryPage.qml
    ../ui/pages/OverviewPage.qml
    ../ui/pages/SettingsPage.qml
    ../ui/overlay/PanelWindow.qml
    ../ui/MainWindow.qml
)
foreach(file IN LISTS ec_qml)
    get_filename_component(name ${file} NAME)
    set_source_files_properties(${file} PROPERTIES QT_RESOURCE_ALIAS ${name})
endforeach()
set_source_files_properties(../ui/Theme.qml ../ui/Words.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(ec_app
    URI ExileCompanion
    VERSION 1.0
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/ExileCompanion
    QML_FILES ${ec_qml}
    SOURCES
        appcontext.h appcontext.cpp
        application.h application.cpp
        history/historyrows.h
        history/itemhistory.h history/itemhistory.cpp
        itemcapture.h itemcapture.cpp
        overlaycontroller.h overlaycontroller.cpp
        panelrules.h panelrules.cpp
        price/filteredits.h price/filteredits.cpp
        price/itemcard.h price/itemcard.cpp
        price/pricecheck.h price/pricecheck.cpp
        price/pricerows.h
        price/rowmodel.h
        singleinstance.h singleinstance.cpp
)
# The generated type registration includes the headers by file name.
target_include_directories(ec_app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/price
    ${CMAKE_CURRENT_SOURCE_DIR}/history
    ${PROJECT_SOURCE_DIR}/src/services/config)
target_link_libraries(ec_app
    PUBLIC ec_core ec_services ec_platform
           Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickTemplates2 Qt6::Widgets
    PRIVATE ec_options)

qt_add_resources(ec_app ec_assets
    PREFIX "/"
    BASE ${PROJECT_SOURCE_DIR}/resources
    FILES
        ${PROJECT_SOURCE_DIR}/resources/fonts/InterVariable.ttf
        ${PROJECT_SOURCE_DIR}/resources/icons/exile-companion.svg
)

qt_add_executable(exile-companion WIN32 main.cpp)
target_compile_definitions(exile-companion PRIVATE EC_VERSION="${PROJECT_VERSION}")
target_link_libraries(exile-companion PRIVATE ec_app ec_appplugin ec_options)
set_target_properties(exile-companion PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

qt_add_translations(ec_app
    TS_FILE_BASE exile-companion
    TS_FILE_DIR ${PROJECT_SOURCE_DIR}/i18n
    SOURCE_TARGETS ec_app
    RESOURCE_PREFIX /i18n
    LUPDATE_OPTIONS -no-obsolete -locations none
)
