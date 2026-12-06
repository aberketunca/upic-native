#pragma once
#include <cstddef>

namespace upic
{
constexpr int wtSize = 256;     // samples per cycle
constexpr int wtLevels = 8;     // mip levels, each halves the harmonic count (127 -> 1)

// Normalises raw (DC removed, peak 1) and writes wtLevels band-limited copies,
// level 0 being the full-bandwidth table. mips holds wtLevels * wtSize floats.
void buildMips(const float* raw, float* mips);

int numPresets();
const char* presetName(int);
void fillPreset(int index, float* raw);   // writes wtSize floats
}
