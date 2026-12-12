#include "frontend_settings_codec.h"

#include <stdio.h>
#include <string.h>

static bool gx_parse_deadzone(const char *text, unsigned *value)
{
    unsigned parsed = 0U;
    const unsigned char *cursor = (const unsigned char *)text;

    if (text == NULL || value == NULL || *cursor == 0U)
        return false;

    while (*cursor != 0U) {
        unsigned digit;
        if (*cursor < '0' || *cursor > '9')
            return false;
        digit = (unsigned)(*cursor - '0');
        if (parsed > 50U || parsed * 10U + digit > 50U)
            return false;
        parsed = parsed * 10U + digit;
        ++cursor;
    }

    *value = parsed;
    return true;
}

static void gx_report_init(gx_frontend_settings_codec_report *report)
{
    if (report != NULL)
        memset(report, 0, sizeof(*report));
}

gx_config_status gx_frontend_settings_codec_collect(
    const gx_libretro_host *host,
    gx_config_pair *pairs,
    size_t pair_capacity,
    gx_core_setting_override *core_workspace,
    size_t core_workspace_capacity,
    char (*core_key_storage)[GX_CONFIG_KEY_MAX],
    size_t core_key_capacity,
    char base_values[GX_FRONTEND_SETTINGS_BASE_PAIR_COUNT][GX_CONFIG_VALUE_MAX],
    size_t *pair_count,
    gx_frontend_settings_codec_report *report)
{
    static const char *const base_keys[GX_FRONTEND_SETTINGS_BASE_PAIR_COUNT] = {
        "video.aspect",
        "video.smoothing",
        "video.shader",
        "input.deadzone",
        "ui.theme",
        "ui.scale"
    };
    const gx_video_settings *video;
    size_t override_count = 0U;
    size_t export_capacity;
    size_t i;
    bool truncated = false;

    if (pair_count != NULL)
        *pair_count = 0U;
    gx_report_init(report);

    if (host == NULL || !host->initialized || pairs == NULL ||
        pair_count == NULL || base_values == NULL ||
        (core_workspace_capacity > 0U && core_workspace == NULL) ||
        (core_key_capacity > 0U && core_key_storage == NULL))
        return GX_CONFIG_INVALID_ARGUMENT;
    if (pair_capacity < GX_FRONTEND_SETTINGS_BASE_PAIR_COUNT) {
        if (report != NULL)
            report->truncated = true;
        return GX_CONFIG_BUFFER_TOO_SMALL;
    }

    video = gx_libretro_host_get_video_settings(host);
    if (video == NULL)
        return GX_CONFIG_INVALID_ARGUMENT;

    if ((video->aspect != GX_VIDEO_ASPECT_4_3 &&
         video->aspect != GX_VIDEO_ASPECT_16_9) ||
        video->shader_profile < GX_VIDEO_SHADER_PIXEL_PERFECT ||
        video->shader_profile >= GX_VIDEO_SHADER_PROFILE_COUNT)
        return GX_CONFIG_INVALID_FORMAT;

    {
        const unsigned deadzone =
            gx_libretro_host_get_stick_deadzone(host);
        if (deadzone > 50U || host->ui_theme > 2U || host->ui_scale > 2U)
            return GX_CONFIG_INVALID_FORMAT;

        if (snprintf(base_values[0], GX_CONFIG_VALUE_MAX, "%s",
                     video->aspect == GX_VIDEO_ASPECT_4_3 ? "4:3" : "16:9") < 0 ||
            snprintf(base_values[1], GX_CONFIG_VALUE_MAX, "%u",
                     video->smoothing_enabled ? 1U : 0U) < 0 ||
            snprintf(base_values[2], GX_CONFIG_VALUE_MAX, "%u",
                     (unsigned)video->shader_profile) < 0 ||
            snprintf(base_values[3], GX_CONFIG_VALUE_MAX, "%u", deadzone) < 0 ||
            snprintf(base_values[4], GX_CONFIG_VALUE_MAX, "%u", host->ui_theme) < 0 ||
            snprintf(base_values[5], GX_CONFIG_VALUE_MAX, "%u", host->ui_scale) < 0)
            return GX_CONFIG_INVALID_FORMAT;
    }

    for (i = 0U; i < GX_FRONTEND_SETTINGS_BASE_PAIR_COUNT; ++i) {
        pairs[i].key = base_keys[i];
        pairs[i].value = base_values[i];
    }

    if (gx_libretro_host_get_options(host) != NULL) {
        export_capacity = core_workspace_capacity;
        if (export_capacity > core_key_capacity)
            export_capacity = core_key_capacity;
        if (export_capacity > pair_capacity -
                                  GX_FRONTEND_SETTINGS_BASE_PAIR_COUNT)
            export_capacity = pair_capacity -
                              GX_FRONTEND_SETTINGS_BASE_PAIR_COUNT;
        if (export_capacity >
            GX_CONFIG_MAX_PAIRS - GX_FRONTEND_SETTINGS_BASE_PAIR_COUNT)
            export_capacity =
                GX_CONFIG_MAX_PAIRS - GX_FRONTEND_SETTINGS_BASE_PAIR_COUNT;

        override_count = gx_libretro_host_export_option_overrides(
            host, core_workspace, export_capacity, &truncated);
        if (truncated || override_count > core_key_capacity ||
            override_count + GX_FRONTEND_SETTINGS_BASE_PAIR_COUNT >
                pair_capacity) {
            if (report != NULL)
                report->truncated = true;
            return GX_CONFIG_BUFFER_TOO_SMALL;
        }

        for (i = 0U; i < override_count; ++i) {
            int written;
            if (core_workspace[i].key == NULL ||
                core_workspace[i].value == NULL)
                return GX_CONFIG_INVALID_FORMAT;
            written = snprintf(core_key_storage[i], GX_CONFIG_KEY_MAX,
                               "core.%s", core_workspace[i].key);
            if (written <= 0 || written >= GX_CONFIG_KEY_MAX)
                return GX_CONFIG_INVALID_FORMAT;

            pairs[GX_FRONTEND_SETTINGS_BASE_PAIR_COUNT + i].key =
                core_key_storage[i];
            pairs[GX_FRONTEND_SETTINGS_BASE_PAIR_COUNT + i].value =
                core_workspace[i].value;
        }
    }

    *pair_count = GX_FRONTEND_SETTINGS_BASE_PAIR_COUNT + override_count;
    if (report != NULL)
        report->core_overrides = override_count;

    return GX_CONFIG_OK;
}

