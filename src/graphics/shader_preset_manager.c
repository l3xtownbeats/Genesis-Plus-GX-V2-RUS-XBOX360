#include "shader_preset_manager.h"

#include <string.h>

static bool nonempty(const char *value)
{
    return value != NULL && value[0] != '\0';
}

static bool safe_path(const char *path)
{
    const char *cursor;
    size_t length;

    if (!nonempty(path) ||
        strncmp(path, "src/graphics/shaders/", 21U) != 0)
        return false;

    for (cursor = path; *cursor != '\0'; ++cursor) {
        if (cursor[0] == '.' && cursor[1] == '.')
            return false;
    }

    length = strlen(path);
    return length > 5U &&
           strcmp(path + length - 5U, ".frag") == 0;
}

void gx_shader_catalogue_init(gx_shader_catalogue *catalogue,
                              gx_shader_descriptor *storage,
                              size_t capacity)
{
    if (catalogue == NULL)
        return;

    catalogue->items = storage;
    catalogue->count = 0U;
    catalogue->capacity = storage != NULL ? capacity : 0U;
}

gx_shader_pipeline_result gx_shader_catalogue_register(
    gx_shader_catalogue *catalogue,
    const gx_shader_descriptor *descriptor)
{
    size_t i;

    if (catalogue == NULL || descriptor == NULL ||
        catalogue->items == NULL || !nonempty(descriptor->id) ||
        !nonempty(descriptor->label) ||
        !safe_path(descriptor->xenos_shader_path))
        return GX_SHADER_PIPELINE_INVALID_ARGUMENT;

    for (i = 0U; i < catalogue->count; ++i) {
        if (strcmp(catalogue->items[i].id, descriptor->id) == 0)
            return GX_SHADER_PIPELINE_DUPLICATE_ID;
        if (strcmp(catalogue->items[i].xenos_shader_path,
                   descriptor->xenos_shader_path) == 0)
            return GX_SHADER_PIPELINE_DUPLICATE_PATH;
    }

    if (catalogue->count >= catalogue->capacity)
        return GX_SHADER_PIPELINE_CAPACITY_EXCEEDED;

    catalogue->items[catalogue->count++] = *descriptor;
    return GX_SHADER_PIPELINE_OK;
}

const gx_shader_descriptor *gx_shader_catalogue_find(
    const gx_shader_catalogue *catalogue,
    const char *shader_id)
{
    size_t i;

    if (catalogue == NULL || catalogue->items == NULL ||
        !nonempty(shader_id))
        return NULL;

    for (i = 0U; i < catalogue->count; ++i) {
        if (strcmp(catalogue->items[i].id, shader_id) == 0)
            return &catalogue->items[i];
    }

    return NULL;
}

gx_shader_pipeline_result gx_shader_preset_validate(
    const gx_shader_catalogue *catalogue,
    const gx_shader_preset *preset,
    const gx_shader_pipeline_limits *limits)
{
    size_t i;
    unsigned total_luts = 0U;
    bool needs_intermediate_target = false;

    if (catalogue == NULL || preset == NULL || limits == NULL ||
        catalogue->items == NULL || !nonempty(preset->id) ||
        preset->passes == NULL || preset->pass_count == 0U)
        return GX_SHADER_PIPELINE_INVALID_ARGUMENT;

    if (preset->pass_count > limits->max_passes)
        return GX_SHADER_PIPELINE_TOO_MANY_PASSES;

    for (i = 0U; i < preset->pass_count; ++i) {
        const gx_shader_descriptor *shader =
            gx_shader_catalogue_find(catalogue,
                                     preset->passes[i].shader_id);

        if (shader == NULL)
            return GX_SHADER_PIPELINE_UNKNOWN_SHADER;
        if (preset->passes[i].intensity < 0.0f ||
            preset->passes[i].intensity > 1.0f)
            return GX_SHADER_PIPELINE_INVALID_INTENSITY;
        if (limits->require_hardware_validated &&
            !shader->hardware_validated)
            return GX_SHADER_PIPELINE_NOT_HARDWARE_VALIDATED;

        if (shader->lut_count > limits->max_luts - total_luts)
            return GX_SHADER_PIPELINE_LUT_BUDGET_EXCEEDED;
        total_luts += shader->lut_count;
        needs_intermediate_target = needs_intermediate_target ||
                                    shader->requires_intermediate_target;
    }

    if (total_luts > limits->max_luts)
        return GX_SHADER_PIPELINE_LUT_BUDGET_EXCEEDED;
    if (needs_intermediate_target &&
        !limits->allow_intermediate_targets)
        return GX_SHADER_PIPELINE_INTERMEDIATE_TARGET_REQUIRED;

    return GX_SHADER_PIPELINE_OK;
}
