#include "shader_preset_manager.h"
#include <string.h>
static bool nonempty(const char *s) { return s != NULL && s[0] != '\0'; }
static bool safe_path(const char *p) {
 const char *q;
 size_t n;
 if (!nonempty(p) || strncmp(p,"src/graphics/shaders/",21U)!=0) return false;
 for(q=p; *q!='\0'; ++q) if(q[0]=='.' && q[1]=='.') return false;
 n=strlen(p); return n>5U && strcmp(p+n-5U,".frag")==0;
}
void gx_shader_catalogue_init(gx_shader_catalogue *c,gx_shader_descriptor *s,size_t cap) {
 if(c==NULL) return; c->items=s; c->count=0U; c->capacity=s!=NULL?cap:0U;
}
gx_shader_pipeline_result gx_shader_catalogue_register(gx_shader_catalogue *c,const gx_shader_descriptor *d) {
 size_t i;
 if(c==NULL||d==NULL||c->items==NULL||!nonempty(d->id)||!nonempty(d->label)||!safe_path(d->xenos_shader_path)) return GX_SHADER_PIPELINE_INVALID_ARGUMENT;
 for(i=0U;i<c->count;++i) {
  if(strcmp(c->items[i].id,d->id)==0) return GX_SHADER_PIPELINE_DUPLICATE_ID;
  if(strcmp(c->items[i].xenos_shader_path,d->xenos_shader_path)==0) return GX_SHADER_PIPELINE_DUPLICATE_PATH;
 }
 if(c->count>=c->capacity) return GX_SHADER_PIPELINE_CAPACITY_EXCEEDED;
 c->items[c->count++]=*d; return GX_SHADER_PIPELINE_OK;
}
const gx_shader_descriptor *gx_shader_catalogue_find(const gx_shader_catalogue *c,const char *id) {
 size_t i; if(c==NULL||c->items==NULL||!nonempty(id)) return NULL;
 for(i=0U;i<c->count;++i) if(strcmp(c->items[i].id,id)==0) return &c->items[i];
 return NULL;
}
gx_shader_pipeline_result gx_shader_preset_validate(const gx_shader_catalogue *c,const gx_shader_preset *p,const gx_shader_pipeline_limits *l) {
 size_t i; unsigned luts=0U; bool needs_target=false;
 if(c==NULL||p==NULL||l==NULL||c->items==NULL||!nonempty(p->id)||p->passes==NULL||p->pass_count==0U) return GX_SHADER_PIPELINE_INVALID_ARGUMENT;
 if(p->pass_count>l->max_passes) return GX_SHADER_PIPELINE_TOO_MANY_PASSES;
 for(i=0U;i<p->pass_count;++i) {
  const gx_shader_descriptor *d=gx_shader_catalogue_find(c,p->passes[i].shader_id);
  if(d==NULL) return GX_SHADER_PIPELINE_UNKNOWN_SHADER;
  if(p->passes[i].intensity<0.0f||p->passes[i].intensity>1.0f) return GX_SHADER_PIPELINE_INVALID_INTENSITY;
  if(l->require_hardware_validated&&!d->hardware_validated) return GX_SHADER_PIPELINE_NOT_HARDWARE_VALIDATED;
  luts+=d->lut_count; needs_target=needs_target||d->requires_intermediate_target;
 }
 if(luts>l->max_luts) return GX_SHADER_PIPELINE_LUT_BUDGET_EXCEEDED;
 if(needs_target&&!l->allow_intermediate_targets) return GX_SHADER_PIPELINE_INTERMEDIATE_TARGET_REQUIRED;
 return GX_SHADER_PIPELINE_OK;
}
