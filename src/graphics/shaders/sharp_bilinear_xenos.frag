#version 450
// Sharp-bilinear scaler: preserves pixel boundaries while avoiding nearest-neighbour shimmer.
layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;
layout(set = 0, binding = 0) uniform sampler2D u_source;
layout(push_constant) uniform VideoParams {
    vec2 source_size;
    float sharpness;
    float unused_value;
} params;

float cubic_weight(float x)
{
    x = abs(x);
    if (x < 1.0) return 1.0 - 2.0 * x * x + x * x * x;
    if (x < 2.0) return 4.0 - 8.0 * x + 5.0 * x * x - x * x * x;
    return 0.0;
}

void main()
{
    vec2 size = max(params.source_size, vec2(1.0));
    vec2 pos = v_uv * size - 0.5;
    vec2 base = floor(pos);
    vec2 f = fract(pos);
    vec2 sharpened = mix(f, smoothstep(vec2(0.0), vec2(1.0), f),
                         clamp(params.sharpness, 0.0, 1.0));
    vec2 uv = (base + sharpened + 0.5) / size;
    vec3 center = texture(u_source, uv).rgb;
    vec2 texel = 1.0 / size;
    vec3 north = texture(u_source, uv - vec2(0.0, texel.y)).rgb;
    vec3 south = texture(u_source, uv + vec2(0.0, texel.y)).rgb;
    vec3 west = texture(u_source, uv - vec2(texel.x, 0.0)).rgb;
    vec3 east = texture(u_source, uv + vec2(texel.x, 0.0)).rgb;
    vec3 soft = (center * 4.0 + north + south + west + east) * (1.0 / 8.0);
    o_color = vec4(mix(soft, center, 0.35), 1.0);
}
