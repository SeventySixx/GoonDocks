// The look of a composite cable: colour spread sideways, brightness a little softened, and
// false colour along sharp edges. An impression, not a simulation. MIT, written for retrofx.
// p0: colour bleed (in game pixels), softness, fringes.
#include "common.hlsli"

float3 to_yiq(float3 c) {
    return float3(dot(c, float3(0.299, 0.587, 0.114)), dot(c, float3(0.596, -0.274, -0.322)),
                  dot(c, float3(0.211, -0.523, 0.312)));
}

float3 to_rgb(float3 c) {
    return float3(c.x + 0.956 * c.y + 0.621 * c.z, c.x - 0.272 * c.y - 0.647 * c.z,
                  c.x - 1.106 * c.y + 1.703 * c.z);
}

float4 main(PSInput input) : SV_Target {
    float2 uv = input.v_uv;
    float pixel = 1.0 / native_size.x;
    float left = to_yiq(sample_at(uv - float2(0.5 * pixel, 0))).x;
    float right = to_yiq(sample_at(uv + float2(0.5 * pixel, 0))).x;
    float3 here = to_yiq(sample_at(uv));
    float luma = lerp(here.x, (left + right + 2.0 * here.x) * 0.25, p0.y);

    float2 chroma = 0;
    float total = 0;
    for (int i = -4; i <= 4; ++i) {
        float weight = exp(-0.18 * i * i);
        chroma += weight * to_yiq(sample_at(uv + float2(i * 0.25 * p0.x * pixel, 0))).yz;
        total += weight;
    }
    chroma /= total;

    float phase = 2.0944 * (uv.x * native_size.x * 2.0 + floor(uv.y * native_size.y));
    chroma += p0.z * 0.35 * (right - left) * float2(cos(phase), sin(phase));
    return float4(saturate(to_rgb(float3(luma, chroma))), 1);
}
