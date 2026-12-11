#!/usr/bin/env bash
set -Eeuo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
XSDK_SOURCE_DIR="${XSDK_SOURCE_DIR:-$ROOT_DIR/build/deps/xsdk}"
GENESIS_SOURCE_DIR="${GENESIS_SOURCE_DIR:-$ROOT_DIR/build/deps/Genesis-Plus-GX}"
XSDK_PREFIX="${XSDK_PREFIX:-$HOME/xsdk-gcc}"
XSDK_WORK="${XSDK_WORK:-$HOME/xsdk-gcc-work}"
OUT_DIR="${OUT_DIR:-$ROOT_DIR/out/xsdk-genesis-core}"
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN)}"

EXPECTED_XSDK_COMMIT="9e6de98f6b5d737bce0fecd2864edae94bdd2637"
EXPECTED_GENESIS_COMMIT="2499cd3e3d1d8b7d0130d8b2825adb4cc608b2c0"
TARGET_PREFIX="$XSDK_PREFIX/bin/powerpc-xsdk-elf-"
CORE_ARCHIVE="$OUT_DIR/genesis_plus_gx_xsdk.a"

die() {
    printf 'ERROR: %s\n' "$*" >&2
    exit 1
}

require_dir() {
    [[ -d "$1" ]] || die "Required source directory is missing: $1"
}

require_dir "$XSDK_SOURCE_DIR"
require_dir "$GENESIS_SOURCE_DIR"
mkdir -p "$OUT_DIR"

actual_xsdk="$(git -C "$XSDK_SOURCE_DIR" rev-parse HEAD)"
actual_genesis="$(git -C "$GENESIS_SOURCE_DIR" rev-parse HEAD)"
[[ "$actual_xsdk" == "$EXPECTED_XSDK_COMMIT" ]] ||
    die "Unexpected xSDK revision: $actual_xsdk (expected $EXPECTED_XSDK_COMMIT)"
[[ "$actual_genesis" == "$EXPECTED_GENESIS_COMMIT" ]] ||
    die "Unexpected Genesis Plus GX revision: $actual_genesis (expected $EXPECTED_GENESIS_COMMIT)"

export PATH="$XSDK_PREFIX/bin:$PATH"

# GCC 15.3 diagnoses two constant-folding temporaries in the pinned xSDK
# host-side shader compiler as maybe-uninitialized under -Werror. Both values
# are read only after find_float() succeeds; zero initialization is therefore
# a semantics-preserving compiler-compatibility patch. Keep the patch exact,
# idempotent, and auditable rather than disabling -Werror.
XSC_UNROLL="$XSDK_SOURCE_DIR/src/xsc_unroll.c"
[[ -f "$XSC_UNROLL" ]] || die "Pinned xSDK source is missing src/xsc_unroll.c"
python3 - "$XSC_UNROLL" <<'PY'
from pathlib import Path
import sys

path = Path(sys.argv[1])
text = path.read_text()
old = "\tdouble va, vb;\n\tconst bool a_const = find_float(u, a, &va);"
new = "\tdouble va = 0.0, vb = 0.0;\n\tconst bool a_const = find_float(u, a, &va);"
if text.count(new) == 1:
    print("== xSDK host compiler compatibility patch already applied")
elif text.count(old) == 1:
    path.write_text(text.replace(old, new, 1))
    print("== Applied exact xSDK xsc_unroll.c -Werror compatibility patch")
else:
    raise SystemExit(
        "ERROR: pinned xsc_unroll.c did not match the reviewed patch context; "
        "refusing to alter an unexpected source revision"
    )
PY

if [[ ! -x "${TARGET_PREFIX}gcc" || ! -x "${TARGET_PREFIX}ar" || ! -x "${TARGET_PREFIX}nm" ]]; then
    printf '== Build the pinned xSDK cross toolchain\n'
    PREFIX="$XSDK_PREFIX" WORK="$XSDK_WORK" JOBS="$JOBS" \
        bash "$XSDK_SOURCE_DIR/tools/toolchain/build.sh"
