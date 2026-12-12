#version 450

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
    vec2 centered = v_uv * 2.0 - 1.0;
    float radius2 = dot(centered, centered);
    vec2 warped = centered * (1.0 + 0.035 * radius2);
    vec2 uv = warped * 0.5 + 0.5;

    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) {
        o_color = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    float chroma = 0.35 / max(params.source_size.x, 1.0);
    float red = texture(u_source, uv + vec2(chroma, 0.0)).r;
    float green = texture(u_source, uv).g;
    float blue = texture(u_source, uv - vec2(chroma, 0.0)).b;
    vec3 color = vec3(red, green, blue);

    float scan = 0.5 + 0.5 * cos(uv.y * params.source_size.y * 3.14159265);
    color *= 1.0 - clamp(params.scanline_strength, 0.0, 1.0) * scan;

    float grille = mod(floor(gl_FragCoord.x), 3.0);
    vec3 mask = grille < 1.0 ? vec3(1.0, 0.82, 0.82) :
                (grille < 2.0 ? vec3(0.82, 1.0, 0.82) :
                                vec3(0.82, 0.82, 1.0));
    color *= mix(vec3(1.0), mask, clamp(params.mask_strength, 0.0, 1.0));

    float vignette = clamp(1.0 - 0.18 * radius2, 0.0, 1.0);
    o_color = vec4(color * vignette, 1.0);
}
