#include <d3dcompiler.h>
#include <windows.h>

#include <cstdint>
#include <cctype>
#include <fstream>
#include <cstdlib>
#include <regex>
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

    // The DXBC shared-constant declaration is an object-like macro. Remove
    // the empty invocation before preprocessing so FXC does not leave a
    // trailing "()" after expanding the declaration block.
    std::string dxbcSource = std::regex_replace(
        source, std::regex(R"(\bDEFINE_SHARED_CONSTANTS\s*\(\s*\))"),
        "DEFINE_SHARED_CONSTANTS");

    ID3DBlob* preprocessed = nullptr;
    ID3DBlob* diagnostics = nullptr;
    const D3D_SHADER_MACRO macros[] = {
        { "UNLEASHED_RECOMP", "1" },
        { "XENOS_RECOMP_DXBC", "1" },
        { "XENOS_RECOMP_SPEC_CONSTANTS", "0" },
        { nullptr, nullptr }
    };
    HRESULT hr = D3DPreprocess(
        dxbcSource.data(), dxbcSource.size(), inputPath.c_str(), macros,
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

    // Included HLSL files may invoke DEFINE_SHARED_CONSTANTS() after
    // D3DPreprocess has expanded the object-like DXBC macro, leaving a stray
    // empty call expression after g_AlphaThreshold.
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"((g_AlphaThreshold\s*:\s*packoffset\s*\(\s*c17\s*\.\s*x\s*\)\s*;)\s*\(\s*\)\s*;)"),
        "$1");
    // Remove Vulkan-only annotations and flatten descriptor spaces into the
    // fixed register ranges used by the D3D11 descriptor-set implementation.
    replaceAll(sm5Source, "[[vk::push_constant]]", "");
    // FXC SM5 has no Vulkan attributes or ConstantBuffer<T> object syntax.
    // The built-in copy shaders use one 32-bit push constant at b3.
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(\[\s*\[\s*vk::push_constant\s*\]\s*\]\s*)"), "");
    // Strip all remaining Vulkan-only HLSL attributes. Built-in shaders
    // already carry D3D semantics/register declarations for the DXBC path.
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(\[\s*\[\s*vk::[A-Za-z_][A-Za-z0-9_]*\s*(\(\s*[^)]*\s*\))?\s*\]\s*\]\s*)"), "");
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(ConstantBuffer\s*<\s*PushConstants\s*>\s*g_PushConstants\s*:\s*register\s*\(\s*b3\s*\)\s*;)"),
        "cbuffer PushConstants : register(b3) { uint ResourceDescriptorIndex : packoffset(c0.x); };");
    replaceAll(sm5Source,
        "ConstantBuffer < PushConstants > g_PushConstants : register ( b3  ) ;",
        "cbuffer PushConstants : register(b3) { uint ResourceDescriptorIndex : packoffset(c0.x); };");
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(ConstantBuffer[^\r\n]*g_PushConstants[^\r\n]*b3[^\r\n]*;)"),
        "cbuffer PushConstants : register(b3) { uint ResourceDescriptorIndex : packoffset(c0.x); };");
    // Keep this transformation independent of whitespace emitted by
    // D3DPreprocess: replace the complete declaration line by token search.
    size_t pushConstantPosition = sm5Source.find("ConstantBuffer");
    while (pushConstantPosition != std::string::npos) {
        const size_t lineEnd = sm5Source.find('\n', pushConstantPosition);
        const size_t lineLength = (lineEnd == std::string::npos
            ? sm5Source.size() : lineEnd) - pushConstantPosition;
        const std::string declaration = sm5Source.substr(
            pushConstantPosition, lineLength);
        if (declaration.find("g_PushConstants") != std::string::npos &&
            declaration.find("b3") != std::string::npos) {
            sm5Source.replace(pushConstantPosition, lineLength,
                "cbuffer PushConstants : register(b3) { uint ResourceDescriptorIndex : packoffset(c0.x); };");
            break;
        }
        if (lineEnd == std::string::npos) break;
        pushConstantPosition = sm5Source.find("ConstantBuffer", lineEnd + 1);
    }
    // ImGui's push-constant struct is bound at b0. Materialize its fields
    // with explicit packoffsets so the SM5 cbuffer layout matches the C++ ABI.
    size_t imguiPushPosition = sm5Source.find("ConstantBuffer");
    while (imguiPushPosition != std::string::npos) {
        const size_t lineEnd = sm5Source.find('\n', imguiPushPosition);
        const size_t lineLength = (lineEnd == std::string::npos
            ? sm5Source.size() : lineEnd) - imguiPushPosition;
        const std::string declaration = sm5Source.substr(
            imguiPushPosition, lineLength);
        if (declaration.find("g_PushConstants") != std::string::npos &&
            declaration.find("b0") != std::string::npos) {
            sm5Source.replace(imguiPushPosition, lineLength,
                "cbuffer PushConstants : register(b0) { "
                "float2 BoundsMin : packoffset(c0.x); "
                "float2 BoundsMax : packoffset(c0.z); "
                "uint GradientTopLeft : packoffset(c1.x); "
                "uint GradientTopRight : packoffset(c1.y); "
                "uint GradientBottomRight : packoffset(c1.z); "
                "uint GradientBottomLeft : packoffset(c1.w); "
                "uint ShaderModifier : packoffset(c2.x); "
                "uint Texture2DDescriptorIndex : packoffset(c2.y); "
                "float2 DisplaySize : packoffset(c2.z); "
                "float2 InverseDisplaySize : packoffset(c3.x); "
                "float2 Origin : packoffset(c3.z); "
                "float2 Scale : packoffset(c4.x); "
                "float2 ProceduralOrigin : packoffset(c4.z); "
                "float Outline : packoffset(c5.x); };");
            break;
        }
        if (lineEnd == std::string::npos) break;
        imguiPushPosition = sm5Source.find("ConstantBuffer", lineEnd + 1);
    }
    replaceAll(sm5Source, "g_PushConstants . ResourceDescriptorIndex",
        "ResourceDescriptorIndex");
    size_t pushConstantMember = sm5Source.find("g_PushConstants");
    while (pushConstantMember != std::string::npos) {
        size_t memberEnd = pushConstantMember + std::string("g_PushConstants").size();
        while (memberEnd < sm5Source.size() &&
               std::isspace(static_cast<unsigned char>(sm5Source[memberEnd]))) ++memberEnd;
        if (memberEnd < sm5Source.size() && sm5Source[memberEnd] == '.') {
            ++memberEnd;
            while (memberEnd < sm5Source.size() &&
                   std::isspace(static_cast<unsigned char>(sm5Source[memberEnd]))) ++memberEnd;
            const std::string field = "ResourceDescriptorIndex";
            if (sm5Source.compare(memberEnd, field.size(), field) == 0) {
                sm5Source.replace(pushConstantMember,
                    memberEnd + field.size() - pushConstantMember, field);
                pushConstantMember = sm5Source.find("g_PushConstants",
                    pushConstantMember + field.size());
                continue;
            }
        }
        pushConstantMember = sm5Source.find("g_PushConstants",
            pushConstantMember + std::string("g_PushConstants").size());
    }
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(g_PushConstants\s*\.\s*ResourceDescriptorIndex)"),
        "ResourceDescriptorIndex");
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(g_PushConstants\s*\.\s*(\w+))"), "$1");
    // ImGui's descriptor table reserves slot zero and Plume remaps every
    // sampled texture to physical slot one (the high bit is only a font flag).
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(g_Texture2DDescriptorHeap\s*\[\s*Texture2DDescriptorIndex\s*&\s*0x7FFFFFFF\s*\])"),
        "g_Texture2DDescriptorHeap[1]");
    // D3DPreprocess normalizes whitespace in register declarations. Regex
    // matching keeps the SM5 transform independent of that formatting.
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(register\s*\(\s*t0\s*,\s*space0\s*\))"), "register(t0)");
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(register\s*\(\s*t0\s*,\s*space1\s*\))"), "register(t16)");
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(register\s*\(\s*t0\s*,\s*space2\s*\))"), "register(t32)");
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(register\s*\(\s*s0\s*,\s*space3\s*\))"), "register(s0)");
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(register\s*\(\s*s0\s*,\s*space1\s*\))"), "register(s0)");
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(register\s*\(\s*b0\s*,\s*space2\s*\))"), "register(b0)");
    sm5Source = std::regex_replace(sm5Source, std::regex(R"(,\s*space4\b)"), "");
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(g_Texture2DDescriptorHeap\s*\[\s*\])"), "g_Texture2DDescriptorHeap[16]");
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(g_Texture3DDescriptorHeap\s*\[\s*\])"), "g_Texture3DDescriptorHeap[16]");
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(g_TextureCubeDescriptorHeap\s*\[\s*\])"), "g_TextureCubeDescriptorHeap[16]");
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(g_SamplerDescriptorHeap\s*\[\s*\])"), "g_SamplerDescriptorHeap[16]");
    // Unleashed's SharedConstants sampler fields are remapped by Plume to
    // their matching physical slots. Make that slot static for SM5, which
    // forbids dynamically indexed sampler arrays.
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(g_SamplerDescriptorHeap\s*\[\s*s(\d+)_SamplerDescriptorIndex\s*\])"),
        "g_SamplerDescriptorHeap[$1]");
    // Texture descriptor fields are remapped to the matching physical slot
    // by the same SharedConstants virtualization path.
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(g_Texture2DDescriptorHeap\s*\[\s*s(\d+)_Texture2DDescriptorIndex\s*\])"),
        "g_Texture2DDescriptorHeap[$1]");
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(g_Texture3DDescriptorHeap\s*\[\s*s(\d+)_Texture3DDescriptorIndex\s*\])"),
        "g_Texture3DDescriptorHeap[$1]");
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(g_TextureCubeDescriptorHeap\s*\[\s*s(\d+)_TextureCubeDescriptorIndex\s*\])"),
        "g_TextureCubeDescriptorHeap[$1]");
    // The Plume copy path remaps its sole push-constant texture index to t0.
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(g_Texture2DDescriptorHeap\s*\[\s*ResourceDescriptorIndex\s*\])"),
        "g_Texture2DDescriptorHeap[0]");

    // The MSAA resolve path also remaps its single logical texture descriptor
    // to t0 before drawing. FXC SM5 rejects an unbounded Texture2DMS array,
    // so materialize a one-entry array and make the remapped index static.
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(g_Texture2DMSDescriptorHeap\s*\[\s*\])"),
        "g_Texture2DMSDescriptorHeap[1]");
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(g_Texture2DMSDescriptorHeap\s*\[\s*ResourceDescriptorIndex\s*\])"),
        "g_Texture2DMSDescriptorHeap[0]");
    // Resolve every SharedConstants descriptor field to its physical
    // D3D11 slot. The fields are laid out as four 16-entry arrays:
    // Texture2D c0-c3, Texture3D c4-c7, cube c8-c11, samplers c12-c15.
    struct DescriptorFieldBinding {
        std::string field;
        std::string heap;
        uint32_t slot;
    };
    std::vector<DescriptorFieldBinding> descriptorBindings;
    const std::regex descriptorFieldPattern(
        R"(uint\s+([A-Za-z_][A-Za-z0-9_]*_(Texture2D|Texture3D|TextureCube|Sampler)DescriptorIndex)\s*:\s*packoffset\s*\(\s*c([0-9]+)\s*\.\s*([xyzw])\s*\)\s*;)");
    for (std::sregex_iterator it(sm5Source.begin(), sm5Source.end(),
             descriptorFieldPattern), end; it != end; ++it) {
        const std::string field = (*it)[1].str();
        const std::string type = (*it)[2].str();
        const uint32_t registerIndex = static_cast<uint32_t>(
            std::stoul((*it)[3].str()));
        const std::string component = (*it)[4].str();
        const uint32_t baseRegister = type == "Texture2D" ? 0u :
            type == "Texture3D" ? 4u :
            type == "TextureCube" ? 8u : 12u;
        if (registerIndex < baseRegister || registerIndex >= baseRegister + 4u)
            continue;
        const uint32_t componentIndex = component == "x" ? 0u :
            component == "y" ? 1u : component == "z" ? 2u : 3u;
        const uint32_t slot = (registerIndex - baseRegister) * 4u +
            componentIndex;
        if (slot >= 16u) continue;
        const std::string heap = type == "Texture2D"
            ? "g_Texture2DDescriptorHeap" :
            type == "Texture3D" ? "g_Texture3DDescriptorHeap" :
            type == "TextureCube" ? "g_TextureCubeDescriptorHeap" :
            "g_SamplerDescriptorHeap";
        descriptorBindings.push_back({ field, heap, slot });
    }
    for (const auto &binding : descriptorBindings) {
        if (binding.heap == "g_SamplerDescriptorHeap") {
            // Rewrite the declared identifier only in HLSL code, not in
            // comments or quoted literals. Token boundaries prevent edits to
            // similarly named identifiers (for example s1_...Extra).
            const std::regex fieldDeclaration(
                "uint\\s+" + binding.field +
                R"(\\s*:\\s*packoffset\\s*\\(\\s*c[0-9]+\\s*\\.\\s*[xyzw]\\s*\\)\\s*;)");
            std::smatch declarationMatch;
            if (!std::regex_search(sm5Source, declarationMatch, fieldDeclaration))
                continue;

            const size_t useStart = static_cast<size_t>(
                declarationMatch.position() + declarationMatch.length());
            const std::string replacement = std::to_string(binding.slot);
            size_t i = useStart;
            enum class LexState { Code, LineComment, BlockComment, String, Character };
            LexState state = LexState::Code;
            while (i < sm5Source.size()) {
                const char c = sm5Source[i];
                const char next = i + 1 < sm5Source.size() ? sm5Source[i + 1] : '\\0';
                if (state == LexState::Code) {
                    if (c == '/' && next == '/') { state = LexState::LineComment; i += 2; continue; }
                    if (c == '/' && next == '*') { state = LexState::BlockComment; i += 2; continue; }
                    if (c == '"') { state = LexState::String; ++i; continue; }
                    if (c == '\\'') { state = LexState::Character; ++i; continue; }
                    const bool identifierStart = std::isalpha(static_cast<unsigned char>(c)) || c == '_';
                    if (identifierStart) {
                        size_t tokenEnd = i + 1;
                        while (tokenEnd < sm5Source.size()) {
                            const unsigned char tokenChar = static_cast<unsigned char>(sm5Source[tokenEnd]);
                            if (!std::isalnum(tokenChar) && tokenChar != '_') break;
                            ++tokenEnd;
                        }
                        if (sm5Source.compare(i, tokenEnd - i, binding.field) == 0) {
                            sm5Source.replace(i, tokenEnd - i, replacement);
                            i += replacement.size();
                        } else {
                            i = tokenEnd;
                        }
                        continue;
                    }
                } else if (state == LexState::LineComment) {
                    if (c == '\\n') state = LexState::Code;
                } else if (state == LexState::BlockComment) {
                    if (c == '*' && next == '/') { state = LexState::Code; i += 2; continue; }
                } else if (state == LexState::String || state == LexState::Character) {
                    if (c == '\\\\') { i += (i + 1 < sm5Source.size() ? 2 : 1); continue; }
                    if ((state == LexState::String && c == '"') ||
                        (state == LexState::Character && c == '\\'')) state = LexState::Code;
                }
                ++i;
            }
        } else {
            const std::regex accessPattern(binding.heap +
                R"(\\s*\\[\\s*)" + binding.field + R"(\\s*\\])");
            sm5Source = std::regex_replace(sm5Source, accessPattern,
                binding.heap + "[" + std::to_string(binding.slot) + "]");
        }
    }
    // The gamma shader has one texture index in a compact b2 cbuffer; Plume
    // remaps that logical descriptor to t0 before the draw.
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(g_Texture2DDescriptorHeap\s*\[\s*g_TextureDescriptorIndex\s*\])"),
        "g_Texture2DDescriptorHeap[0]");
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(1ull\s*<<\s*semanticIndex)"), "1u << semanticIndex");
    // D3DPreprocess tokenizes the HLSL 64-bit suffix as "1ul l".
    sm5Source = std::regex_replace(sm5Source,
        std::regex(R"(1ul\s*l\s*<<\s*semanticIndex)"), "1u << semanticIndex");
    if (std::getenv("UNLEASHED_DXBC_DUMP_PREPROCESSED")) {
        std::ofstream dump("build/dxbc-preprocessed.hlsl", std::ios::binary);
        if (dump) dump << sm5Source;
    }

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
