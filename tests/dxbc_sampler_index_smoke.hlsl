#include "../tools/XenosRecomp/XenosRecomp/shader_common.h"

cbuffer SharedConstants : register(b2, space4)
{
    uint s0_Texture2DDescriptorIndex : packoffset(c0.x);
    uint s0_SamplerDescriptorIndex : packoffset(c12.x);
    uint s5_SamplerDescriptorIndex : packoffset(c13.y);
    uint s10_SamplerDescriptorIndex : packoffset(c14.z);
    uint s15_SamplerDescriptorIndex : packoffset(c15.w);
    DEFINE_SHARED_CONSTANTS();
};

// These comment-only references must remain untouched by the sampler rewrite:
// s0_SamplerDescriptorIndex, s5_SamplerDescriptorIndex,
// s10_SamplerDescriptorIndex, s15_SamplerDescriptorIndex.

float4 main(
    in float4 position : SV_Position,
    in float2 texCoord : TEXCOORD0) : SV_Target0
{
    // Keep texture indexing literal: this fixture isolates sampler selection.
    uint s0_SamplerDescriptorIndexExtra = 7;
    Texture2D<float4> sampledTexture = g_Texture2DDescriptorHeap[0];
    float4 c0 = sample2DWithSampler(sampledTexture, s0_SamplerDescriptorIndex, texCoord);
    float4 c5 = sample2DWithSampler(sampledTexture, s5_SamplerDescriptorIndex, texCoord);
    float4 c10 = sample2DWithSampler(sampledTexture, s10_SamplerDescriptorIndex, texCoord);
    float4 c15 = sample2DWithSampler(sampledTexture, s15_SamplerDescriptorIndex, texCoord);
    return (c0 + c5 + c10 + c15) * 0.25 + s0_SamplerDescriptorIndexExtra * 0.0;
}
