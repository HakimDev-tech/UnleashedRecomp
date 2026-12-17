cbuffer PixelShaderConstants : register(b1)
{
    float4 g_aLightField[6] : packoffset(c0);
};

// Mirrors the DXBC generator: the accessor uses a unique function name
// and clamps to the number of elements actually declared in the cbuffer.
float4 XenosRecomp_ConstantAt_g_aLightField(uint INDEX)
{
    return (INDEX < 6) ? g_aLightField[min(INDEX, 5)] : 0.0;
}

float4 main(float4 position : SV_Position) : SV_Target
{
    return XenosRecomp_ConstantAt_g_aLightField(0) +
           XenosRecomp_ConstantAt_g_aLightField(5) +
           XenosRecomp_ConstantAt_g_aLightField(6);
}
