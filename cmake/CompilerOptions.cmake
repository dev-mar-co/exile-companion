# Options shared by every target of the project. Link `ec_options` privately.
add_library(ec_options INTERFACE)

if(MSVC)
    target_compile_options(ec_options INTERFACE /W4 /permissive- /utf-8)
    if(EC_WARNINGS_AS_ERRORS)
        target_compile_options(ec_options INTERFACE /WX)
    endif()
else()
    target_compile_options(ec_options INTERFACE
        -Wall -Wextra -Wpedantic -Wshadow -Wnon-virtual-dtor -Woverloaded-virtual)
    if(EC_WARNINGS_AS_ERRORS)
        target_compile_options(ec_options INTERFACE -Werror)
    endif()
    if(EC_SANITIZE)
        add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
    endif()
endif()

target_compile_definitions(ec_options INTERFACE
    QT_NO_CAST_FROM_ASCII
    QT_NO_CAST_TO_ASCII
    QT_NO_KEYWORDS
    QT_DISABLE_DEPRECATED_UP_TO=0x060800)