else
    printf '== Reuse the cached xSDK cross toolchain at %s\n' "$XSDK_PREFIX"
fi
TARGET_CC="${TARGET_PREFIX}gcc"
TARGET_AR="${TARGET_PREFIX}ar"
TARGET_NM="${TARGET_PREFIX}nm"
TARGET_SIZE="${TARGET_PREFIX}size"

for tool in "$TARGET_CC" "$TARGET_AR" "$TARGET_NM"; do
    [[ -x "$tool" ]] || die "xSDK toolchain executable is missing: $tool"
done

printf '== Build the pinned xSDK runtime and SDK libraries\n'
make -C "$XSDK_SOURCE_DIR" -j"$JOBS"
[[ -s "$XSDK_SOURCE_DIR/build/libxsdk.a" ]] ||
    die "xSDK build did not produce build/libxsdk.a"

printf '== Compile Genesis Plus GX sources using the same xSDK compiler/ABI\n'
rm -f "$CORE_ARCHIVE"
make -C "$GENESIS_SOURCE_DIR" -f Makefile.libretro -j"$JOBS" \
    platform=xenon \
    CC="$TARGET_CC -mcpu=cell -fno-pic" \
    AR="$TARGET_AR" \
    TARGET="$CORE_ARCHIVE" \
    PLATFORM_DEFINES="-DALT_RENDERER -DALIGN_LONG" \
    ENDIANNESS_DEFINES="-DBYTE_ORDER=BIG_ENDIAN -DBIG_ENDIAN=4321 -DLITTLE_ENDIAN=1234 -DCPU_IS_BIG_ENDIAN=1 -DWORDS_BIGENDIAN=1" \
    HAVE_CHD=0 \
    HAVE_SYS_PARAM=0 \
    FRONTEND_SUPPORTS_RGB565=1

[[ -s "$CORE_ARCHIVE" ]] || die "Genesis Plus GX core archive was not produced"

printf '== Compile every portable frontend module with the same real xSDK compiler\n'
FRONTEND_OBJECT_DIR="$OUT_DIR/frontend-compile-smoke"
mkdir -p "$FRONTEND_OBJECT_DIR"
FRONTEND_SOURCES=(
    src/input/quick_menu_hotkey.c
    src/input/controller_mapping.c
    src/graphics/shader_quality_policy.c
    src/graphics/video_settings.c
    src/launcher/rom_extension_filter.c
    src/launcher/rom_catalog.c
    src/launcher/launcher_model.c
    src/settings/core_settings_model.c
    src/settings/config_store.c
    src/settings/frontend_settings_codec.c
    src/platform/xsdk_input.c
    src/platform/xsdk_storage.c
    src/platform/xsdk_persistence.c
    src/platform/libretro_core_options_adapter.c
    src/platform/libretro_host.c
    src/platform/libretro_static_core_bindings.c
    src/menu/settings_menu.c
)
FRONTEND_OBJECTS=()
: > "$OUT_DIR/frontend_compile_objects.txt"
for source in "${FRONTEND_SOURCES[@]}"; do
    object_name="${source//\//_}"
    object_path="$FRONTEND_OBJECT_DIR/${object_name%.c}.o"
    printf '   CC %s\n' "$source"
    "$TARGET_CC" -std=c99 -Wall -Wextra -Wpedantic -Werror \
        -mcpu=cell -fno-pic \
        -I"$XSDK_SOURCE_DIR/include" \
        -I"$GENESIS_SOURCE_DIR/libretro/libretro-common/include" \
        -I"$ROOT_DIR/src/input" \
        -I"$ROOT_DIR/src/launcher" \
        -I"$ROOT_DIR/src/graphics" \
        -I"$ROOT_DIR/src/settings" \
        -I"$ROOT_DIR/src/platform" \
        -I"$ROOT_DIR/src/menu" \
        -c "$ROOT_DIR/$source" -o "$object_path"
    FRONTEND_OBJECTS+=("$object_path")
    printf '%s\n' "${object_name%.c}.o" >> "$OUT_DIR/frontend_compile_objects.txt"
