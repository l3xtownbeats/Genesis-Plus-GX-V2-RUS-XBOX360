#version 450
// Low-tap CRT reconstruction tuned for the Xbox 360 Xenos pixel-shader budget.
// Inputs: source_size.xy, scanline_strength, curvature_strength.
layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;
layout(set = 0, binding = 0) uniform sampler2D u_source;
layout(push_constant) uniform VideoParams {
    vec2 source_size;
    float scanline_strength;
    float curvature_strength;
} params;

float beam(float x, float center)
{
    float d = (x - center) * 2.0;
    return exp(-d * d * 2.25);
}

void main()
{
    vec2 p = v_uv * 2.0 - 1.0;
    float r2 = dot(p, p);
    float warp = clamp(params.curvature_strength, 0.0, 0.12);
    vec2 uv = (p * (1.0 + warp * r2)) * 0.5 + 0.5;
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) {
        o_color = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    vec2 texel = 1.0 / max(params.source_size, vec2(1.0));
    vec2 scan_pos = uv * params.source_size;
    float row = floor(scan_pos.y);
    float f = fract(scan_pos.y);
    vec3 c0 = texture(u_source, uv - vec2(0.0, f * texel.y)).rgb;
    vec3 c1 = texture(u_source, uv + vec2(0.0, (1.0 - f) * texel.y)).rgb;
    float w0 = beam(f, 0.0);
    float w1 = beam(f, 1.0);
    vec3 color = (c0 * w0 + c1 * w1) / max(w0 + w1, 0.0001);

    float scan = 0.5 + 0.5 * cos((row + f) * 3.14159265);
    color *= 1.0 - clamp(params.scanline_strength, 0.0, 1.0) * scan * 0.42;

    // Three-column aperture grille with restrained luminance loss.
    float triad = mod(floor(gl_FragCoord.x), 3.0);
    vec3 mask = triad < 1.0 ? vec3(1.0, 0.72, 0.72) :
                (triad < 2.0 ? vec3(0.72, 1.0, 0.72) : vec3(0.72, 0.72, 1.0));
    color *= mix(vec3(1.0), mask, 0.22);

    float vignette = clamp(1.0 - 0.12 * r2 * r2, 0.0, 1.0);
    color = pow(max(color * vignette, vec3(0.0)), vec3(0.92));
    o_color = vec4(color, 1.0);
}
