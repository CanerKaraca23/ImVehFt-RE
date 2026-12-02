#include "CarColors.h"
#include "CFile.h"
#include "CModelInfo.h"
#include "CVehicleModelInfo.h"
#include <cstdio>
#include <cstring>

namespace CarColors {

static void ReadNextValidLine(FILE* file, char* buffer, int size) {
    do {
        if (!fgets(buffer, size, file)) {
            buffer[0] = '\0';
            return;
        }
    } while (buffer[0] == '#' || buffer[0] == ';' || buffer[0] == '\0' || buffer[0] == '\n');
}

void __cdecl ReadColorFile(const char* filePath) {
    CFile::WriteLog("CarColors::ReadColorFile: processing %s", filePath);
    FILE* file = fopen(filePath, "rt");
    if (!file)
        return;

    CarColorsEntry entry{};
    char line[256]{};
    char keyword[32]{};
    int modelId = 0;
    int numColors = 0;
    int numVariations = 0;

    ReadNextValidLine(file, line, sizeof(line));
    sscanf(line, "%s %d", keyword, &modelId);
    CFile::WriteLog("  vehicle %d", modelId);
    entry.modelId = static_cast<uint16_t>(modelId);

    ReadNextValidLine(file, line, sizeof(line));
    sscanf(line, "%s %d", keyword, &numColors);
    CFile::WriteLog("  num colors %d", numColors);
    entry.numColors = static_cast<uint8_t>(numColors);
    entry.colors = new CRGBA[numColors]{};

    for (int i = 0; i < numColors; ) {
        ReadNextValidLine(file, line, sizeof(line));
        int r = 0, g = 0, b = 0;
        sscanf(line, "%d %d %d", &r, &g, &b);
        CFile::WriteLog("    color %d %d %d", r, g, b);
        entry.colors[i] = CRGBA(static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b), 255);
        ++i;
    }

    ReadNextValidLine(file, line, sizeof(line));
    sscanf(line, "%s %d", keyword, &numVariations);
    CFile::WriteLog("  num variations %d", numVariations);
    entry.numVariations = static_cast<uint8_t>(numVariations);
    entry.variations = new uint16_t[static_cast<size_t>(numVariations) * 4]{};

    for (int i = 0; i < numVariations; ) {
        ReadNextValidLine(file, line, sizeof(line));
        int c1 = 0, c2 = 0, c3 = 0, c4 = 0;
        sscanf(line, "%d %d %d %d", &c1, &c2, &c3, &c4);
        CFile::WriteLog("    variation %d %d %d %d", c1, c2, c3, c4);
        entry.variations[i * 4 + 0] = static_cast<uint16_t>(c1);
        entry.variations[i * 4 + 1] = static_cast<uint16_t>(c2);
        entry.variations[i * 4 + 2] = static_cast<uint16_t>(c3);
        entry.variations[i * 4 + 3] = static_cast<uint16_t>(c4);
        ++i;
    }

    g_ColorEntries.push_back(entry);
    fclose(file);
}

void ApplyAllColorVariations() {
    for (const auto& entry : g_ColorEntries) {
        auto* modelInfo = reinterpret_cast<CVehicleModelInfo*>(CModelInfo::ms_modelInfoPtrs[entry.modelId]);
        if (!modelInfo)
            continue;

        modelInfo->m_nNumColorVariations = entry.numVariations;
        for (int i = 0; i < entry.numVariations; ++i) {
            modelInfo->m_anPrimaryColors[i] = static_cast<uint8_t>(entry.variations[i * 4 + 0]);
            modelInfo->m_anSecondaryColors[i] = static_cast<uint8_t>(entry.variations[i * 4 + 1]);
            modelInfo->m_anTertiaryColors[i] = static_cast<uint8_t>(entry.variations[i * 4 + 2]);
            modelInfo->m_anQuaternaryColors[i] = static_cast<uint8_t>(entry.variations[i * 4 + 3]);
        }
    }
}

const CarColorsEntry* FindByModelId(uint16_t modelId) {
    for (const auto& entry : g_ColorEntries) {
        if (entry.modelId == modelId)
            return &entry;
    }
    return nullptr;
}

void LoadAll() {
    CFile::FindFiles(CFile::MakePluginPath("ImVehFt\\colors\\*.ivfc"), ReadColorFile);
    ApplyAllColorVariations();
}

void Shutdown() {
    for (auto& entry : g_ColorEntries) {
        delete[] entry.colors;
        delete[] entry.variations;
    }
    g_ColorEntries.clear();
}

} // namespace CarColors
