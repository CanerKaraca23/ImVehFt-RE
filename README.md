# ImVehFt 2.1.1 — 1:1 Reverse-Engineering Reconstruction

> [!CAUTION]
> **DO NOT USE ImVehFt!**
>
> **Improved Vehicle Features (ImVehFt)** is a legacy, discontinued 2014 modification containing numerous architectural limitations, compatibility conflicts, and unmaintained hooks.
>
> **Use [ModelExtras](https://github.com/user-grinch/ModelExtras) instead.**
> ModelExtras is the modern, actively maintained, open-source successor that replaces ImVehFt with full compatibility, bug fixes, and active support.

> [!IMPORTANT]
> **EDUCATIONAL & RESEARCH PURPOSES ONLY**
>
> This repository exists strictly for **educational, reverse-engineering study, and code-preservation purposes**. It is a clean-room C++ source reconstruction of the original **ImVehFt v2.1.1 (`ImVehFt.asi`)** binary verified function-by-function against IDA Pro 9.5 disassembly, `DK22Pac/plugin-sdk`, and `gta-reversed`. It is **not** intended as an actively supported gameplay mod release.

---

## Overview

This project provides a complete, 1:1 functional reconstruction of **Improved Vehicle Features (ImVehFt) v2.1.1** for **Grand Theft Auto: San Andreas (1.0 US)**:

- **83 / 83 (100.0%)** core functions reconstructed across 10 modular subsystems (`31,639 / 31,639` bytes of original plugin code covered).
- **40** GTA: San Andreas memory patches & hook points mapped and verified.
- **5** `plugin-sdk` event hooks and **10** naked x86 assembly trampolines/hooks.
- **Zero external DirectX 9 / D3DX DLL dependencies** (`d3dx9_43.dll` / `d3dcompiler_*.dll` completely eliminated).
- Built cleanly with **Visual Studio 2026 (`v145`)**, **C++26 preview (`/std:c++latest`)**, modern `.slnx` solution format, and **static CRT (`/MT`)**, importing only `KERNEL32.dll` and `USER32.dll`.

---

## Key Differences from Original ImVehFt v2.1.1

While preserving **1:1 runtime behavior** of every hook, shader parameter, corona, shadow, emergency light (EML) parser, `.ivfc` color table, and vehicle hierarchy feature, this reconstruction introduces important technical differences:

| Area | Original `ImVehFt.asi` (2014) | This Reconstruction |
| :--- | :--- | :--- |
| **Compiler & C++ Standard** | MSVC 2010 (`v100`), legacy C++03 | **Visual Studio 2026 (`v145`)**, **C++26 (`/std:c++latest`)**, `.slnx` solution |
| **Plugin SDK** | Legacy 2012–2014 `GTA_PLUGIN_SDK` + embedded `injector` (`~26.8 KB`, 328 functions) | Current **[DK22Pac/plugin-sdk](https://github.com/DK22Pac/plugin-sdk)** (all excluded CRT/SDK glue replaced natively) |
| **DirectX 9 / Shader Compilation** | Runtime HLSL compilation via `D3DXCompileShaderFromFileA` (`d3dx9_43.dll` required) | Precompiled `ps_2_0` bytecode embedded directly in `src/DirtLayerShader.h` (`90` DWORDs from `shaders/dirt_layer.fx`) — **no `d3dx9_43.dll` dependency** |
| **PE Imports** | `KERNEL32.dll`, `USER32.dll`, `d3dx9_43.dll` | **`KERNEL32.dll` & `USER32.dll` only** (static CRT `/MT`) |
| **Trailer / Tractor Links** | Original binary swapped `m_pTractor` (`+0x4C4`) and `m_pTrailer` (`+0x4C8`) due to outdated SDK definitions | Uses verified `plugin-sdk` / `gta-reversed` offsets (`m_pTrailer` in `PreRenderHook`, `m_pTractor` in `UpdateBrakeAndReverseBeams`) so trailers and towing trucks match properly |
| **Memory & Buffer Safety** | `128`-byte stack buffer for tyre dirt paths; unchecked `CTxdStore` / `ImVehFtDecals::Render` / `IsSaRenderInstalled` / `InitEmlDummy` bounds | `512`-byte buffer with `sprintf_s`, null-pointer guards on pool/texture/render lookups, bounded EML index check (`1..16`), and bounded `GTA_PLUGIN_SDK` list walk |
| **EML Ambient Property** | Original `RenderMaterialCB` wrote integer-interpreted float `1098907648.0f` (`0x41800000` cast to float) for `surfaceProps.ambient` | Sets `16.0f` directly alongside the verified `RpMaterial` restore buffer |
| **Optional Vanilla Bug Fixes (`IVF_FIXES`)** | Original loaded `plateback1_l.dds` for all 3 night plate slots (`plateback2_l` and `plateback3_l` copy-paste bug) | Preserved 1:1 by default; define `IVF_FIXES` at compile time to enable `plateback2_l` / `plateback3_l` loading |
| **Distributed Assets** | Shipped textures, shaders, `.eml`, `.ivfc`, `.ini` files | Pure C++ source & precompiled bytecode/embedded logo (`src/EmbeddedLogo.h`); no game/mod runtime asset pack included |

---

## Repository Structure

```text
ImVehFt-RE/
├── ImVehFt.slnx              # Visual Studio 2026 solution (Win32 Release / Debug)
├── ImVehFt.vcxproj           # MSBuild project (v145, /std:c++latest, /MT)
├── PROGRESS.md               # Detailed 83-function & 10-category reverse-engineering audit
├── shaders/
│   └── dirt_layer.fx         # Original HLSL dirt blending pixel shader (compiled into DirtLayerShader.h)
└── src/
    ├── Main.cpp              # DllMain entry point & RenderWare attach events
    ├── ImVehFt.h / .cpp      # Core initialization, INI config loading, and all 40 GTA SA memory patches
    ├── CFile.h / .cpp        # Logging, recursive file search, and SA::Render shared-memory detection
    ├── CarColors.h / .cpp    # .ivfc custom vehicle color & variation parser and applicator
    ├── TextureManager.h/.cpp # PNG/embedded logo texture loader & RenderWare TEXM plugin
    ├── DirtLayerShader.h     # Precompiled ps_2_0 bytecode for dirt_layer.fx (90 DWORDs)
    ├── EmbeddedLogo.h        # Embedded IVF_Logo PNG byte array (54,568 bytes)
    ├── ImVehFtDecals.h/.cpp  # Render-to-texture dirt blending shader pipeline
    ├── LicensePlates.h/.cpp  # HD license plate charset & plateback textures + raster renderer
    ├── EmergencyLights.h/.cpp# .eml parser, siren hooks, coronas, point lights, headlight ground shadows
    ├── VehicleData.h         # Per-vehicle extended data (VehicleExtendedData via plugin-sdk)
    ├── VehicleHierarchy.h/.cpp# Vehicle frame scanning (indicators, brake/rev/fog lights, EML, hubs, spoilers)
    ├── VehicleLights.h/.cpp  # Weather, turn signal/fog/high-beam controls, animations & light rendering
    └── VehicleMaterials.h/.cpp# Material callback (dirt, plates, standard/EML lights, custom colors) & grunge hooks
```

---

## Building from Source

### Prerequisites
- **Visual Studio 2026** (or VS 2026 Build Tools) with the **MSVC `v145` x86 (Win32)** C++ toolset installed.
- **[DK22Pac/plugin-sdk](https://github.com/DK22Pac/plugin-sdk)** cloned and built for **GTA San Andreas (`GTASA Release|Win32` and `GTASA Debug|Win32`)**.
  - Set the `PLUGIN_SDK_DIR` environment variable pointing to your `plugin-sdk` root directory, **or** place it at `%USERPROFILE%\Documents\plugin-sdk`.

### Build Steps
1. Open `ImVehFt.slnx` in Visual Studio 2026, select **`Release | Win32`**, and build; **or**
2. Build via Developer Command Prompt / MSBuild:
   ```cmd
   msbuild ImVehFt.slnx /t:Rebuild /p:Configuration=Release /p:Platform=Win32
   ```
3. Output binary is generated at `bin\Release\ImVehFt.asi`.

---

## Verification Status

See [PROGRESS.md](PROGRESS.md) for the full function-by-function inventory (`83 / 83` functions, `31,639 / 31,639` bytes) and excluded CRT/`GTA_PLUGIN_SDK` mapping.

---

## Credits & References
- **DK22Pac** — Original author of *Improved Vehicle Features (ImVehFt)* and creator of [plugin-sdk](https://github.com/DK22Pac/plugin-sdk).
- **gta-reversed** — [gta-reversed](https://github.com/gta-reversed/gta-reversed) for verified GTA: San Andreas class layouts and engine behavior.
