cmake_minimum_required(VERSION 3.25)
project(genesis_plus_gx_xbox360 LANGUAGES C CXX)

set(GENESIS_CORE_ARCHIVE "" CACHE FILEPATH
    "Static Genesis Plus GX archive built with the pinned xSDK toolchain")
set(GENESIS_SOURCE_DIR "" CACHE PATH
    "Matching Genesis Plus GX source tree for libretro.h")
set(IMGUI_DIR "" CACHE PATH
    "Pinned imgui-xenon source tree")

foreach(required_path IN ITEMS GENESIS_CORE_ARCHIVE GENESIS_SOURCE_DIR IMGUI_DIR)
    if(NOT ${required_path})
        message(FATAL_ERROR "${required_path} is required")
    endif()
endforeach()

if(NOT EXISTS "${GENESIS_CORE_ARCHIVE}")
    message(FATAL_ERROR "Genesis Plus GX archive not found: ${GENESIS_CORE_ARCHIVE}")
endif()
if(NOT EXISTS "${GENESIS_SOURCE_DIR}/libretro/libretro-common/include/libretro.h")
    message(FATAL_ERROR "Matching libretro.h not found")
endif()
if(NOT EXISTS "${IMGUI_DIR}/backends/imgui_impl_xsdk.cpp")
    message(FATAL_ERROR "imgui-xenon xSDK backend not found")
endif()

add_library(genesis_plus_gx_core STATIC IMPORTED GLOBAL)
set_target_properties(genesis_plus_gx_core PROPERTIES
    IMPORTED_LOCATION "${GENESIS_CORE_ARCHIVE}")

add_library(genesis_imgui STATIC
    "${IMGUI_DIR}/imgui.cpp"
    "${IMGUI_DIR}/imgui_draw.cpp"
    "${IMGUI_DIR}/imgui_tables.cpp"
    "${IMGUI_DIR}/imgui_widgets.cpp")
target_include_directories(genesis_imgui PUBLIC "${IMGUI_DIR}")
target_compile_definitions(genesis_imgui PUBLIC IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS)
set_target_properties(genesis_imgui PROPERTIES
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS YES)

add_executable(genesis_plus_gx_xbox360
    main.cpp
    video_output.cpp
    audio_output.cpp

    ../input/quick_menu_hotkey.c
    ../input/controller_mapping.c

    ../launcher/rom_extension_filter.c
    ../launcher/rom_catalog.c
    ../launcher/launcher_model.c

    ../settings/core_settings_model.c

    ../platform/libretro_core_options_adapter.c
    ../platform/libretro_static_core_bindings.c
    ../platform/xsdk_input.c
    ../platform/libretro_host.c

    ../graphics/video_settings.c
    ../graphics/shader_quality_policy.c)

target_include_directories(genesis_plus_gx_xbox360 PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../input"
    "${CMAKE_CURRENT_SOURCE_DIR}/../launcher"
    "${CMAKE_CURRENT_SOURCE_DIR}/../settings"
    "${CMAKE_CURRENT_SOURCE_DIR}/../platform"
    "${CMAKE_CURRENT_SOURCE_DIR}/../graphics"
    "${GENESIS_SOURCE_DIR}/libretro/libretro-common/include"
    "${IMGUI_DIR}"
    "${IMGUI_DIR}/backends")

target_compile_definitions(genesis_plus_gx_xbox360 PRIVATE
    IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS)

set_target_properties(genesis_plus_gx_xbox360 PROPERTIES
    C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS YES
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS YES)

target_compile_options(genesis_plus_gx_xbox360 PRIVATE
    $<$<COMPILE_LANGUAGE:C>:-Wall;-Wextra;-Werror>
    $<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Werror;-fno-exceptions;-fno-rtti>)

target_link_libraries(genesis_plus_gx_xbox360 PRIVATE
    genesis_imgui
    genesis_plus_gx_core)

xsdk_add_xex(genesis_plus_gx_xbox360
    TITLE_ID 0x47504758
    NAME "Genesis Plus GX"
    VERSION 2.0.0.0)
