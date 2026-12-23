add_library(ec_core STATIC
    common/result.h
    common/keycombo.h common/keycombo.cpp
    data/gamedata.h data/gamedata.cpp
    data/livetradedata.h data/livetradedata.cpp
    item/category.h item/category.cpp
    item/item.h item/item.cpp
    item/itemparser.h item/itemparser.cpp
    item/itemtext.h item/itemtext.cpp
    item/statmatcher.h item/statmatcher.cpp
    pricing/comparison.h pricing/comparison.cpp
    pricing/filters.h
    pricing/itemfilters.h pricing/itemfilters.cpp
    pricing/modifiersearch.h pricing/modifiersearch.cpp
    pricing/presets.h pricing/presets.cpp
    pricing/properties.h pricing/properties.cpp
    pricing/pseudostats.h pricing/pseudostats.cpp
    pricing/statfilters.h pricing/statfilters.cpp
    pricing/tradequery.h pricing/tradequery.cpp
)
target_include_directories(ec_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(ec_core PUBLIC Qt6::Core PRIVATE ec_options)
