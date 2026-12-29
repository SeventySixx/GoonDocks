// xBR multilevel 4, pass 4 of 4: draws the lines, at the size shown. Reads pass 3 and the game's
// screen. Copyright (C) 2011-2015 Hyllian, MIT: the notice is in xbr_mlv4.hlsli.
#include "xbr_mlv4.hlsli"

// The distance between two colours.
float apart(float3 a, float3 b) {
    float3 d = abs(a - b);
    return d.r + d.g + d.b;
}

float4 main(PSInput input) : SV_Target {
    float2 size = native_size; // Set to the size of the picture the effect began with.
    float2 texel = 1.0 / size;
    float2 uv = input.v_uv * 1.0001;
    float3 position = float3(frac(uv * size) - 0.5, -1.0);
    float2 cell = floor(uv * size) * texel;
    float scale = output_size.x / size.x;

    float3 middle = original_at(uv);
    float3 colour = middle;
    for (int quarter = 0; quarter < 4; ++quarter) {
        float2 within = float2(quarter % 2, quarter / 2) * 0.5 + 0.25;
        float4 line_of = round(u_texture.SampleLevel(u_sampler, cell + within * texel, 0) * 128.0
                               - 64.0);
        float across = floor(line_of.w / 8.0);
        float2 offset = float2(across, line_of.w - 8.0 * across) - 2.0;
        float3 other = original_at(uv + offset * texel);

        float slope = abs(line_of.x / line_of.y);
        float level = max(slope, 1.0 / slope);
        float share = saturate(dot(position, line_of.xyz) * scale / (8.0 * level) + 0.5);
        float3 mixed = lerp(middle, other, share);
        // The quarter that changes the pixel most wins.
        if (quarter == 0 || apart(mixed, middle) > apart(colour, middle)) {
            colour = mixed;
        }
    }
    return float4(colour, 1);
}
