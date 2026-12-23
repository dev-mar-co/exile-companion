add_library(ec_services STATIC
    config/settings.h config/settings.cpp
    data/datalocation.h data/datalocation.cpp
    history/historystore.h history/historystore.cpp
    logging/logger.h logging/logger.cpp
    net/httpclient.h net/httpclient.cpp
    net/imageaccess.h net/imageaccess.cpp
    net/ratelimiter.h net/ratelimiter.cpp
    net/timedcache.h
    rates/exchangerates.h rates/exchangerates.cpp
    rates/ratesprovider.h rates/ratesprovider.cpp
    trade/bulksearch.h trade/bulksearch.cpp
    trade/itemsearchprovider.h
    trade/leaguelist.h trade/leaguelist.cpp
    trade/listing.h
    trade/listeditem.h trade/listeditem.cpp
    trade/listinggroups.h trade/listinggroups.cpp
    trade/listingsearch.h trade/listingsearch.cpp
    trade/livedatastore.h trade/livedatastore.cpp
    trade/tradeanswers.h trade/tradeanswers.cpp
    trade/tradesite.h trade/tradesite.cpp
)
target_link_libraries(ec_services PUBLIC ec_core Qt6::Core Qt6::Gui Qt6::Network PRIVATE ec_options)
# Lets the QML tooling see the types that the application exposes.
qt_extract_metatypes(ec_services)
