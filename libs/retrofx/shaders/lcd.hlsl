// lcd3x, by Gigaherz, public domain: the stripes of a handheld's colour screen. Ported to HLSL
// from libretro's slang-shaders. p0: line brightness, stripe brightness (higher is fainter).
#include "common.hlsli"

float4 main(PSInput input) : SV_Target {
    const float pi = 3.14159265;
    float2 angle = input.v_uv * 2.0 * pi * native_size;
    float3 offsets = pi * float3(1.0 / 2, 1.0 / 2 - 2.0 / 3, 1.0 / 2 - 4.0 / 3);
    float lines = (p0.x + sin(angle.y)) / (p0.x + 1);
    float3 stripes = (p0.y + sin(angle.x + offsets)) / (p0.y + 1);
    return float4(lines * stripes * sample_at(input.v_uv), 1);
}
