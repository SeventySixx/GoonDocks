// The masks of colour tubes, laid over the picture at the size shown: aperture grille, slot mask
// and shadow mask. An impression, not a simulation. MIT, written for retrofx.
// p0: kind (0 grille, 1 slots, 2 dots), strength, size of a stripe in screen pixels, brightness.
#include "common.hlsli"

float4 main(PSInput input) : SV_Target {
    float2 place = floor(input.v_uv * output_size / max(p0.z, 1.0));
    float column = place.x;
    float light = 1.0;
    if (p0.x > 1.5) {
        column += 1.5 * fmod(place.y, 2.0); // Dots: each line set over by half a triad.
        column = floor(column);
    } else if (p0.x > 0.5) {
        // Slots: a gap across every fourth line, at another height in the next triad.
        float height = place.y + 2.0 * fmod(floor(place.x / 3.0), 2.0);
        light = fmod(height, 4.0) < 1.0 ? 1.0 - p0.y : 1.0;
    }
    float channel = fmod(column, 3.0);
    float3 tint = float3(1.0 - p0.y, 1.0 - p0.y, 1.0 - p0.y);
    if (channel < 0.5) {
        tint.r = 1.0;
    } else if (channel < 1.5) {
        tint.g = 1.0;
    } else {
        tint.b = 1.0;
    }
    return float4(saturate(sample_at(input.v_uv) * tint * light * p0.w), 1);
}
