#ifndef GX_SHADER_PRESET_MANAGER_H
#define GX_SHADER_PRESET_MANAGER_H
#include <stdbool.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Caller-owned catalogue: capacity is selected by the frontend, not fixed at five. */
typedef struct gx_shader_descriptor {
 const char *id; const char *label; const char *xenos_shader_path;
 unsigned lut_count; bool requires_intermediate_target; bool hardware_validated;
} gx_shader_descriptor;
typedef struct gx_shader_catalogue {
 gx_shader_descriptor *items; size_t count; size_t capacity;
} gx_shader_catalogue;
typedef struct gx_shader_pass_selection { const char *shader_id; float intensity; } gx_shader_pass_selection;
typedef struct gx_shader_preset { const char *id; const gx_shader_pass_selection *passes; size_t pass_count; } gx_shader_preset;
typedef struct gx_shader_pipeline_limits {
 size_t max_passes; unsigned max_luts; bool allow_intermediate_targets; bool require_hardware_validated;
} gx_shader_pipeline_limits;
typedef enum gx_shader_pipeline_result {
 GX_SHADER_PIPELINE_OK=0, GX_SHADER_PIPELINE_INVALID_ARGUMENT, GX_SHADER_PIPELINE_DUPLICATE_ID,
 GX_SHADER_PIPELINE_DUPLICATE_PATH, GX_SHADER_PIPELINE_CAPACITY_EXCEEDED, GX_SHADER_PIPELINE_UNKNOWN_SHADER,
 GX_SHADER_PIPELINE_TOO_MANY_PASSES, GX_SHADER_PIPELINE_LUT_BUDGET_EXCEEDED,
 GX_SHADER_PIPELINE_INTERMEDIATE_TARGET_REQUIRED, GX_SHADER_PIPELINE_NOT_HARDWARE_VALIDATED,
 GX_SHADER_PIPELINE_INVALID_INTENSITY
} gx_shader_pipeline_result;
void gx_shader_catalogue_init(gx_shader_catalogue *, gx_shader_descriptor *, size_t);
gx_shader_pipeline_result gx_shader_catalogue_register(gx_shader_catalogue *, const gx_shader_descriptor *);
const gx_shader_descriptor *gx_shader_catalogue_find(const gx_shader_catalogue *, const char *);
gx_shader_pipeline_result gx_shader_preset_validate(const gx_shader_catalogue *, const gx_shader_preset *, const gx_shader_pipeline_limits *);
#ifdef __cplusplus
}
#endif
#endif
