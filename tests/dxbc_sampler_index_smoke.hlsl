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

    float4 color = tfetch2D(
        s0_Texture2DDescriptorIndex, s0_SamplerDescriptorIndex,
        texCoord, float2(0.0, 0.0));
    color += tfetch2DBicubic(
        s0_Texture2DDescriptorIndex, s0_SamplerDescriptorIndex,
        texCoord, float2(0.0, 0.0));
    color += tfetch3D(
        s0_Texture2DDescriptorIndex, s0_SamplerDescriptorIndex,
        float3(texCoord, 0.5));
    color += tfetchCube(
        s0_Texture2DDescriptorIndex, s0_SamplerDescriptorIndex,
        float3(texCoord, 0.0), cubeMapData);
    return color;
}
