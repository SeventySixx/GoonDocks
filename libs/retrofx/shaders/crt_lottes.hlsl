// CRT, by Timothy Lottes, public domain ("Please take and use, change, or whatever"). Ported to
// HLSL from libretro's slang-shaders.
// p0: curvature, scanline hardness, pixel hardness, shadow mask (0 to 4).
// p1: mask dark, mask light, bloom, brightness.
#include "common.hlsli"

static const float kShape = 2.0;
static const float kBloomPix = -1.5;
static const float kBloomScan = -2.0;

float3 to_linear(float3 c) {
    return lerp(c / 12.92, pow((c + 0.055) / 1.055, 2.4), step(0.04045, c));
}

float3 to_srgb(float3 c) {
    return lerp(c * 12.92, 1.055 * pow(c, 0.41666) - 0.055, step(0.0031308, c));
}

// The lines of the screen are the game's; across a line, the picture's own pixels if an earlier
// filter made it finer than that.
float2 grid() {
    return float2(source_size.x < output_size.x ? source_size.x : native_size.x, native_size.y);
}

float3 fetch(float2 position, float2 offset) {
    float2 uv = (floor(position * grid() + offset) + 0.5) / grid();
    if (any(uv < 0) || any(uv > 1)) {
        return 0;
    }
    return to_linear(p1.w * sample_at(uv));
}

float2 distance_to_texel(float2 position) {
    position *= grid();
    return -(frac(position) - 0.5);
}

float gauss(float position, float scale) {
    return exp2(scale * pow(abs(position), kShape));
}

// A Gaussian across a line, of 3, 5 or 7 texels.
float3 across(float2 position, float line_offset, int reach, float hardness) {
    float distance = distance_to_texel(position).x;
    float3 sum = 0;
    float total = 0;
    for (int i = -reach; i <= reach; ++i) {
        float weight = gauss(distance + i, hardness);
        sum += weight * fetch(position, float2(i, line_offset));
        total += weight;
    }
    return sum / total;
}

float scan(float2 position, float offset, float hardness) {
    return gauss(distance_to_texel(position).y + offset, hardness);
}

float3 beams(float2 position) {
    return across(position, -1, 1, p0.z) * scan(position, -1, p0.y) +
           across(position, 0, 2, p0.z) * scan(position, 0, p0.y) +
           across(position, 1, 1, p0.z) * scan(position, 1, p0.y);
}

float3 bloom(float2 position) {
    return across(position, -2, 2, kBloomPix) * scan(position, -2, kBloomScan) +
           across(position, -1, 3, kBloomPix) * scan(position, -1, kBloomScan) +
           across(position, 0, 3, kBloomPix) * scan(position, 0, kBloomScan) +
           across(position, 1, 3, kBloomPix) * scan(position, 1, kBloomScan) +
           across(position, 2, 2, kBloomPix) * scan(position, 2, kBloomScan);
}

float2 warp(float2 position) {
    position = position * 2.0 - 1.0;
    position *= 1.0 + float2(position.y * position.y * p0.x, position.x * position.x * p0.x * 1.32);
    return position * 0.5 + 0.5;
}

float3 shadow_mask(float2 position) {
    float3 mask = p1.x;
    int kind = int(p0.w + 0.5);
    float along = 0;
    if (kind == 1) { // A very compressed television mask.
        float odd = frac(position.x / 6.0) < 0.5 ? 1.0 : 0.0;
        float line_light = frac((position.y + odd) * 0.5) < 0.5 ? p1.x : p1.y;
        along = frac(position.x / 3.0);
        mask[along < 0.333 ? 0 : along < 0.666 ? 1 : 2] = p1.y;
        return mask * line_light;
    }
    if (kind == 2) { // Aperture grille.
        along = frac(position.x / 3.0);
    } else if (kind == 3) { // Stretched VGA.
        along = frac((position.x + position.y * 3.0) / 6.0);
    } else { // VGA.
        float2 cell = floor(position * float2(1.0, 0.5));
        along = frac((cell.x + cell.y * 3.0) / 6.0);
    }
    mask[along < 0.333 ? 0 : along < 0.666 ? 1 : 2] = p1.y;
    return mask;
}

float4 main(PSInput input) : SV_Target {
    float2 position = warp(input.v_uv);
    float3 color = beams(position) + bloom(position) * p1.z;
    if (p0.w > 0.5) {
        color *= shadow_mask(floor(input.v_uv * output_size) + 0.5);
    }
    if (any(position < 0) || any(position > 1)) {
        color = 0;
    }
    return float4(to_srgb(saturate(color)), 1);
}