gx_config_status gx_frontend_settings_codec_apply(
    gx_libretro_host *host,
    const gx_config_value *values,
    size_t value_count,
    gx_core_setting_override *core_workspace,
    size_t core_workspace_capacity,
    gx_frontend_settings_codec_report *report)
{
    static const char core_prefix[] = "core.";
    size_t core_count = 0U;
    size_t i;
    gx_core_settings_import_report core_report;

    gx_report_init(report);
    memset(&core_report, 0, sizeof(core_report));

    if (host == NULL || !host->initialized ||
        (value_count > 0U && values == NULL) ||
        (core_workspace_capacity > 0U && core_workspace == NULL))
        return GX_CONFIG_INVALID_ARGUMENT;

    for (i = 0U; i < value_count; ++i) {
        const char *key = values[i].key;
        const char *value = values[i].value;

        if (strncmp(key, core_prefix, sizeof(core_prefix) - 1U) == 0) {
            if (key[sizeof(core_prefix) - 1U] == '\0' ||
                core_count >= core_workspace_capacity) {
                if (report != NULL)
                    report->truncated = true;
                continue;
            }

            core_workspace[core_count].key =
                key + sizeof(core_prefix) - 1U;
            core_workspace[core_count].value = value;
            ++core_count;
            continue;
        }

        if (strcmp(key, "video.aspect") == 0) {
            gx_video_aspect_mode aspect;
            if (strcmp(value, "4:3") == 0)
                aspect = GX_VIDEO_ASPECT_4_3;
            else if (strcmp(value, "16:9") == 0)
                aspect = GX_VIDEO_ASPECT_16_9;
            else {
                if (report != NULL)
                    ++report->invalid_values;
                continue;
            }

            if (!gx_libretro_host_set_video_aspect(host, aspect) &&
                report != NULL)
                ++report->invalid_values;
        } else if (strcmp(key, "video.smoothing") == 0) {
            if (strcmp(value, "0") == 0) {
                if (!gx_libretro_host_set_video_smoothing(host, false) &&
                    report != NULL)
                    ++report->invalid_values;
            } else if (strcmp(value, "1") == 0) {
                if (!gx_libretro_host_set_video_smoothing(host, true) &&
                    report != NULL)
                    ++report->invalid_values;
            } else if (report != NULL) {
                ++report->invalid_values;
            }
        } else if (strcmp(key, "video.shader") == 0) {
            unsigned parsed = 0U;
            const unsigned char *cursor = (const unsigned char *)value;
            bool valid = cursor != NULL && *cursor != 0U;
            while (valid && *cursor != 0U) {
                if (*cursor < '0' || *cursor > '9') {
                    valid = false;
                    break;
                }
                parsed = parsed * 10U + (unsigned)(*cursor - '0');
                if (parsed >= GX_VIDEO_SHADER_PROFILE_COUNT) {
                    valid = false;
                    break;
                }
                ++cursor;
            }
            if (!valid ||
                !gx_libretro_host_set_video_shader_profile(
                    host, (gx_video_shader_profile)parsed)) {
                if (report != NULL)
                    ++report->invalid_values;
            }
        } else if (strcmp(key, "input.deadzone") == 0) {
            unsigned deadzone;
            if (!gx_parse_deadzone(value, &deadzone) ||
                !gx_libretro_host_set_stick_deadzone(host, deadzone)) {
                if (report != NULL)
                    ++report->invalid_values;
            }
        } else if (strcmp(key, "ui.theme") == 0 ||
                   strcmp(key, "ui.scale") == 0) {
            unsigned parsed = 0U;
            const unsigned limit = 2U;
            const unsigned char *cursor = (const unsigned char *)value;
            bool valid = cursor != NULL && *cursor != 0U;
            while (valid && *cursor != 0U) {
                if (*cursor < '0' || *cursor > '9') {
                    valid = false;
                    break;
                }
                parsed = parsed * 10U + (unsigned)(*cursor - '0');
                if (parsed > limit) {
                    valid = false;
                    break;
                }
                ++cursor;
            }
            if (!valid) {
                if (report != NULL)
                    ++report->invalid_values;
            } else if (strcmp(key, "ui.theme") == 0) {
                host->ui_theme = parsed;
            } else {
                host->ui_scale = parsed;
            }
        } else if (report != NULL) {
            ++report->unknown_keys;
        }
    }

    if (core_count > 0U) {
        if (gx_libretro_host_get_options(host) == NULL) {
            if (report != NULL)
                report->unknown_keys += core_count;
        } else {
            if (gx_libretro_host_import_option_overrides(
                    host, core_workspace, core_count, &core_report) !=
                GX_CORE_SETTINGS_OK)
                return GX_CONFIG_INVALID_FORMAT;

            if (report != NULL) {
                report->core_overrides += core_report.applied;
                report->unknown_keys += core_report.unknown_keys;
                report->invalid_values += core_report.invalid_values;
            }
        }
    }

    if (report != NULL && report->truncated)
        return GX_CONFIG_BUFFER_TOO_SMALL;

    return GX_CONFIG_OK;
}
