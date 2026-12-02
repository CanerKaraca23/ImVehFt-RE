#pragma once

#include <cstdio>

namespace CFile {
    inline char g_PluginDir[512]{};         // 0x1003A8C8 (Str)
    inline char g_TempPath[512]{};          // 0x1003A6C8 (FileName)
    inline FILE* g_LogFile = nullptr;       // 0x1003A6C0 (Stream)
    inline bool g_bLogReady = false;        // 0x1003A6C4
    inline bool g_bInitialised = false;     // 0x1003A6C5

    // 0x10001520: Opens ImVehFt.log in g_PluginDir
    FILE* OpenLog();

    // 0x100014C0: Writes a formatted line to ImVehFt.log
    void WriteLog(const char* format, ...);

    // Helper replacing repeated strcpy_s(FileName, Str); strcat_s(FileName, rel)
    const char* MakePluginPath(const char* relativePath);

    // 0x10001B90: Recursively searches files matching mask and calls callback(fullPath)
    int __cdecl FindFiles(const char* fileMask, void(__cdecl* callback)(const char*));

    // 0x1000A4F0: Checks GTA_PLUGIN_SDK shared memory to see if "SA::Render" plugin is present
    bool IsSaRenderInstalled();
}
