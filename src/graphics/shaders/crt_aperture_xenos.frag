#version 450
// Aperture-grille CRT: single source lookup + subpixel mask; inexpensive profile.
layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;
layout(set = 0, binding = 0) uniform sampler2D u_source;
layout(push_constant) uniform VideoParams {
    vec2 source_size;
    float scanline_strength;
    float mask_strength;
} params;

void main()
{
    vec3 color = texture(u_source, v_uv).rgb;
    float y = v_uv.y * max(params.source_size.y, 1.0);
    float scan = 0.5 + 0.5 * cos(y * 3.14159265);
    color *= 1.0 - clamp(params.scanline_strength, 0.0, 1.0) * scan * 0.45;

    float triad = mod(floor(gl_FragCoord.x), 3.0);
    vec3 aperture = triad < 1.0 ? vec3(1.0, 0.78, 0.78) :
                    (triad < 2.0 ? vec3(0.78, 1.0, 0.78) : vec3(0.78, 0.78, 1.0));
    color *= mix(vec3(1.0), aperture, clamp(params.mask_strength, 0.0, 0.35));
    o_color = vec4(color, 1.0);
}
