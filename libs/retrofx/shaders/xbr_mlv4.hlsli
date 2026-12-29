// What the four passes of Hyllian's xBR multilevel 4 share (xbr_mlv4_pass1..4.hlsl): the game's
// screen as the second texture, and the notice the code comes with. Ported to retrofx from
// edge-smoothing/xbr/shaders/xbr-mlv4-multipass of github.com/libretro/slang-shaders.
//
// Copyright (C) 2011-2015 Hyllian - sergiogdb@gmail.com
//
// Permission is hereby granted, free of charge, to any person obtaining a copy of this software
// and associated documentation files (the "Software"), to deal in the Software without
// restriction, including without limitation the rights to use, copy, modify, merge, publish,
// distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the
// Software is furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all copies or
// substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING
// BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
// NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM,
// DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
#include "common.hlsli"

[[vk::combinedImageSampler]] [[vk::binding(1, 2)]]
Texture2D u_original : register(t1, space2);
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]]
SamplerState u_original_sampler : register(s1, space2);

float3 original_at(float2 uv) {
    return u_original.SampleLevel(u_original_sampler, uv, 0).rgb;
}
