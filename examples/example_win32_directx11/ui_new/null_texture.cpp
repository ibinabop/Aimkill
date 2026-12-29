#include "null_texture.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include <windows.h>
#include <algorithm>
#include <cmath>
#include <vector>

static bool NullFileExistsA(const std::string& path)
{
    DWORD attr = GetFileAttributesA(path.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
}

std::string NullResolveAssetPath(const std::string& filename)
{
    char exePath[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, exePath, MAX_PATH);
    std::string exeDir(exePath);
    size_t lastSlash = exeDir.find_last_of("\\/");
    if (lastSlash != std::string::npos)
        exeDir = exeDir.substr(0, lastSlash);

    const std::vector<std::string> candidates = {
        exeDir + "\\assets\\" + filename,
        exeDir + "\\..\\assets\\" + filename,
        exeDir + "\\..\\example_win32_directx11\\assets\\" + filename,
        exeDir + "\\..\\..\\assets\\" + filename,
        "assets\\" + filename,
        "..\\assets\\" + filename
    };

    for (const auto& c : candidates)
    {
        if (NullFileExistsA(c))
            return c;
    }
    return exeDir + "\\assets\\" + filename;
}

bool NullLoadTextureFromFileDX11(
    ID3D11Device* device,
    const std::string& filepath,
    NullTextureResource& outTex,
    NullAlphaMode alphaMode,
    float alphaBoost)
{
    if (!device)
        return false;

    outTex.Release();

    int w = 0, h = 0, channels = 0;
    unsigned char* pixels = stbi_load(filepath.c_str(), &w, &h, &channels, 4);
    if (!pixels || w <= 0 || h <= 0)
    {
        if (pixels)
            stbi_image_free(pixels);
        return false;
    }

    if (alphaMode == NullAlphaMode::BlackKeyScreen)
    {
        const size_t total = static_cast<size_t>(w) * static_cast<size_t>(h);
        for (size_t i = 0; i < total; ++i)
        {
            unsigned char* p = pixels + i * 4;
            float r = p[0] / 255.0f;
            float g = p[1] / 255.0f;
            float b = p[2] / 255.0f;
            float mx = (std::max)(r, (std::max)(g, b));

            float a = (mx - 0.04f) / 0.72f;
            a = std::clamp(a * alphaBoost, 0.0f, 1.0f);
            if (a > 0.01f)
            {
                float inv = 1.0f / (std::max)(mx, 0.14f);
                p[0] = static_cast<unsigned char>(std::clamp(r * inv * 255.0f, 0.0f, 255.0f));
                p[1] = static_cast<unsigned char>(std::clamp(g * inv * 255.0f, 0.0f, 255.0f));
                p[2] = static_cast<unsigned char>(std::clamp(b * inv * 255.0f, 0.0f, 255.0f));
            }
            p[3] = static_cast<unsigned char>(a * 255.0f);
        }
    }

    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = static_cast<UINT>(w);
    desc.Height = static_cast<UINT>(h);
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA initData = {};
    initData.pSysMem = pixels;
    initData.SysMemPitch = static_cast<UINT>(w * 4);

    ID3D11Texture2D* tex2D = nullptr;
    HRESULT hr = device->CreateTexture2D(&desc, &initData, &tex2D);
    stbi_image_free(pixels);
    if (FAILED(hr) || !tex2D)
        return false;

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Format = desc.Format;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = 1;
    srvDesc.Texture2D.MostDetailedMip = 0;

    hr = device->CreateShaderResourceView(tex2D, &srvDesc, &outTex.srv);
    tex2D->Release();
    if (FAILED(hr) || !outTex.srv)
        return false;

    outTex.width = w;
    outTex.height = h;
    return true;
}
