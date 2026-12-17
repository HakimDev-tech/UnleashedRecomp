#include "movie_common.hlsli"

float4 sampleMovieTexture(uint textureIndex, uint samplerIndex, float2 texCoord)
{
    if (textureIndex == 0) return sample2DWithSampler(g_Texture2DDescriptorHeap[0], samplerIndex, texCoord);
    if (textureIndex == 1) return sample2DWithSampler(g_Texture2DDescriptorHeap[1], samplerIndex, texCoord);
    if (textureIndex == 2) return sample2DWithSampler(g_Texture2DDescriptorHeap[2], samplerIndex, texCoord);
    if (textureIndex == 3) return sample2DWithSampler(g_Texture2DDescriptorHeap[3], samplerIndex, texCoord);
    if (textureIndex == 4) return sample2DWithSampler(g_Texture2DDescriptorHeap[4], samplerIndex, texCoord);
    return float4(0.0, 0.0, 0.0, 0.0);
}

PixelShaderOutput main(in Interpolators In)
{
    
    
    PixelShaderOutput Out;
    float ValY = sampleMovieTexture(Tex0_ResourceDescriptorIndex, Tex0_SamplerDescriptorIndex, In.UV).r;
    float ValU = sampleMovieTexture(Tex1_ResourceDescriptorIndex, Tex1_SamplerDescriptorIndex, In.UV).r - 0.5;
    float ValV = sampleMovieTexture(Tex2_ResourceDescriptorIndex, Tex2_SamplerDescriptorIndex, In.UV).r - 0.5;
    float ValA = 1.0;
    float ValD = 0.0;
    if (bAmv)
        ValA = (sampleMovieTexture(Tex3_ResourceDescriptorIndex, Tex3_SamplerDescriptorIndex, In.UV).r - 0.0625) * 1.164;
    if (bZmv)
    {
        ValD = (sampleMovieTexture(Tex4_ResourceDescriptorIndex, Tex4_SamplerDescriptorIndex, In.UV).r - 0.0625) * 1.164;
        if (ValD < 9.0 / 255.0)
        {
            ValD = 0.0;
        }
        else if (ValD < 17.0 / 255.0)
        {
            ValD = fZmin;
        }
        else if (ValD < 224.0 / 255.0)
        {
            ValD = (ValD - 17.0 / 255.0) / (223.0 / 255.0 - 17.0 / 255.0) * (fZmax - fZmin) + fZmin;
        }
        else if (ValD < 240.0 / 255.0)
        {
            ValD = fZmax;
        }
        else
        {
            ValD = 1.0;
        }
    }
    if (bCsc)
    {
        if (ValY < 16.0 / 255.0)
        {
            ValY = ValY * 3.0 / 2.0;
        }
        else if (ValY < 176.0 / 255.0)
        {
            ValY = 24.0 / 255.0 + (ValY - 16.0 / 255.0) / 2.0;
        }
        else if (ValY < 192.0 / 255.0)
        {
            ValY = 104.0 / 255.0 + (ValY - 176.0 / 255.0) / 1.0;
        }
        else
        {
            ValY = 120.0 / 255.0 + (ValY - 192.0 / 255.0) * 2.0;
        }
        if (abs(ValU) < 24.0 / 255.0)
        {
            ValU /= 3.0;
        }
        else
        {
            ValU = (8.0 / 255.0 + (abs(ValU) - 24.0 / 255.0) * (120.0 / 104.0)) * sign(ValU);
        }
        if (abs(ValV) < 24.0 / 255.0)
        {
            ValV /= 3.0;
        }
        else
        {
            ValV = (8.0 / 255.0 + (abs(ValV) - 24.0 / 255.0) * (120.0 / 104.0)) * sign(ValV);
        }
        Out.Color.r = ValY + ValV * 1.402;
        Out.Color.g = ValY - ValU * 0.344 - ValV * 0.714;
        Out.Color.b = ValY + ValU * 1.772;
    }
    else
    {
        ValY = (ValY - 0.0625) * 1.164;
        Out.Color.r = ValY + ValV * 1.596;
        Out.Color.g = ValY - ValU * 0.392 - ValV * 0.813;
        Out.Color.b = ValY + ValU * 2.017;
    }
    Out.Color.a = ValA;
    
    if (any(In.UV < 0.0) || any(In.UV > 1.0))
        Out.Color.rgb = 0.0;
    
    Out.Depth = ValD;
    return Out;
}
