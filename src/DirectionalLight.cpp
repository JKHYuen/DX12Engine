#include "DirectionalLight.h"

#include "DX12EngineCore/CommandList.h"
#include "DX12EngineCore/Device.h"
#include "DX12EngineCore/Mesh.h"
#include "DX12EngineCore/RenderTarget.h"
#include "DX12EngineCore/Texture.h"

#include "EditorGui.h"
#include "PbrPSO.h"
#include "DepthPSO.h"

#include "d3d12.h"
#include "d3dx12_core.h"
#include "dxgiformat.h"
#include <cmath>
#include <DirectXMath.h>
#include <memory>
#include <minwinbase.h>

using namespace DirectX;

DirectionalLight::DirectionalLight(Device& device, DirectionalLightParams params)
    : m_Device(device)
    , m_ShadowBias(params.shadowBias)
    , m_Color(XMFLOAT4(params.color.x, params.color.y, params.color.z, 1.0f))
    , m_ViewPort(D3D12_VIEWPORT(0.0f, 0.0f, (float)params.shadowMapResolution, (float)params.shadowMapResolution, 0.0f, 1.0f))
    , m_LightDistance(params.shadowNearFarZ.y * 0.7f) // random heuristic
    , m_ShadowRenderDistance(params.shadowRenderDistance)
    , m_ShadowNearFarZ(params.shadowNearFarZ)
    , m_DepthPSO(params.depthPSO)
{
    m_DirectionalShadowMapRT = std::make_unique<RenderTarget>();

    XMStoreFloat4x4(&m_LightProjMat, XMMatrixOrthographicLH(m_ShadowRenderDistance, m_ShadowRenderDistance, m_ShadowNearFarZ.x, m_ShadowNearFarZ.y));
    SetEulerDegreeAngles(params.eulerDegreeDir.x, params.eulerDegreeDir.y, params.eulerDegreeDir.z);

    // Create directional light shadow map
    auto shadowMapDesc = CD3DX12_RESOURCE_DESC::Tex2D(
        DXGI_FORMAT_D32_FLOAT, params.shadowMapResolution, params.shadowMapResolution, 1, 1, 1, 0, D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL
    );

    D3D12_CLEAR_VALUE depthClearValue {};
    depthClearValue.Format = DXGI_FORMAT_D32_FLOAT;
    depthClearValue.DepthStencil = { 1.0f, 0 };

    auto shadowMapDepthTexture = std::make_shared<Texture>(m_Device, shadowMapDesc, &depthClearValue);
    shadowMapDepthTexture->SetName(L"Directional Light Shadow Map");
    m_DirectionalShadowMapRT->AttachTexture(AttachmentPoint::DepthStencil, shadowMapDepthTexture);

    // Create SRV for shadow map read and GUI debug
    D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc;
    ZeroMemory(&srvDesc, sizeof(srvDesc));
    srvDesc.Format = DXGI_FORMAT_R32_FLOAT;
    srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = 1;
    srvDesc.Texture2D.MostDetailedMip = 0;
    srvDesc.Texture2D.PlaneSlice = 0;
    srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    shadowMapDepthTexture->CreateShaderResourceView(srvDesc);

    // Initialize ImGui SRV for debug
    EditorGui::Get().RegisterImageSRV(device, shadowMapDepthTexture, &srvDesc, EditorGui::ImGuiDebugSRVIndex::DirectionalShadowMap);
}

void DirectionalLight::SetEulerDegreeAngles(float rotX, float rotY, float rotZ) {
    SetQuaternionAngle(XMQuaternionRotationRollPitchYaw(
        XMConvertToRadians(rotX),
        XMConvertToRadians(rotY),
        XMConvertToRadians(rotZ)
    ));
}

