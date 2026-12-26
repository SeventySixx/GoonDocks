// Red and blue pulled apart, as by a poor lens or a tube out of convergence. MIT, written for
// retrofx. p0: offset (in game pixels), how much it grows towards the edges (0 to 1).
#include "common.hlsli"

float4 main(PSInput input) : SV_Target {
    float2 uv = input.v_uv;
    float2 from_centre = uv * 2.0 - 1.0;
    float2 shift = lerp(float2(1.0, 0.0), from_centre, p0.y) * p0.x / native_size;
    return float4(sample_at(uv + shift).r, sample_at(uv).g, sample_at(uv - shift).b, 1);
}
