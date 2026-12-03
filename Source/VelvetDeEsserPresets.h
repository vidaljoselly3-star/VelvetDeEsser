#pragma once
#include <array>

namespace VelvetDeEsserPresets
{
    struct Preset
    {
        const char* name;
        float threshold;   // dB
        float range;       // dB (negativo = atenuación máxima)
        float freq;        // Hz
        int   mode;        // 0 = Split Band, 1 = Wide Band
        float drive;       // 0..100 %
    };

    inline const std::array<Preset, 7> presets {{
        { "Default (Split)",      -20.0f,  -8.0f, 7000.0f, 0,  0.0f },
        { "Female Vocal",         -24.0f,  -8.0f, 8000.0f, 0,  0.0f },
        { "Male Vocal",           -22.0f,  -7.0f, 6000.0f, 0,  0.0f },
        { "Lead Vocal Silk",      -26.0f, -10.0f, 7500.0f, 0, 18.0f },
        { "Brass & Sax Tame",     -18.0f,  -6.0f, 5500.0f, 0, 10.0f },
        { "Broadcast Voice",      -22.0f, -10.0f, 6500.0f, 1,  0.0f },
        { "Aggressive Fix",       -32.0f, -16.0f, 7500.0f, 1,  0.0f }
    }};
}
