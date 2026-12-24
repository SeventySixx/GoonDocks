// What every filter receives. The layout of the constants matches retrofx::Uniforms.
[[vk::combinedImageSampler]] [[vk::binding(0, 2)]]
Texture2D u_texture : register(t0, space2);
[[vk::combinedImageSampler]] [[vk::binding(0, 2)]]
SamplerState u_sampler : register(s0, space2);

[[vk::binding(0, 3)]]
cbuffer Context : register(b0, space3) {
    float2 source_size; // Of the picture this pass reads,
    float2 native_size; // of the game's own screen,
    float2 output_size; // and of the picture this pass makes.
    float2 unused;
    float4 p0; // The filter's parameters, in the order it declares them.
    float4 p1;
};

// The names are those of SDL's compiled vertex shader: its Direct3D 12 build numbers what passes
// between the stages as TEXCOORDs.
struct PSInput {
    float4 v_color : TEXCOORD0;
    float2 v_uv : TEXCOORD1;
};

float3 sample_at(float2 uv) {
    return u_texture.SampleLevel(u_sampler, uv, 0).rgb;
}
