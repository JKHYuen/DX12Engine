#include "BentNormalBaker.h"

#include "DX12EngineCore\RenderTarget.h"
#include "DX12EngineCore\Texture.h"

#include <memory>
#include <d3dx12_core.h>
#include <cstdint>

BentNormalBaker::BentNormalBaker(Device& device, uint32_t resolution) {
    m_BakedBentNormalRT = std::make_unique<RenderTarget>();

    // Create bent normal resource
    auto bentNormalMapDesc = CD3DX12_RESOURCE_DESC::Tex2D(
        DXGI_FORMAT_R8G8B8A8_UNORM, resolution, resolution, 1, 1, 1, 0, D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL
    );

    D3D12_CLEAR_VALUE depthClearValue{};
    depthClearValue.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    float clearColor[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    memcpy(depthClearValue.Color, clearColor, sizeof(float) * 4);

    auto bentNormalTexture = std::make_shared<Texture>(device, bentNormalMapDesc, &depthClearValue);
    bentNormalTexture->SetName(L"Baked Bent Normal Map");
    m_BakedBentNormalRT->AttachTexture(AttachmentPoint::DepthStencil, bentNormalTexture);

    //// Create SRV for shadow map read and GUI debug
    //D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc;
    //ZeroMemory(&srvDesc, sizeof(srvDesc));
    //srvDesc.Format = DXGI_FORMAT_R32_FLOAT;
    //srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    //srvDesc.Texture2D.MipLevels = 1;
    //srvDesc.Texture2D.MostDetailedMip = 0;
    //srvDesc.Texture2D.PlaneSlice = 0;
    //srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    //bentNormalTexture->CreateShaderResourceView(srvDesc);

    //// Initialize ImGui SRV for debug
    //EditorGui::Get().RegisterImageSRV(device, bentNormalTexture, &srvDesc, EditorGui::ImGuiDebugSRVIndex::DirectionalShadowMap);
}
