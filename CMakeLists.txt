cmake_minimum_required(VERSION 3.16)
project(genesis_plus_gx_host_tests C)

option(GX_BUILD_HOST_TESTS "Build portable host-side unit tests (not an Xbox 360 XEX)" ON)
set(GX_GENESIS_SOURCE_DIR "" CACHE PATH
    "Path to pinned Genesis Plus GX source tree (needed to compile the real libretro options adapter)")

if(GX_BUILD_HOST_TESTS)
    enable_testing()

    add_library(gx_quick_menu_hotkey STATIC src/input/quick_menu_hotkey.c)
    target_include_directories(gx_quick_menu_hotkey PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/input")
    set_target_properties(gx_quick_menu_hotkey PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)

    add_library(gx_launcher_logic STATIC
        src/launcher/rom_extension_filter.c
        src/launcher/rom_catalog.c
        src/launcher/launcher_model.c
        src/launcher/launcher_state_store.c)
    target_include_directories(gx_launcher_logic PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/launcher")
    set_target_properties(gx_launcher_logic PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)

    add_library(gx_input_mapping STATIC src/input/controller_mapping.c)
    target_include_directories(gx_input_mapping PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/input")
    set_target_properties(gx_input_mapping PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)

    add_library(gx_shader_quality_policy STATIC
        src/graphics/shader_quality_policy.c)
    target_include_directories(gx_shader_quality_policy PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/graphics")
    set_target_properties(gx_shader_quality_policy PROPERTIES
        C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)

    add_library(gx_shader_preset_manager STATIC src/graphics/shader_preset_manager.c)
    target_include_directories(gx_shader_preset_manager PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/graphics")
    set_target_properties(gx_shader_preset_manager PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    add_executable(shader_preset_manager_test tests/shader_preset_manager_test.c)
    target_link_libraries(shader_preset_manager_test PRIVATE gx_shader_preset_manager)

    add_library(gx_video_settings STATIC src/graphics/video_settings.c)
    target_include_directories(gx_video_settings PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/graphics")
    set_target_properties(gx_video_settings PROPERTIES
        C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)

    add_library(gx_core_settings STATIC src/settings/core_settings_model.c)
    target_include_directories(gx_core_settings PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/settings")
    set_target_properties(gx_core_settings PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)

    add_library(gx_config_store STATIC src/settings/config_store.c)
    target_include_directories(gx_config_store PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/settings")
    set_target_properties(gx_config_store PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)

    # XSDK POSIX/FATX storage callbacks; host tests exercise the same file-op contract.
    add_library(gx_xsdk_storage STATIC src/platform/xsdk_storage.c)
    target_include_directories(gx_xsdk_storage PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/platform"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/settings")
    set_target_properties(gx_xsdk_storage PROPERTIES
        C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)

    # Host-only shim mirrors the XSDK input ABI. Production builds use real XSDK headers.
    add_library(gx_xsdk_input_adapter STATIC src/platform/xsdk_input.c)
    target_include_directories(gx_xsdk_input_adapter
        PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/platform"
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests/fakes/xsdk")
    target_link_libraries(gx_xsdk_input_adapter PUBLIC
        gx_input_mapping gx_quick_menu_hotkey)
    set_target_properties(gx_xsdk_input_adapter PROPERTIES
        C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)

    add_executable(quick_menu_hotkey_test tests/quick_menu_hotkey_test.c)
    target_link_libraries(quick_menu_hotkey_test PRIVATE gx_quick_menu_hotkey)

    add_executable(rom_extension_filter_test tests/rom_extension_filter_test.c)
    target_link_libraries(rom_extension_filter_test PRIVATE gx_launcher_logic)

    add_executable(rom_catalog_test tests/rom_catalog_test.c)
    target_link_libraries(rom_catalog_test PRIVATE gx_launcher_logic)

    add_executable(launcher_model_test tests/launcher_model_test.c)
    target_link_libraries(launcher_model_test PRIVATE gx_launcher_logic)

    add_executable(launcher_state_store_test tests/launcher_state_store_test.c)
    target_link_libraries(launcher_state_store_test PRIVATE gx_launcher_logic)

    add_executable(controller_mapping_test tests/controller_mapping_test.c)
    target_link_libraries(controller_mapping_test PRIVATE gx_input_mapping)

    add_executable(core_settings_model_test tests/core_settings_model_test.c)
    target_link_libraries(core_settings_model_test PRIVATE gx_core_settings)

    add_executable(shader_quality_policy_test
        tests/shader_quality_policy_test.c)
    target_link_libraries(shader_quality_policy_test PRIVATE gx_shader_quality_policy)

    add_executable(video_settings_test tests/video_settings_test.c)
    target_link_libraries(video_settings_test PRIVATE gx_video_settings)

    add_executable(config_store_test tests/config_store_test.c)
    target_link_libraries(config_store_test PRIVATE gx_config_store)

    add_executable(xsdk_storage_test tests/xsdk_storage_test.c)
    target_link_libraries(xsdk_storage_test PRIVATE
        gx_xsdk_storage gx_config_store)

    add_executable(xsdk_input_adapter_test tests/xsdk_input_adapter_test.c)
    target_include_directories(xsdk_input_adapter_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fakes/xsdk")
    target_link_libraries(xsdk_input_adapter_test PRIVATE gx_xsdk_input_adapter)

    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        foreach(target gx_quick_menu_hotkey gx_launcher_logic gx_input_mapping
                       gx_core_settings gx_config_store gx_xsdk_storage
                       gx_xsdk_input_adapter gx_shader_quality_policy gx_shader_preset_manager gx_video_settings)
            target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
        endforeach()
        foreach(target quick_menu_hotkey_test rom_extension_filter_test rom_catalog_test
                       launcher_model_test launcher_state_store_test controller_mapping_test core_settings_model_test
                       config_store_test xsdk_storage_test xsdk_input_adapter_test
                       shader_quality_policy_test shader_preset_manager_test video_settings_test)
            target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
        endforeach()
    endif()

    add_test(NAME quick_menu_hotkey_state_machine COMMAND quick_menu_hotkey_test)
    add_test(NAME rom_extension_filter COMMAND rom_extension_filter_test)
    add_test(NAME rom_catalog_scan COMMAND rom_catalog_test)
    add_test(NAME launcher_model COMMAND launcher_model_test)
    add_test(NAME launcher_state_store COMMAND launcher_state_store_test)
    add_test(NAME controller_mapping COMMAND controller_mapping_test)
    add_test(NAME core_settings_model COMMAND core_settings_model_test)
    add_test(NAME shader_quality_policy COMMAND shader_quality_policy_test)
    add_test(NAME shader_preset_manager COMMAND shader_preset_manager_test)
    add_test(NAME video_settings COMMAND video_settings_test)
    add_test(NAME config_store COMMAND config_store_test)
    add_test(NAME xsdk_storage COMMAND xsdk_storage_test)
    add_test(NAME xsdk_dual_controller_input_adapter COMMAND xsdk_input_adapter_test)

    if(GX_GENESIS_SOURCE_DIR)
        set(GX_LIBRETRO_INCLUDE_DIR
            "${GX_GENESIS_SOURCE_DIR}/libretro/libretro-common/include")
        if(NOT EXISTS "${GX_LIBRETRO_INCLUDE_DIR}/libretro.h")
            message(FATAL_ERROR
                "GX_GENESIS_SOURCE_DIR does not contain libretro/libretro-common/include/libretro.h")
        endif()

        add_library(gx_libretro_core_options_adapter STATIC
            src/platform/libretro_core_options_adapter.c)
        target_include_directories(gx_libretro_core_options_adapter PUBLIC
            "${GX_LIBRETRO_INCLUDE_DIR}"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/platform"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/settings")
        target_link_libraries(gx_libretro_core_options_adapter PUBLIC gx_core_settings)
        set_target_properties(gx_libretro_core_options_adapter PROPERTIES
            C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)

        add_executable(libretro_core_options_adapter_test
            tests/libretro_core_options_adapter_test.c)
        target_link_libraries(libretro_core_options_adapter_test
            PRIVATE gx_libretro_core_options_adapter)

        if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(gx_libretro_core_options_adapter PRIVATE
                -Wall -Wextra -Wpedantic -Werror)
            target_compile_options(libretro_core_options_adapter_test PRIVATE
                -Wall -Wextra -Wpedantic -Werror)
        endif()

        add_test(NAME libretro_core_options_adapter
                 COMMAND libretro_core_options_adapter_test)

        # Unified Libretro host bridge; XAM is mocked only in this host-test target.
        add_library(gx_libretro_host STATIC src/platform/libretro_host.c)
        target_include_directories(gx_libretro_host PUBLIC
            "${GX_LIBRETRO_INCLUDE_DIR}"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/platform"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/input"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/launcher"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/settings"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/graphics"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fakes/xsdk")
        target_link_libraries(gx_libretro_host PUBLIC
            gx_libretro_core_options_adapter gx_xsdk_input_adapter
            gx_video_settings gx_launcher_logic)
        set_target_properties(gx_libretro_host PROPERTIES
            C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)

        add_executable(libretro_host_test tests/libretro_host_test.c)
        target_include_directories(libretro_host_test PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fakes/xsdk")
        target_link_libraries(libretro_host_test PRIVATE gx_libretro_host)

        if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(gx_libretro_host PRIVATE
                -Wall -Wextra -Wpedantic -Werror)
            target_compile_options(libretro_host_test PRIVATE
                -Wall -Wextra -Wpedantic -Werror)
        endif()

        add_test(NAME libretro_host_bridge COMMAND libretro_host_test)

        # Hierarchical Settings UI model inspired by the SMAS menu system.
        add_library(gx_settings_menu STATIC src/menu/settings_menu.c)
        target_include_directories(gx_settings_menu PUBLIC
            "${CMAKE_CURRENT_SOURCE_DIR}/src/menu")
        target_link_libraries(gx_settings_menu PUBLIC gx_libretro_host)
        set_target_properties(gx_settings_menu PROPERTIES
            C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)

        add_executable(settings_menu_test tests/settings_menu_test.c)
        target_link_libraries(settings_menu_test PRIVATE gx_settings_menu)

        if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(gx_settings_menu PRIVATE
                -Wall -Wextra -Wpedantic -Werror)
            target_compile_options(settings_menu_test PRIVATE
                -Wall -Wextra -Wpedantic -Werror)
        endif()

        add_test(NAME settings_menu_model COMMAND settings_menu_test)

        # Stable bridge between live host settings and the CRC/backup config codec.
        add_library(gx_frontend_settings_codec STATIC
            src/settings/frontend_settings_codec.c)
        target_include_directories(gx_frontend_settings_codec PUBLIC
            "${CMAKE_CURRENT_SOURCE_DIR}/src/settings")
        target_link_libraries(gx_frontend_settings_codec PUBLIC
            gx_libretro_host gx_config_store)
        set_target_properties(gx_frontend_settings_codec PROPERTIES
            C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)

        add_executable(frontend_settings_codec_test
            tests/frontend_settings_codec_test.c)
        target_link_libraries(frontend_settings_codec_test
            PRIVATE gx_frontend_settings_codec)

        if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(gx_frontend_settings_codec PRIVATE
                -Wall -Wextra -Wpedantic -Werror)
            target_compile_options(frontend_settings_codec_test PRIVATE
                -Wall -Wextra -Wpedantic -Werror)
        endif()

        add_test(NAME frontend_settings_codec
                 COMMAND frontend_settings_codec_test)

        # Deferred settings persistence: dirty marks do no I/O; save/load are explicit.
        add_library(gx_xsdk_persistence STATIC
            src/platform/xsdk_persistence.c)
        target_include_directories(gx_xsdk_persistence PUBLIC
            "${CMAKE_CURRENT_SOURCE_DIR}/src/platform"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/settings")
        target_link_libraries(gx_xsdk_persistence PUBLIC
            gx_libretro_host gx_frontend_settings_codec gx_xsdk_storage)
        set_target_properties(gx_xsdk_persistence PROPERTIES
            C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)

        add_executable(xsdk_persistence_test
            tests/xsdk_persistence_test.c)
        target_link_libraries(xsdk_persistence_test PRIVATE
            gx_xsdk_persistence)

        if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(gx_xsdk_persistence PRIVATE
                -Wall -Wextra -Wpedantic -Werror)
            target_compile_options(xsdk_persistence_test PRIVATE
                -Wall -Wextra -Wpedantic -Werror)
        endif()

        add_test(NAME xsdk_settings_persistence
                 COMMAND xsdk_persistence_test)

        # Bind the statically linked Genesis Plus GX libretro entry points into
        # the host API table; this is the production bridge used by the XEX.
        add_library(gx_libretro_static_core_bindings STATIC
            src/platform/libretro_static_core_bindings.c)
        target_include_directories(gx_libretro_static_core_bindings PUBLIC
            "${GX_LIBRETRO_INCLUDE_DIR}"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/platform"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/input"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/settings"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/graphics"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fakes/xsdk")
        set_target_properties(gx_libretro_static_core_bindings PROPERTIES
            C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)

        add_executable(libretro_static_core_bindings_test
            tests/libretro_static_core_bindings_test.c)
        target_include_directories(libretro_static_core_bindings_test PRIVATE
            "${GX_LIBRETRO_INCLUDE_DIR}"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/platform"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/input"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/settings"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fakes/xsdk")
        target_link_libraries(libretro_static_core_bindings_test
            PRIVATE gx_libretro_static_core_bindings)

        if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(gx_libretro_static_core_bindings PRIVATE
                -Wall -Wextra -Wpedantic -Werror)
            target_compile_options(libretro_static_core_bindings_test PRIVATE
                -Wall -Wextra -Wpedantic -Werror)
        endif()

        add_test(NAME libretro_static_core_bindings
                 COMMAND libretro_static_core_bindings_test)
    else()
        message(STATUS
            "GX_GENESIS_SOURCE_DIR not set: skipping adapter compilation against libretro.h")
    endif()
endif()
