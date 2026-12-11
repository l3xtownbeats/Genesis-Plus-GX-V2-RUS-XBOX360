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

    add_library(gx_launcher_logic STATIC
        src/launcher/rom_extension_filter.c
        src/launcher/rom_catalog.c
        src/launcher/launcher_model.c
    )
    target_include_directories(gx_launcher_logic PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/launcher"
    )
    set_target_properties(gx_launcher_logic PROPERTIES
        C_STANDARD 99
        C_STANDARD_REQUIRED YES
        C_EXTENSIONS NO
    )

    add_library(gx_input_mapping STATIC
        src/input/controller_mapping.c
    )
    target_include_directories(gx_input_mapping PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/input"
    )
    set_target_properties(gx_input_mapping PROPERTIES
        C_STANDARD 99
        C_STANDARD_REQUIRED YES
        C_EXTENSIONS NO
    )

    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(gx_quick_menu_hotkey PRIVATE -Wall -Wextra -Wpedantic -Werror)
        target_compile_options(gx_launcher_logic PRIVATE -Wall -Wextra -Wpedantic -Werror)
        target_compile_options(gx_input_mapping PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()

    add_executable(quick_menu_hotkey_test tests/quick_menu_hotkey_test.c)
    target_link_libraries(quick_menu_hotkey_test PRIVATE gx_quick_menu_hotkey)

    add_executable(rom_extension_filter_test tests/rom_extension_filter_test.c)
    target_link_libraries(rom_extension_filter_test PRIVATE gx_launcher_logic)

    add_executable(rom_catalog_test tests/rom_catalog_test.c)
    target_link_libraries(rom_catalog_test PRIVATE gx_launcher_logic)

    add_executable(launcher_model_test tests/launcher_model_test.c)
    target_link_libraries(launcher_model_test PRIVATE gx_launcher_logic)

    add_executable(controller_mapping_test tests/controller_mapping_test.c)
    target_link_libraries(controller_mapping_test PRIVATE gx_input_mapping)

    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(quick_menu_hotkey_test PRIVATE -Wall -Wextra -Wpedantic -Werror)
        target_compile_options(rom_extension_filter_test PRIVATE -Wall -Wextra -Wpedantic -Werror)
        target_compile_options(rom_catalog_test PRIVATE -Wall -Wextra -Wpedantic -Werror)
        target_compile_options(launcher_model_test PRIVATE -Wall -Wextra -Wpedantic -Werror)
        target_compile_options(controller_mapping_test PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()

    add_test(NAME quick_menu_hotkey_state_machine COMMAND quick_menu_hotkey_test)
    add_test(NAME rom_extension_filter COMMAND rom_extension_filter_test)
    add_test(NAME rom_catalog_scan COMMAND rom_catalog_test)
    add_test(NAME launcher_model COMMAND launcher_model_test)
    add_test(NAME controller_mapping COMMAND controller_mapping_test)
endif()
