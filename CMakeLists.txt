cmake_minimum_required(VERSION 3.16)
project(genesis_plus_gx_host_tests C)

option(GX_BUILD_HOST_TESTS "Build portable host-side unit tests (not an Xbox 360 XEX)" ON)

if(GX_BUILD_HOST_TESTS)
    enable_testing()

    add_library(gx_quick_menu_hotkey STATIC
        src/input/quick_menu_hotkey.c
    )
    target_include_directories(gx_quick_menu_hotkey PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/input"
    )
    set_target_properties(gx_quick_menu_hotkey PROPERTIES
        C_STANDARD 99
        C_STANDARD_REQUIRED YES
        C_EXTENSIONS NO
    )

    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(gx_quick_menu_hotkey PRIVATE
            -Wall -Wextra -Wpedantic -Werror
        )
    endif()

    add_executable(quick_menu_hotkey_test
        tests/quick_menu_hotkey_test.c
    )
    target_link_libraries(quick_menu_hotkey_test PRIVATE gx_quick_menu_hotkey)

    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(quick_menu_hotkey_test PRIVATE
            -Wall -Wextra -Wpedantic -Werror
        )
    endif()

    add_test(NAME quick_menu_hotkey_state_machine
             COMMAND quick_menu_hotkey_test)
endif()
