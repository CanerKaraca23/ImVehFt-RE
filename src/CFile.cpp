#include "CFile.h"
#include <Windows.h>
#include <cstdarg>
#include <cstring>

namespace CFile {

FILE* OpenLog() {
    if (!g_bInitialised) {
        MessageBoxA(nullptr, "CFile::m_bInitialised - FALSE", "CFile::Open", 0);
        return nullptr;
    }
    strcpy_s(g_TempPath, sizeof(g_TempPath), g_PluginDir);
    strcat_s(g_TempPath, sizeof(g_TempPath), "ImVehFt.log");
    return fopen(g_TempPath, "w");
}

void WriteLog(const char* format, ...) {
    if (!g_bLogReady || !g_LogFile)
        return;

    char buffer[512]{};
    va_list args;
    va_start(args, format);
    _vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    fputs(buffer, g_LogFile);
    fputs("\n", g_LogFile);
}

const char* MakePluginPath(const char* relativePath) {
    strcpy_s(g_TempPath, sizeof(g_TempPath), g_PluginDir);
    strcat_s(g_TempPath, sizeof(g_TempPath), relativePath);
    return g_TempPath;
}

int __cdecl FindFiles(const char* fileMask, void(__cdecl* callback)(const char*)) {
    WIN32_FIND_DATAA findData{};
    char searchMask[264]{};
    char subDirMask[264]{};
    char matchedPath[264]{};
    LPSTR filePart = nullptr;

    if (GetFullPathNameA(fileMask, 260, searchMask, &filePart) == 0 || filePart == nullptr)
        return 0;

    char savedMask[264]{};
    strcpy_s(savedMask, sizeof(savedMask), filePart);
    strcpy_s(filePart, sizeof(searchMask) - static_cast<size_t>(filePart - searchMask), "*.*");

    findData.dwFileAttributes = FILE_ATTRIBUTE_DIRECTORY;
    HANDLE hFind = FindFirstFileA(searchMask, &findData);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (strncmp(findData.cFileName, ".", 1) != 0 &&
                strncmp(findData.cFileName, "..", 2) != 0 &&
                (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
            {
                LPSTR subFilePart = nullptr;
                if (GetFullPathNameA(fileMask, 260, subDirMask, &subFilePart) == 0 || subFilePart == nullptr) {
                    FindClose(hFind);
                    return 0;
                }
                strcpy_s(subFilePart, sizeof(subDirMask) - static_cast<size_t>(subFilePart - subDirMask), findData.cFileName);
                strcat_s(subDirMask, sizeof(subDirMask), "\\");
                strcat_s(subDirMask, sizeof(subDirMask), savedMask);
                FindFiles(subDirMask, callback);
            }
        } while (FindNextFileA(hFind, &findData));
        FindClose(hFind);
    }

    hFind = FindFirstFileA(fileMask, &findData);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
                LPSTR matchFilePart = nullptr;
                if (GetFullPathNameA(fileMask, 260, matchedPath, &matchFilePart) == 0 || matchFilePart == nullptr) {
                    FindClose(hFind);
                    return 0;
                }
                strcpy_s(matchFilePart, sizeof(matchedPath) - static_cast<size_t>(matchFilePart - matchedPath), findData.cFileName);
                callback(matchedPath);
            }
        } while (FindNextFileA(hFind, &findData));
        FindClose(hFind);
    }

    return 1;
}

bool IsSaRenderInstalled() {
    // Mirrors legacy GTA_PLUGIN_SDK shared-memory check (0x1000A4F0)
    struct LegacyListNode {
        LegacyListNode* next;
        LegacyListNode* prev;
        const char* pluginName;
    };
    HANDLE hMap = OpenFileMappingA(FILE_MAP_READ, FALSE, "GTA_PLUGIN_SDK");
    if (!hMap)
        return false;

    auto* view = static_cast<const uintptr_t*>(MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, 0));
    bool found = false;
    if (view && view[3] != 0) {
        auto* sentinel = reinterpret_cast<const LegacyListNode*>(view[3]);
        const LegacyListNode* node = sentinel->prev;
        for (int step = 0; node && node != sentinel && step < 256; ++step) {
            if (node->pluginName && strcmp(node->pluginName, "SA::Render") == 0) {
                found = true;
                break;
            }
            node = node->prev;
        }
    }
    if (view)
        UnmapViewOfFile(view);
    CloseHandle(hMap);
    return found;
}

} // namespace CFile
