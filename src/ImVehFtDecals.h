#pragma once

#include "plugin.h"
#include "RenderWare.h"
#include <d3d9.h>

namespace ImVehFtDecals {
    inline RwCamera* g_pDirtCamera = nullptr;               // 0x1003BD98
    inline IDirect3DPixelShader9* g_pPixelShader = nullptr; // 0x1003BBB0

    // 0x10001E80: Creates RW decal camera and D3D9 pixel shader from embedded ps_2_0 bytecode
    void Initialise();

    // 0x10001FB0: Renders dirt layer overlay onto dirtTex->m_pRenderTex using bodyTex + dirtLevel
    TextureMapsData* Render(RwTexture* dirtTex, RwTexture* bodyTex, float dirtLevel);

    // Shutdown cleanup (called from Shutdown 0x100030B0)
    void Shutdown();
}
