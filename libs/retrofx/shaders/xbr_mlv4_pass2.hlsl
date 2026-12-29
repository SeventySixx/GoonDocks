// xBR multilevel 4, pass 2 of 4: takes back the edges that would not join up with those of the
// pixels around. Reads pass 1 and the game's screen, at its size. Copyright (C) 2011-2015
// Hyllian, MIT: the notice is in xbr_mlv4.hlsli.
#include "xbr_mlv4.hlsli"

float luma(float3 colour) {
    return dot(colour, 48.0 * float3(0.299, 0.587, 0.114));
}

float4 luma4(float3 a, float3 b, float3 c, float3 d) {
    return float4(luma(a), luma(b), luma(c), luma(d));
}

float4 df(float4 a, float4 b) {
    return abs(a - b);
}

float4 main(PSInput input) : SV_Target {
    float2 texel = 1.0 / source_size;
#define TEX(x, y) original_at(input.v_uv + float2(x, y) * texel)
#define INFO(x, y) \
    round(255.0 * u_texture.SampleLevel(u_sampler, input.v_uv + float2(x, y) * texel, 0))
    float3 A1 = TEX(-1, -2), B1 = TEX(0, -2), C1 = TEX(1, -2);
    float3 A = TEX(-1, -1), B = TEX(0, -1), C = TEX(1, -1);
    float3 D = TEX(-1, 0), E = TEX(0, 0), F = TEX(1, 0);
    float3 G = TEX(-1, 1), H = TEX(0, 1), I = TEX(1, 1);
    float3 G5 = TEX(-1, 2), H5 = TEX(0, 2), I5 = TEX(1, 2);
    float3 A0 = TEX(-2, -1), D0 = TEX(-2, 0), G0 = TEX(-2, 1);
    float3 C4 = TEX(2, -1), F4 = TEX(2, 0), I4 = TEX(2, 1);

    float4 pb = INFO(0, -1);
    float4 pd = INFO(-1, 0);
    float4 pe = INFO(0, 0);
    float4 pf = INFO(1, 0);
    float4 ph = INFO(0, 1);
#undef TEX
#undef INFO

    float4 b = luma4(B, D, H, F);
    float4 c = luma4(C, A, G, I);
    float4 e = luma(E);
    float4 f = b.wxyz;
    float4 g = c.zwxy;
    float4 h = b.zwxy;
    float4 i = c.wxyz;
    float4 i4 = luma4(I4, C1, A0, G5);
    float4 i5 = luma4(I5, C4, A1, G0);
    float4 h5 = luma4(H5, F4, B1, D0);
    float4 f4 = h5.yzwx;

    // The neighbours' numbers for the corners that continue this pixel's.
    float4 f2 = float4(pf.z, pb.w, pd.x, ph.y);
    float4 h2 = float4(ph.z, pf.w, pb.x, pd.y);
    float4 f1 = float4(pf.y, pb.z, pd.w, ph.x);
    float4 h3 = float4(ph.w, pf.x, pb.y, pd.z);

    bool4 neighbours = or(pe.yzwx > 1.0, pe.wxyz > 1.0);
    bool4 jag1 = or(f2 > 1.0, h2 > 1.0);
    bool4 jag2 = or(f2 > 2.0, h2 > 2.0);
    bool4 jag3 = or(f2 > 4.0, h2 > 4.0);

    // A long edge that nothing continues becomes a shorter one.
    pe = select(and(or(pe == 7.0, pe == 8.0), !jag3), pe - 2.0, pe);
    pe = select(and(or(pe == 5.0, pe == 6.0), !jag2), pe - 2.0, pe);

    bool4 jag91 = and(and(or(df(e, h) > df(h, i), df(f4, i4) > df(i4, i)), f2 > 1.0), f1 > 1.0);
    bool4 jag92 = and(and(or(df(e, f) > df(f, i), df(h5, i5) > df(i5, i)), h2 > 1.0), h3 > 1.0);
    bool4 jag93 = df(e, g) / (df(h, g) + 0.000000001) > 2.0;
    bool4 jag94 = df(e, c) / (df(f, c) + 0.000000001) > 2.0;
    bool4 jag9 = !or(and(jag91, jag93), and(jag92, jag94));

    bool4 keep = or(pe == 0.0, and(or(!neighbours, jag1), jag9));
    return select(keep, pe, 1.0) / 255.0;
}
