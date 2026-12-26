// A curved tube in its cabinet: the picture bulges inside rounded corners, and the frame around it
// catches its light. MIT, written for retrofx.
// p0: curvature, width of the frame (of the height), strength of the reflection.
#include "common.hlsli"

float4 main(PSInput input) : SV_Target {
    float aspect = output_size.x / output_size.y;
    float2 margin = float2(p0.y / aspect, p0.y) * 2.0;
    float2 at = (input.v_uv * 2.0 - 1.0) / (1.0 - margin);
    at *= 1.0 + p0.x * float2(at.y * at.y, at.x * at.x);

    // The distance out of the screen, a rectangle with rounded corners, in halves of its height.
    const float round_by = 0.07;
    float2 half_size = float2(aspect, 1.0);
    float2 beyond = abs(at) * half_size - (half_size - round_by);
    float out_by = length(max(beyond, 0.0)) - round_by;
    float soft = 3.0 / output_size.y;

    float2 uv = at * 0.5 + 0.5;
    float3 screen = sample_at(saturate(uv));
    screen *= 1.0 - 0.25 * pow(saturate(dot(at, at) * 0.5), 2.0);

    // The frame: dark plastic, a bright lip by the glass, and the picture mirrored in it, blurred.
    float3 frame = float3(0.075, 0.07, 0.068) * (1.0 - 0.5 * saturate(out_by * 6.0));
    frame += 0.09 * smoothstep(0.02, 0.0, abs(out_by - 0.012));
    float2 mirrored = 1.0 - abs(1.0 - abs(uv));
    float3 glow = 0.0;
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            glow += sample_at(saturate(mirrored + float2(x, y) * 0.012));
        }
    }
    frame += glow / 9.0 * p0.z * saturate(1.0 - out_by * 9.0) * step(0.0, out_by);

    return float4(lerp(screen, frame, smoothstep(0.0, soft, out_by)), 1);
}
