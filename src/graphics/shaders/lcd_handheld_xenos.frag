#version 450
// Handheld LCD profile: restrained RGB subpixel structure and optional pixel grid.
layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;
layout(set = 0, binding = 0) uniform sampler2D u_source;
layout(push_constant) uniform VideoParams {
    vec2 source_size;
    float grid_strength;
    float unused_value;
} params;

void main()
{
    vec3 color = texture(u_source, v_uv).rgb;
    vec2 pixel = v_uv * max(params.source_size, vec2(1.0));
    vec2 cell = fract(pixel);
    float vertical_gap = smoothstep(0.0, 0.08, min(cell.x, 1.0 - cell.x));
    float horizontal_gap = smoothstep(0.0, 0.07, min(cell.y, 1.0 - cell.y));
    float grid = mix(1.0, vertical_gap * horizontal_gap, clamp(params.grid_strength, 0.0, 0.4));
    float stripe = mod(floor(gl_FragCoord.x), 3.0);
    vec3 subpixel = stripe < 1.0 ? vec3(1.0, 0.94, 0.94) :
                    (stripe < 2.0 ? vec3(0.94, 1.0, 0.94) : vec3(0.94, 0.94, 1.0));
    color *= grid * subpixel;
    o_color = vec4(color, 1.0);
}