void DirectionalLight::SetQuaternionAngle(XMVECTOR rotationQuaternion) {
    XMVECTOR dirVec = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f); // starting direction chosen arbitrarily
    dirVec = XMVector3Rotate(dirVec, rotationQuaternion);

    XMStoreFloat4(&m_NormDirectionVector, XMVector3Normalize(dirVec));

    m_Translation.x = m_NormDirectionVector.x * -m_LightDistance;
    m_Translation.y = m_NormDirectionVector.y * -m_LightDistance;
    m_Translation.z = m_NormDirectionVector.z * -m_LightDistance;

    // Regenerate view matrix
    static XMFLOAT3 up { 0.0f, 1.0f, 0.0f };
    // Always look at origin, direction determined by m_Translation
    static XMFLOAT3 lookAt { 0.0f, 0.0f, 0.0f };
    XMStoreFloat4x4(&m_LightViewMatrix, XMMatrixLookAtLH(XMLoadFloat3(&m_Translation), XMLoadFloat3(&lookAt), XMLoadFloat3(&up)));
}

// Results can be cached as member var with dirty flag for calculation
XMFLOAT2 DirectionalLight::GetDegreeEulerAngles() const {
    float x = m_NormDirectionVector.x;
    float z = m_NormDirectionVector.y; // *swizzle
    float y = m_NormDirectionVector.z;

    float r = XMVectorGetX(XMVector3Length(XMLoadFloat4(&m_NormDirectionVector)));
    float p = std::acos(z / r);
    float t = std::atan2(x, y);

    float rotX = XMConvertToDegrees(p);
    float rotY = XMConvertToDegrees(t);
    rotX += rotX < 0 ? 360 : 0;
    rotY += rotY < 0 ? 360 : 0;

    return { rotX, rotY };
}

void DirectionalLight::SetShadowNearFarZ(XMFLOAT2 nearFarZ) {
    m_ShadowNearFarZ = nearFarZ;
    XMStoreFloat4x4(&m_LightProjMat, XMMatrixOrthographicLH(m_ShadowRenderDistance, m_ShadowRenderDistance, m_ShadowNearFarZ.x, m_ShadowNearFarZ.y));
}

void DirectionalLight::SetShadowRenderDistance(float distance) {
    m_ShadowRenderDistance = distance;
    XMStoreFloat4x4(&m_LightProjMat, XMMatrixOrthographicLH(m_ShadowRenderDistance, m_ShadowRenderDistance, m_ShadowNearFarZ.x, m_ShadowNearFarZ.y));
}

void DirectionalLight::SetShadowDepthPipelineStateAndRenderTarget(CommandList& directCommandList) const {
    directCommandList.ClearDepthStencilTexture(m_DirectionalShadowMapRT->GetTexture(AttachmentPoint::DepthStencil), D3D12_CLEAR_FLAG_DEPTH);
    directCommandList.SetViewport(m_ViewPort);
    directCommandList.SetRenderTarget(*m_DirectionalShadowMapRT);

    m_DepthPSO->SetPipelineState(directCommandList);
}

void DirectionalLight::RenderObjectToDepth(CommandList& directCommandList, Mesh& mesh, PBRVertexProps vertexProps, const PBRTessellationProps& tessProps) const {
    // Use directional light view/proj matrix and all other copied values from vertexProps
    XMStoreFloat4x4(&vertexProps.MVP, XMLoadFloat4x4(&vertexProps.SRT) * XMLoadFloat4x4(&m_LightViewMatrix) * XMLoadFloat4x4(&m_LightProjMat));

    directCommandList.SetGraphicsDynamicConstantBuffer(PbrPSO::PBRRootParameters::VertexCB, vertexProps);
    directCommandList.SetGraphicsDynamicConstantBuffer(PbrPSO::PBRRootParameters::TessellationCB, tessProps);
    mesh.Draw(directCommandList);
}

std::shared_ptr<Texture> DirectionalLight::GetShadowMapTexture() const { return m_DirectionalShadowMapRT->GetTexture(AttachmentPoint::DepthStencil); }













