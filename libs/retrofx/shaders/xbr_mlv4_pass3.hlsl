// xBR multilevel 4, pass 3 of 4: for each quarter of a pixel, the line to draw there and the
// neighbour to take the colour from. Reads pass 2 and the game's screen, writes at twice their
// size. Copyright (C) 2011-2015 Hyllian, MIT: the notice is in xbr_mlv4.hlsli.
#include "xbr_mlv4.hlsli"

// Lines as Bx, Ay, C.
static const float3 kLines[13] = {
    float3(4, 4, 4),  float3(4, 4, 3),  float3(4, 4, 2),  float3(8, 4, 2),  float3(4, 8, 2),
    float3(12, 4, 2), float3(4, 12, 2), float3(16, 4, 2), float3(4, 16, 2), float3(12, 4, 6),
    float3(4, 12, 6), float3(16, 4, 6), float3(4, 16, 6)};

float luma(float3 colour) {
    return dot(colour, 48.0 * float3(0.299, 0.587, 0.114));
}

float4 main(PSInput input) : SV_Target {
    float2 size = native_size; // Set to the size of the picture the effect began with.
    float2 along_x = float2(1.0 / size.x, 0);
    float2 along_y = float2(0, 1.0 / size.y);
    float2 uv = input.v_uv;

    float2 position = frac(uv * size) - 0.5;
    float2 dir = sign(position);
    bool inverted = dir.x * dir.y < 0.0;
    float2 g1 = dir * (inverted ? along_y : along_x);
    float2 g2 = dir * (inverted ? along_x : along_y);

    float e = luma(original_at(uv));
    float f = luma(original_at(uv + g1));
    float h = luma(original_at(uv + g2));
    float i = luma(original_at(uv + g1 + g2));
    float f4 = luma(original_at(uv + 2.0 * g1));
    float h5 = luma(original_at(uv + 2.0 * g2));

    // Which of pass 2's four numbers is this quarter's.
    float4 component = round(saturate(dir.x * float4(1, 1, -1, -1) + dir.y * float4(1, -1, -1, 1)));
    float info_e = round(255.0 * dot(u_texture.SampleLevel(u_sampler, uv, 0), component));
    float info_f = round(255.0 * dot(u_texture.SampleLevel(u_sampler, uv + g1, 0), component));
    float info_h = round(255.0 * dot(u_texture.SampleLevel(u_sampler, uv + g2, 0), component));

    float4 line_of;
    float2 address;
    if (info_f == 8.0 || (info_h != 7.0 && info_f == 6.0)) {
        line_of.xyz = kLines[info_f == 8.0 ? 12 : 10];
        float px = float(abs(f - f4) <= abs(f - i));
        address = float2(2.0 * px + saturate(1.0 - px), saturate(1.0 - px));
    } else if (info_h == 7.0 || info_h == 5.0) {
        line_of.xyz = kLines[info_h == 7.0 ? 11 : 9];
        float px = float(abs(h - h5) <= abs(h - i));
        address = float2(saturate(1.0 - px), 2.0 * px + saturate(1.0 - px));
    } else {
        float px = float(abs(e - f) <= abs(e - h));
        address = float2(px, saturate(1.0 - px));
        line_of.xyz = kLines[(int)clamp(info_e, 0.0, 8.0)];
    }

    // From the quarter's own axes to the picture's.
    address *= dir.yx;
    line_of.xy *= dir.yx;
    if (inverted) {
        address = address.yx;
        line_of.xy = line_of.yx;
    }
    address += 2.0;
    line_of.w = address.x * 8.0 + address.y;
    return saturate((line_of + 64.0) / 128.0);
}
