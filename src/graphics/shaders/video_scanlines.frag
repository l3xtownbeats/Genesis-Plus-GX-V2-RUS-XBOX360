#version 450

layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;
layout(set = 0, binding = 0) uniform sampler2D u_source;

layout(push_constant) uniform VideoParams {
    vec2 source_size;
    float scanline_strength;
    float unused_mask_strength;
} params;

void main()
{
    vec4 color = texture(u_source, v_uv);
    float line = 0.5 + 0.5 * cos(v_uv.y * params.source_size.y * 3.14159265);
    float attenuation = 1.0 - clamp(params.scanline_strength, 0.0, 1.0) * line;
    o_color = vec4(color.rgb * attenuation, color.a);
}
