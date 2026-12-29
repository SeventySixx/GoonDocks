// xBR multilevel 4, pass 1 of 4: which edge, and how long, crosses each corner of each pixel.
// Read at the game's size, written at the same. Copyright (C) 2011-2015 Hyllian, MIT: the notice
// is in xbr_mlv4.hlsli.
#include "common.hlsli"

// The weighted size of a colour's Y, U and V.
float measure(float3 colour) {
    float3 yuv = float3(dot(colour, float3(0.299, 0.587, 0.114)),
                        dot(colour, float3(-0.169, -0.331, 0.499)),
                        dot(colour, float3(0.499, -0.418, -0.0813)));
    return dot(abs(yuv), float3(4.0, 1.0, 2.0));
}

float4 measure4(float3 a, float3 b, float3 c, float3 d) {
    return float4(measure(a), measure(b), measure(c), measure(d));
}

float4 df(float4 a, float4 b) {
    return abs(a - b);
}

bool4 eq(float4 a, float4 b) {
    return df(a, b) < 2.0;
}

float4 weighted_distance(float4 a, float4 b, float4 c, float4 d, float4 e, float4 f, float4 g,
                         float4 h) {
    return df(a, b) + df(a, c) + df(d, e) + df(d, f) + 4.0 * df(g, h);
}

float4 main(PSInput input) : SV_Target {
    float2 texel = 1.0 / source_size;
#define TEX(x, y) sample_at(input.v_uv + float2(x, y) * texel)
    //         A3 B3 C3
    //         A1 B1 C1
    //   A2 A0 A  B  C  C4 C6
    //   D2 D0 D  E  F  F4 F6
    //   G2 G0 G  H  I  I4 I6
    //         G5 H5 I5
    //         G7 H7 I7
    float3 A3 = TEX(-1, -3), B3 = TEX(0, -3), C3 = TEX(1, -3);
    float3 A1 = TEX(-1, -2), B1 = TEX(0, -2), C1 = TEX(1, -2);
    float3 A2 = TEX(-3, -1), A0 = TEX(-2, -1), A = TEX(-1, -1), B = TEX(0, -1);
    float3 C = TEX(1, -1), C4 = TEX(2, -1), C6 = TEX(3, -1);
    float3 D2 = TEX(-3, 0), D0 = TEX(-2, 0), D = TEX(-1, 0), E = TEX(0, 0);
    float3 F = TEX(1, 0), F4 = TEX(2, 0), F6 = TEX(3, 0);
    float3 G2 = TEX(-3, 1), G0 = TEX(-2, 1), G = TEX(-1, 1), H = TEX(0, 1);
    float3 I = TEX(1, 1), I4 = TEX(2, 1), I6 = TEX(3, 1);
    float3 G5 = TEX(-1, 2), H5 = TEX(0, 2), I5 = TEX(1, 2);
    float3 G7 = TEX(-1, 3), H7 = TEX(0, 3), I7 = TEX(1, 3);
#undef TEX

    // Each value holds the same neighbour seen from the four corners.
    float4 b = measure4(B, D, H, F);
    float4 c = measure4(C, A, G, I);
    float4 e = measure(E);
    float4 d = b.yzwx;
    float4 f = b.wxyz;
    float4 g = c.zwxy;
    float4 h = b.zwxy;
    float4 i = c.wxyz;

    float4 i4 = measure4(I4, C1, A0, G5);
    float4 i5 = measure4(I5, C4, A1, G0);
    float4 h5 = measure4(H5, F4, B1, D0);
    float4 f4 = h5.yzwx;
    float4 c1 = i4.yzwx;
    float4 g0 = i5.wxyz;
    float4 b1 = h5.zwxy;
    float4 d0 = h5.wxyz;

    float4 i6 = measure4(I6, C3, A2, G7);
    float4 i7 = measure4(I7, C6, A3, G2);
    float4 h7 = measure4(H7, F6, B3, D2);
    float4 c3 = i6.yzwx;
    float4 g2 = i7.wxyz;
    float4 b3 = h7.zwxy;
    float4 d2 = h7.wxyz;

    // Where each level may be drawn at all.
    bool4 lv1 = and(e != f, e != h);
    bool4 lv2_left = and(and(e != g, d != g), or(eq(e, d), eq(h, g)));
    bool4 lv2_up = and(and(e != c, b != c), or(eq(e, b), eq(f, c)));
    bool4 lv3_left = and(and(e != g0, d0 != g0), or(eq(d, d0), eq(g, g0)));
    bool4 lv3_up = and(and(e != c1, b1 != c1), or(eq(b, b1), eq(c, c1)));
    bool4 lv4_left = and(and(e != g2, d2 != g2), or(eq(d0, d2), eq(g0, g2)));
    bool4 lv4_up = and(and(e != c3, b3 != c3), or(eq(b1, b3), eq(c1, c3)));

    float4 wd1 = weighted_distance(e, c, g, i, h5, f4, h, f);
    float4 wd2 = weighted_distance(h, d, i5, f, i4, b, e, i);

    // The edge detection rules, weakest first.
    bool4 edr0 = and(wd1 <= wd2, lv1);
    bool4 apart_f = and(!eq(f, b), !(df(f, b) > df(f, c)));
    bool4 apart_h = and(!eq(h, d), !(df(h, d) > df(h, g)));
    bool4 edr = and(and(wd1 < wd2, lv1), or(or(apart_f, apart_h), or(eq(e, g), eq(e, c))));
    bool4 left = and(and(2.0 * df(f, g) <= df(h, c), lv2_left), edr);
    bool4 up = and(and(df(f, g) >= 2.0 * df(h, c), lv2_up), edr);
    bool4 left3 = and(and(4.0 * df(f, g0) <= df(h, c1), lv3_left), left);
    bool4 up3 = and(and(df(f, g0) >= 4.0 * df(h, c1), lv3_up), up);
    bool4 left4 = and(and(4.0 * df(f, g2) <= df(h, c3), lv4_left), left3);
    bool4 up4 = and(and(df(f, g2) >= 4.0 * df(h, c3), lv4_up), up3);

    // One number for each corner; the later lines win.
    float4 info = select(edr0, 1.0, 0.0);
    info = select(edr, 2.0, info);
    info = select(and(up, !left), 3.0, info);
    info = select(and(left, !up), 4.0, info);
    info = select(and(up3, !left3), 5.0, info);
    info = select(and(left3, !up3), 6.0, info);
    info = select(and(up4, !left4), 7.0, info);
    info = select(and(left4, !up4), 8.0, info);
    return info / 255.0;
}
