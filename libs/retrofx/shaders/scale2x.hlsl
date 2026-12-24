// Smoothing by the Scale2x (AdvMAME2x) rule: a corner of a pixel takes the colour of the two
// neighbours that meet there when they agree. MIT, written for retrofx.
#include "common.hlsli"

bool same(float3 a, float3 b) {
    return all(abs(a - b) < 0.02);
}

float4 main(PSInput input) : SV_Target {
    float2 position = input.v_uv * source_size;
    float2 cell = floor(position);
    float2 quarter = step(0.5, frac(position)) * 2.0 - 1.0; // -1 or 1 on each axis.
    float2 centre = (cell + 0.5) / source_size;
    float2 texel = 1.0 / source_size;

    float3 middle = sample_at(centre);
    float3 side = sample_at(centre + float2(quarter.x * texel.x, 0));
    float3 up_down = sample_at(centre + float2(0, quarter.y * texel.y));
    float3 other_side = sample_at(centre - float2(quarter.x * texel.x, 0));
    float3 other_up_down = sample_at(centre - float2(0, quarter.y * texel.y));

    bool corner = same(side, up_down) && !same(side, other_up_down) && !same(up_down, other_side);
    return float4(corner ? side : middle, 1);
}