done
FRONTEND_SMOKE_ARCHIVE="$OUT_DIR/frontend_compile_smoke.a"
rm -f "$FRONTEND_SMOKE_ARCHIVE"
"$TARGET_AR" rcs "$FRONTEND_SMOKE_ARCHIVE" "${FRONTEND_OBJECTS[@]}"
"$TARGET_NM" -g --defined-only "$FRONTEND_SMOKE_ARCHIVE" \
    > "$OUT_DIR/frontend_compile_symbols.txt"

printf '== Audit the resulting static core archive\n'
"$TARGET_AR" t "$CORE_ARCHIVE" > "$OUT_DIR/archive_members.txt"
"$TARGET_NM" -g --defined-only "$CORE_ARCHIVE" > "$OUT_DIR/defined_symbols.txt"
if [[ -x "$TARGET_SIZE" ]]; then
    "$TARGET_SIZE" "$CORE_ARCHIVE" > "$OUT_DIR/archive_size.txt"
fi

{
    printf 'artifact=genesis_plus_gx_xsdk.a\n'
    printf 'artifact_bytes=%s\n' "$(wc -c < "$CORE_ARCHIVE" | tr -d ' ')"
    printf 'genesis_repository=https://github.com/ekeeke/Genesis-Plus-GX\n'
    printf 'genesis_commit=%s\n' "$actual_genesis"
    printf 'xsdk_repository=https://github.com/xenosworks/xsdk\n'
    printf 'xsdk_commit=%s\n' "$actual_xsdk"
    printf 'xsdk_build_compat_patch=xsc_unroll_float_temporaries_zero_initialized\n'
    printf 'xsdk_build_compat_patch_sha256=%s\n' "$(sha256sum "$XSC_UNROLL" | cut -d ' ' -f 1)"
    printf 'compiler=%s\n' "$("$TARGET_CC" --version | head -n 1)"
    printf 'archive_members=%s\n' "$(wc -l < "$OUT_DIR/archive_members.txt" | tr -d ' ')"
    printf 'frontend_compile_units=%s\n' "${#FRONTEND_SOURCES[@]}"
    printf 'frontend_compile_smoke=all_portable_frontend_C_modules_compiled_only_not_linked\n'
    printf 'frontend_compile_smoke_archive_bytes=%s\n' "$(wc -c < "$FRONTEND_SMOKE_ARCHIVE" | tr -d ' ')"
    printf 'build_mode=static_core_only_not_xex\n'
    printf 'platform_selector=xenon (used for upstream source list/static archive rule only)\n'
    printf 'compiler_override=%s\n' "$TARGET_CC"
    printf 'defines=ALT_RENDERER;ALIGN_LONG;big-endian;RGB565;CHD-disabled;SYS_PARAM-fallback\n'
    printf 'abi=powerpc-xsdk-elf / xSDK calling convention\n'
} > "$OUT_DIR/build_manifest.txt"

(
    cd "$OUT_DIR"
    sha256sum genesis_plus_gx_xsdk.a archive_members.txt \
        defined_symbols.txt build_manifest.txt \
        frontend_compile_objects.txt frontend_compile_symbols.txt \
        frontend_compile_smoke.a > SHA256SUMS
    sha256sum --check SHA256SUMS
)

printf '\nPASS: Genesis Plus GX static core compiled with the pinned xSDK toolchain.\n'
printf 'NOTE: This is a static core archive, not a linked Xbox 360 XEX.\n'
printf 'Artifact: %s\n' "$CORE_ARCHIVE"
printf 'Manifest: %s\n' "$OUT_DIR/build_manifest.txt"
