#include "../tools/XenosRecomp/XenosRecomp/shader_common.h"

cbuffer SharedConstants : register(b2, space4)
{
    uint s0_Texture2DDescriptorIndex : packoffset(c0.x);
    uint s0_SamplerDescriptorIndex : packoffset(c12.x);
    DEFINE_SHARED_CONSTANTS();
};

float4 main(
    in float4 position : SV_Position,
    in float2 texCoord : TEXCOORD0) : SV_Target0
{
    CubeMapData cubeMapData = (CubeMapData)0;
    cubeMapData.cubeMapDirections[0] = float3(0.0, 0.0, 1.0);
    cubeMapData.cubeMapDirections[1] = float3(0.0, 0.0, -1.0);
    cubeMapData.cubeMapIndex = 0;

    // Keep the texture slot literal: this fixture isolates the DXBC
    // sampler-selection helper. Texture descriptor indexing is validated by
    // the built-in shader compilation and has separate SM5 constraints.
    return sample2DWithSampler(
        g_Texture2DDescriptorHeap[0],
        s0_SamplerDescriptorIndex,
        texCoord);
}
