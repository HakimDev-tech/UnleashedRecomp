cbuffer PixelShaderConstants : register(b1)
{
    float4 g_aLightField[6] : packoffset(c0);
};

// Mirrors the DXBC generator: the accessor is emitted after the cbuffer and
// clamps to the number of elements actually declared in that cbuffer.
#define g_aLightField(INDEX) (((INDEX) < 6) ? g_aLightField[min((INDEX), 5)] : 0.0)

float4 main(float4 position : SV_Position) : SV_Target
{
    return g_aLightField(0) + g_aLightField(5);
}
