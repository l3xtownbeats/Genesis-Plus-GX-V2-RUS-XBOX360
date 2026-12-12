cmake_minimum_required(VERSION 3.25)
project(genesis_plus_gx_xbox360 LANGUAGES C CXX)

set(GENESIS_CORE_ARCHIVE "" CACHE FILEPATH
    "Static Genesis Plus GX archive built with the pinned xSDK toolchain")
set(GENESIS_SOURCE_DIR "" CACHE PATH
    "Matching Genesis Plus GX source tree for libretro.h")
set(IMGUI_DIR "" CACHE PATH
    "Pinned imgui-xenon source tree")

foreach(required_path IN ITEMS GENESIS_CORE_ARCHIVE GENESIS_SOURCE_DIR IMGUI_DIR)
    if("${${required_path}}" STREQUAL "")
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

set(GX_UI_FONT_FILE "${CMAKE_CURRENT_SOURCE_DIR}/fonts/DejaVuSans.ttf")
if(NOT EXISTS "${GX_UI_FONT_FILE}")
    message(FATAL_ERROR "Russian UI font is missing: ${GX_UI_FONT_FILE}")
endif()

# Static Linking in Genesis Plus GX's upstream Makefile.common excludes these
# libretro-common VFS modules. The core is nevertheless compiled with
# USE_LIBRETRO_VFS, so the native XEX must provide their implementations.
# Keep this list aligned with the upstream non-static source list.
set(GENESIS_LIBRETRO_COMMON_DIR
    "${GENESIS_SOURCE_DIR}/libretro/libretro-common")
set(GENESIS_LIBRETRO_COMMON_SOURCES
    "${GENESIS_LIBRETRO_COMMON_DIR}/streams/file_stream.c"
    "${GENESIS_LIBRETRO_COMMON_DIR}/streams/file_stream_transforms.c"
    "${GENESIS_LIBRETRO_COMMON_DIR}/compat/fopen_utf8.c"
    "${GENESIS_LIBRETRO_COMMON_DIR}/compat/compat_strl.c"
    "${GENESIS_LIBRETRO_COMMON_DIR}/encodings/encoding_utf.c"
    "${GENESIS_LIBRETRO_COMMON_DIR}/vfs/vfs_implementation.c")
foreach(required_source IN LISTS GENESIS_LIBRETRO_COMMON_SOURCES)
    if(NOT EXISTS "${required_source}")
        message(FATAL_ERROR "Required libretro-common source is missing: ${required_source}")
    endif()
endforeach()

add_library(genesis_plus_gx_core STATIC IMPORTED GLOBAL)
set_target_properties(genesis_plus_gx_core PROPERTIES
    IMPORTED_LOCATION "${GENESIS_CORE_ARCHIVE}")

add_library(genesis_imgui STATIC
    "${IMGUI_DIR}/imgui.cpp"
    "${IMGUI_DIR}/imgui_draw.cpp"
    "${IMGUI_DIR}/imgui_tables.cpp"
    "${IMGUI_DIR}/imgui_widgets.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_xsdk.cpp")
target_include_directories(genesis_imgui PUBLIC
    "${IMGUI_DIR}"
    "${IMGUI_DIR}/backends")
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
    ../launcher/launcher_state_store.c

    ../settings/core_settings_model.c
    ../settings/config_store.c
    ../settings/frontend_settings_codec.c
    ../menu/settings_menu.c

    ../platform/libretro_core_options_adapter.c
    ../platform/libretro_static_core_bindings.c
    ../platform/xsdk_input.c
    ../platform/libretro_host.c
    ../platform/xsdk_storage.c
    ../platform/xsdk_persistence.c

    ../graphics/video_settings.c
    ../graphics/shader_quality_policy.c
    ../graphics/shader_preset_manager.c

    ${GENESIS_LIBRETRO_COMMON_SOURCES})

# Match the relevant definitions used by the pinned Genesis Makefile.libretro.
# Keep them scoped to the six common sources, not the whole frontend.
set_source_files_properties(${GENESIS_LIBRETRO_COMMON_SOURCES} PROPERTIES
    COMPILE_DEFINITIONS "USE_LIBRETRO_VFS;__LIBRETRO__;fseeko=fseek;ftello=ftell")

# The pinned libretro-common conversion helper ignores code-page arguments on
# non-Windows targets. Keep -Werror for the project, suppress only this upstream
# source's platform-specific unused-parameter warning.
set_source_files_properties(
    "${GENESIS_LIBRETRO_COMMON_DIR}/encodings/encoding_utf.c"
    PROPERTIES COMPILE_OPTIONS "-Wno-unused-parameter")

target_include_directories(genesis_plus_gx_xbox360 PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../input"
    "${CMAKE_CURRENT_SOURCE_DIR}/../launcher"
    "${CMAKE_CURRENT_SOURCE_DIR}/../settings"
    "${CMAKE_CURRENT_SOURCE_DIR}/../menu"
    "${CMAKE_CURRENT_SOURCE_DIR}/../platform"
    "${CMAKE_CURRENT_SOURCE_DIR}/../graphics"
    "${GENESIS_SOURCE_DIR}/libretro/libretro-common/include"
    "${IMGUI_DIR}"
    "${IMGUI_DIR}/backends")

target_compile_definitions(genesis_plus_gx_xbox360 PRIVATE
    IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS
    "GX_UI_FONT_PATH=\"${GX_UI_FONT_FILE}\"")

set_target_properties(genesis_plus_gx_xbox360 PROPERTIES
    C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS YES
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS YES)

target_compile_options(genesis_plus_gx_xbox360 PRIVATE
    $<$<COMPILE_LANGUAGE:C>:-Wall;-Wextra;-Werror>
    $<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Werror;-fno-exceptions;-fno-rtti>)

target_link_libraries(genesis_plus_gx_xbox360 PRIVATE
    genesis_imgui
    genesis_plus_gx_core)

# Compile the bundled GLSL into native Xenos containers at build time.
# The native Xenos GPU pass loads these containers and draws the selected profile before ImGui.
xsdk_add_shaders(genesis_plus_gx_xbox360
    ../graphics/shaders/video_quad.vert
    ../graphics/shaders/video_passthrough.frag
    ../graphics/shaders/smas_sharp_bilinear_xenos.frag
    ../graphics/shaders/smas_bilinear_xenos.frag
    ../graphics/shaders/smas_crt_xenos.frag
    ../graphics/shaders/smas_crt_aperture_xenos.frag
    ../graphics/shaders/smas_lcd_grid_xenos.frag
    ../graphics/shaders/crt_lottes_xenos.frag
    ../graphics/shaders/crt_aperture_xenos.frag
    ../graphics/shaders/lcd_handheld_xenos.frag
    ../graphics/shaders/sharp_bilinear_xenos.frag)

xsdk_add_xex(genesis_plus_gx_xbox360
    TITLE_ID 0x47504758
    NAME "Genesis Plus GX"
    VERSION 2.0.0.0)
