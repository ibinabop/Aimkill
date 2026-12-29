#pragma once

#include <d3d11.h>
#include <string>

struct NullTextureResource
{
    ID3D11ShaderResourceView* srv = nullptr;
    int width  = 0;
    int height = 0;

    bool IsValid() const { return srv != nullptr; }

    void Release()
    {
        if (srv)
        {
            srv->Release();
            srv = nullptr;
        }
        width = 0;
        height = 0;
    }
};

struct NullTextures
{
    NullTextureResource samuraiLogin;
    NullTextureResource toriiGate;
    NullTextureResource operatorAvatar;

    void ReleaseAll()
    {
        samuraiLogin.Release();
        toriiGate.Release();
        operatorAvatar.Release();
    }
};

enum class NullAlphaMode
{
    Preserve,
    BlackKeyScreen
};

std::string NullResolveAssetPath(const std::string& filename);

bool NullLoadTextureFromFileDX11(
    ID3D11Device* device,
    const std::string& filepath,
    NullTextureResource& outTex,
    NullAlphaMode alphaMode = NullAlphaMode::Preserve,
    float alphaBoost = 1.0f);
