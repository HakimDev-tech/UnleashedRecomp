#include <d3dcompiler.h>
#include <windows.h>

#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#pragma comment(lib, "d3dcompiler.lib")

namespace
{
    void replaceAll(std::string& source, const std::string& from, const std::string& to)
    {
        size_t position = 0;
        while ((position = source.find(from, position)) != std::string::npos)
        {
            source.replace(position, from.size(), to);
            position += to.size();
        }
    }

    bool writeHeader(const std::string& path, const std::string& symbol, const void* data, size_t size)
    {
        std::ofstream output(path, std::ios::binary);
        if (!output)
            return false;

        output << "#pragma once\n#include <cstdint>\n\n";
        output << "static const uint8_t " << symbol << "[] = {\n";
        const auto* bytes = static_cast<const uint8_t*>(data);
        for (size_t i = 0; i < size; ++i)
        {
            if ((i % 16) == 0)
                output << "    ";
            output << static_cast<unsigned int>(bytes[i]);
            if (i + 1 != size)
                output << ", ";
            if ((i % 16) == 15 || i + 1 == size)
                output << "\n";
        }
        output << "};\n";
        return output.good();
    }
}

int main(int argc, char** argv)
{
    if (argc != 5)
    {
        std::cerr << "Usage: unleashed_dxbc_shader_compiler <input.hlsl> <vs_5_0|ps_5_0> <output.h> <symbol>\n";
        return 2;
    }

    const std::string inputPath = argv[1];
    const std::string target = argv[2];
    const std::string outputPath = argv[3];
    const std::string symbol = argv[4];
    if (target != "vs_5_0" && target != "ps_5_0")
    {
        std::cerr << "Unsupported shader target: " << target << "\n";
        return 2;
    }

    std::ifstream input(inputPath, std::ios::binary);
    if (!input)
    {
        std::cerr << "Unable to open shader source: " << inputPath << "\n";
        return 1;
    }
    const std::string source((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());

    ID3DBlob* preprocessed = nullptr;
    ID3DBlob* diagnostics = nullptr;
    const D3D_SHADER_MACRO macros[] = { { "UNLEASHED_RECOMP", "1" }, { nullptr, nullptr } };
    HRESULT hr = D3DPreprocess(
        source.data(), source.size(), inputPath.c_str(), macros,
        D3D_COMPILE_STANDARD_FILE_INCLUDE, &preprocessed, &diagnostics);
    if (diagnostics)
    {
        const char* message = static_cast<const char*>(diagnostics->GetBufferPointer());
        if (message && diagnostics->GetBufferSize())
            std::cerr << message;
        diagnostics->Release();
        diagnostics = nullptr;
    }
    if (FAILED(hr) || !preprocessed)
    {
        std::cerr << "HLSL preprocessing failed: " << inputPath << " (HRESULT="
                  << std::hex << static_cast<unsigned long>(hr) << ")\n";
        if (preprocessed) preprocessed->Release();
        return 1;
    }

    std::string sm5Source(
        static_cast<const char*>(preprocessed->GetBufferPointer()),
        preprocessed->GetBufferSize());
    preprocessed->Release();

    // Remove Vulkan-only annotations and flatten descriptor spaces into the
    // fixed register ranges used by the D3D11 descriptor-set implementation.
    replaceAll(sm5Source, "[[vk::push_constant]]", "");
    replaceAll(sm5Source, "register(t0, space0)", "register(t0)");
    replaceAll(sm5Source, "register(t0, space1)", "register(t16)");
    replaceAll(sm5Source, "register(t0, space2)", "register(t32)");
    replaceAll(sm5Source, "register(s0, space3)", "register(s0)");
    replaceAll(sm5Source, "register(s0, space1)", "register(s0)");
    replaceAll(sm5Source, "register(b0, space2)", "register(b0)");
    replaceAll(sm5Source, ", space4", "");
    replaceAll(sm5Source, "g_Texture2DDescriptorHeap[]", "g_Texture2DDescriptorHeap[16]");
    replaceAll(sm5Source, "g_Texture3DDescriptorHeap[]", "g_Texture3DDescriptorHeap[16]");
    replaceAll(sm5Source, "g_TextureCubeDescriptorHeap[]", "g_TextureCubeDescriptorHeap[16]");
    replaceAll(sm5Source, "g_SamplerDescriptorHeap[]", "g_SamplerDescriptorHeap[16]");
    replaceAll(sm5Source, "1ull << semanticIndex", "1u << semanticIndex");

    const char* selectHelpers =
        "float select(bool c, float a, float b) { return c ? a : b; }\n"
        "float2 select(bool c, float2 a, float2 b) { return c ? a : b; }\n"
        "float3 select(bool c, float3 a, float3 b) { return c ? a : b; }\n"
        "float4 select(bool c, float4 a, float4 b) { return c ? a : b; }\n"
        "float2 select(bool2 c, float2 a, float2 b) { return float2(c.x ? a.x : b.x, c.y ? a.y : b.y); }\n"
        "float3 select(bool3 c, float3 a, float3 b) { return float3(c.x ? a.x : b.x, c.y ? a.y : b.y, c.z ? a.z : b.z); }\n"
        "float4 select(bool4 c, float4 a, float4 b) { return float4(c.x ? a.x : b.x, c.y ? a.y : b.y, c.z ? a.z : b.z, c.w ? a.w : b.w); }\n";
    sm5Source.insert(0, selectHelpers);

    ID3DBlob* bytecode = nullptr;
    diagnostics = nullptr;
    const UINT flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3;
    hr = D3DCompile(
        sm5Source.data(), sm5Source.size(), inputPath.c_str(), nullptr, nullptr,
        "main", target.c_str(), flags, 0, &bytecode, &diagnostics);
    if (diagnostics)
    {
        const char* message = static_cast<const char*>(diagnostics->GetBufferPointer());
        if (message && diagnostics->GetBufferSize())
            std::cerr << message;
        diagnostics->Release();
    }
    if (FAILED(hr) || !bytecode)
    {
        std::cerr << "DXBC compilation failed: " << inputPath << " (HRESULT="
                  << std::hex << static_cast<unsigned long>(hr) << ")\n";
        if (bytecode) bytecode->Release();
        return 1;
    }

    const bool written = writeHeader(outputPath, symbol, bytecode->GetBufferPointer(), bytecode->GetBufferSize());
    bytecode->Release();
    if (!written)
    {
        std::cerr << "Unable to write DXBC header: " << outputPath << "\n";
        return 1;
    }
    return 0;
}
