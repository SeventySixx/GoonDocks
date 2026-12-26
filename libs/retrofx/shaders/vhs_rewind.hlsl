// A video tape wound back: torn lines, bands of static running up the picture, colours that part,
// noise at the foot where the heads switch, and the two arrows of the deck. MIT, written for
// retrofx. p0: seconds since the winding began, strength (0 to 1), lines of the game's screen.
#include "common.hlsli"

float hash(float2 p) {
    return frac(sin(dot(p, float2(12.9898, 78.233))) * 43758.5453);
}

// Inside a triangle pointing left, its tip at the origin, one unit wide and two high.
float arrow(float2 p) {
    return step(0.0, p.x) * step(p.x, 1.0) * step(abs(p.y), p.x);
}

float4 main(PSInput input) : SV_Target {
    float time = p0.x;
    float strength = p0.y;
    float lines = max(p0.z, 1.0);
    float2 uv = input.v_uv;
    float line_number = floor(uv.y * lines);
    float tick = floor(time * 30.0);

    // Two bands of bad tracking, running up at different speeds.
    float band = 0.0;
    band += smoothstep(0.09, 0.0, abs(frac(uv.y + time * 0.9) - 0.5));
    band += 0.6 * smoothstep(0.05, 0.0, abs(frac(uv.y + time * 1.7 + 0.37) - 0.5));
    float foot = smoothstep(0.955, 0.975, uv.y);

    float jitter = (hash(float2(line_number, tick)) - 0.5) * 0.004;
    float tear = (hash(float2(line_number * 0.37, tick + 7.0)) - 0.5) * 0.07 * band;
    float skew = foot * (0.04 + 0.03 * hash(float2(line_number, tick + 3.0)));
    float2 at = float2(uv.x + (jitter + tear + skew) * strength, uv.y);

    float apart = (0.004 + 0.006 * band) * strength;
    float3 color = float3(sample_at(at + float2(apart, 0)).r, sample_at(at).g,
                          sample_at(at - float2(apart, 0)).b);
    float gray = dot(color, float3(0.299, 0.587, 0.114));
    color = lerp(color, float3(gray, gray, gray), 0.35 * strength);

    // Static: short white dashes in the bands and at the foot, a fine grain everywhere.
    float dash = hash(float2(floor(uv.x * 90.0 + hash(float2(line_number, tick)) * 30.0),
                             line_number + tick * 13.0));
    float snow = step(0.78, dash) * saturate(band + foot);
    color = lerp(color, float3(0.92, 0.92, 0.92), snow * 0.8 * strength);
    color += (hash(uv * output_size + tick) - 0.5) * 0.12 * strength;
    color *= 1.0 - 0.1 * strength * (fmod(line_number, 2.0));

    // The arrows, low on the left, blinking.
    float unit = output_size.y * 0.028;
    float2 place = (uv * output_size - float2(output_size.x * 0.06, output_size.y * 0.88)) / unit;
    float2 shadow = place - float2(0.2, 0.2);
    float shown = step(frac(time * 2.0), 0.7);
    color *= 1.0 - 0.7 * shown * saturate(arrow(shadow) + arrow(shadow - float2(1.1, 0)));
    color = lerp(color, float3(1, 1, 1),
                 shown * saturate(arrow(place) + arrow(place - float2(1.1, 0))));
    return float4(saturate(color), 1);
}
