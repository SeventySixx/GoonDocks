// Sharp bilinear, by Themaister, public domain: whole-number enlargement by nearest pixel, with
// only the rest left to bilinear filtering. Ported to HLSL from libretro's slang-shaders.
#include "common.hlsli"

float4 main(PSInput input) : SV_Target {
    float2 texel = input.v_uv * source_size;
    float scale = max(floor(output_size.y / source_size.y + 0.01), 1.0);
    float region = 0.5 - 0.5 / scale;
    float2 from_centre = frac(texel) - 0.5;
    float2 f = (from_centre - clamp(from_centre, -region, region)) * scale + 0.5;
    return float4(sample_at((floor(texel) + f) / source_size), 1);
}
