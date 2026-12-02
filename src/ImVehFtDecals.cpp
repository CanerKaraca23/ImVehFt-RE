#include "TextureManager.h"
#include "ImVehFtDecals.h"
#include "DirtLayerShader.h"
#include "CScene.h"
#include "CSprite2d.h"
#include "CRect.h"
#include "CRGBA.h"
#include <Windows.h>

namespace ImVehFtDecals {

void Initialise() {
    g_pDirtCamera = RwCameraCreate();
    RwFrame* frame = RwFrameCreate();
    RwCameraSetFrame(g_pDirtCamera, frame);
    RwCameraSetProjection(g_pDirtCamera, rwPARALLEL);

    auto* device = *reinterpret_cast<IDirect3DDevice9**>(0xC97C28);
    if (!device || FAILED(device->CreatePixelShader(reinterpret_cast<const DWORD*>(g_DirtLayerPSBytecode.data()), &g_pPixelShader))) {
        MessageBoxA(nullptr, "ImVehFtDecals::Initialise: Failed to create pixel shader", nullptr, 0);
        return;
    }
}

TextureMapsData* Render(RwTexture* dirtTex, RwTexture* bodyTex, float dirtLevel) {
    TextureMapsData* maps = dirtTex ? TextureManager::GetMapsData(dirtTex) : nullptr;
    if (!maps || !maps->m_pRenderTex || !g_pDirtCamera || !g_pPixelShader)
        return maps;

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(FALSE));
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, reinterpret_cast<void*>(FALSE));

    g_pDirtCamera->frameBuffer = maps->m_pRenderTex->raster;
    g_pDirtCamera->zBuffer = nullptr;

    RwCameraEndUpdate(Scene.m_pCamera);
    RwCameraBeginUpdate(g_pDirtCamera);

    plugin::Call<0x7FDCD0>(bodyTex->raster, 0); // _rwD3D9SetTexture -> D3D9SetTexture(bodyTex, 0)
    plugin::Call<0x7FDCD0>(dirtTex->raster, 1);

    // NOTE: Wait! Let's verify in binary whether 0x7FDCD0 takes RwRaster* or RwTexture*!
    // In 0x10001FB0 disasm: mov ecx, [ebp+arg_0]; mov edx, [ecx]; push 0; push edx; call 7FDCD0h
    // [tex + 0] IS tex->raster! Exact match!

    auto* device = *reinterpret_cast<IDirect3DDevice9**>(0xC97C28);
    const float psConst[4] = { dirtLevel, 0.0f, 0.0f, 0.0f };
    device->SetPixelShaderConstantF(0, psConst, 1);

    // Temporarily NOP _rwD3D9SetVertexShader(0) and _rwD3D9SetPixelShader(0) inside rwD3D9Im2DRenderPrimitive
    plugin::patch::Nop(0x7FB81D, 5);
    plugin::patch::Nop(0x7FB824, 5);

    plugin::Call<0x7F9FB0>(nullptr);        // _rwD3D9SetVertexShader(nullptr)
    plugin::Call<0x7F9FF0>(g_pPixelShader); // _rwD3D9SetPixelShader(g_pPixelShader)

    const RwRaster* fb = g_pDirtCamera->frameBuffer;
    CRect rect(0.0f, 0.0f, static_cast<float>(fb->width), static_cast<float>(fb->height));
    CRGBA white(255, 255, 255, 255);
    CSprite2d::DrawRect(rect, white);

    // Restore original calls
    plugin::patch::RedirectCall(0x7FB81D, reinterpret_cast<void*>(0x7F9FB0));
    plugin::patch::RedirectCall(0x7FB824, reinterpret_cast<void*>(0x7F9FF0));

    plugin::Call<0x7F9FF0>(nullptr);

    RwCameraEndUpdate(g_pDirtCamera);
    RwCameraBeginUpdate(Scene.m_pCamera);

    maps->m_pRenderTex->filterAddressing = bodyTex->filterAddressing;

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(TRUE));
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, reinterpret_cast<void*>(TRUE));

    return maps;
}

void Shutdown() {
    if (g_pDirtCamera) {
        RwCameraDestroy(g_pDirtCamera);
        g_pDirtCamera = nullptr;
    }
    if (g_pPixelShader) {
        g_pPixelShader->Release();
        g_pPixelShader = nullptr;
    }
}

} // namespace ImVehFtDecals
