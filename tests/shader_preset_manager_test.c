#include <assert.h>
#include <stdio.h>
#include "shader_preset_manager.h"
static void test_more_than_five(void) {
 gx_shader_descriptor storage[12]; gx_shader_catalogue c; char ids[12][16],paths[12][80]; unsigned i;
 gx_shader_catalogue_init(&c,storage,12U);
 for(i=0U;i<12U;++i) {
  gx_shader_descriptor d;
  (void)snprintf(ids[i],sizeof(ids[i]),"filter_%u",i);
  (void)snprintf(paths[i],sizeof(paths[i]),"src/graphics/shaders/filter_%u.frag",i);
  d.id=ids[i]; d.label=ids[i]; d.xenos_shader_path=paths[i]; d.lut_count=0U; d.requires_intermediate_target=false; d.hardware_validated=true;
  assert(gx_shader_catalogue_register(&c,&d)==GX_SHADER_PIPELINE_OK);
 }
 assert(c.count==12U); assert(gx_shader_catalogue_find(&c,"filter_11")!=NULL);
 assert(gx_shader_catalogue_register(&c,&storage[0])==GX_SHADER_PIPELINE_DUPLICATE_ID);
}
static void test_pipeline_gates(void) {
 gx_shader_descriptor items[3]={{"sharp","Sharp","src/graphics/shaders/sharp.frag",0U,false,true},{"crt","CRT","src/graphics/shaders/crt.frag",1U,true,false},{"mask","Mask","src/graphics/shaders/mask.frag",2U,true,true}};
 gx_shader_catalogue c; gx_shader_pipeline_limits l={3U,2U,true,false};
 gx_shader_pass_selection passes[2]={{"sharp",1.0f},{"crt",0.75f}}; gx_shader_preset p={"crt_chain",passes,2U};
 gx_shader_catalogue_init(&c,items,3U); c.count=3U;
 assert(gx_shader_preset_validate(&c,&p,&l)==GX_SHADER_PIPELINE_OK);
 l.max_passes=1U; assert(gx_shader_preset_validate(&c,&p,&l)==GX_SHADER_PIPELINE_TOO_MANY_PASSES);
 l.max_passes=3U; l.allow_intermediate_targets=false; assert(gx_shader_preset_validate(&c,&p,&l)==GX_SHADER_PIPELINE_INTERMEDIATE_TARGET_REQUIRED);
 l.allow_intermediate_targets=true; l.require_hardware_validated=true; assert(gx_shader_preset_validate(&c,&p,&l)==GX_SHADER_PIPELINE_NOT_HARDWARE_VALIDATED);
 l.require_hardware_validated=false; l.max_luts=0U; assert(gx_shader_preset_validate(&c,&p,&l)==GX_SHADER_PIPELINE_LUT_BUDGET_EXCEEDED);
 passes[1].intensity=1.5f; l.max_luts=2U; assert(gx_shader_preset_validate(&c,&p,&l)==GX_SHADER_PIPELINE_INVALID_INTENSITY);
}
static void test_reject_unsafe_and_missing(void) {
 gx_shader_descriptor storage[1]; gx_shader_catalogue c; gx_shader_descriptor d={"bad","Bad","src/graphics/shaders/../../escape.frag",0U,false,false};
 gx_shader_pass_selection pass={"missing",1.0f}; gx_shader_preset p={"bad",&pass,1U}; gx_shader_pipeline_limits l={2U,2U,true,false};
 gx_shader_catalogue_init(&c,storage,1U); assert(gx_shader_catalogue_register(&c,&d)==GX_SHADER_PIPELINE_INVALID_ARGUMENT);
 assert(gx_shader_preset_validate(&c,&p,&l)==GX_SHADER_PIPELINE_UNKNOWN_SHADER);
}
int main(void) { test_more_than_five(); test_pipeline_gates(); test_reject_unsafe_and_missing(); puts("PASS: expandable Xenos shader catalogue"); return 0; }
