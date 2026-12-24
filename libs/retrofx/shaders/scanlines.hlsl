// Dark gaps between the lines of the game's screen. MIT, written for retrofx.
// p0: darkness, brightness.
#include "common.hlsli"

float4 main(PSInput input) : SV_Target {
    float line_place = frac(input.v_uv.y * native_size.y);
    float beam = sin(3.14159265 * line_place);
    float light = lerp(1.0, beam, p0.x) * p0.y;
    return float4(saturate(sample_at(input.v_uv) * light), 1);
}
