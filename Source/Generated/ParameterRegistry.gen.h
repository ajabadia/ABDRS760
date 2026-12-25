// AUTO-GENERATED FILE — DO NOT EDIT MANUALLY.
// Source schema: roland_s760
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ABDRS760 { namespace Registry {

struct ParamSpec {
    std::uint32_t index;
    const char* id;
    const char* name;
    const char* group;
    float minValue;
    float maxValue;
    float defaultValue;
    int cc;
    int sysexOffset;
    std::uint8_t valueType;
    bool isDiscrete;
};

struct ParamLawEntry {
    float wireMin;
    float wireMax;
    float wireZeroCenter;
    float hostMin;
    float hostMax;
    float hostDefault;
    float domainMin;
    float domainMax;
    float curveP0;
    float curveP1;
    std::int32_t byteOffset;
    std::uint8_t bitShift;
    std::uint8_t bitMask;
    std::uint8_t curveType;
    bool hasWireZeroCenter;
};

inline constexpr std::size_t kParameterCount = 24;

inline constexpr std::array<ParamSpec, kParameterCount> kParameters {{
    { 0u, "patchLevel", "Patch Level", "Master", 0.0f, 127.0f, 127.0f, 7, 0, 1u, true },
    { 1u, "patchPan", "Patch Pan", "Master", -64.0f, 63.0f, 0.0f, 10, 1, 1u, true },
    { 2u, "hardwareMode", "Model Mode", "Master", 0.0f, 1.0f, 0.0f, -1, -1, 1u, true },
    { 3u, "coarseTune", "Coarse Tune", "Pitch", -48.0f, 48.0f, 0.0f, -1, -1, 1u, true },
    { 4u, "fineTune", "Fine Tune", "Pitch", -50.0f, 50.0f, 0.0f, -1, -1, 1u, true },
    { 5u, "filterMode", "TVF Mode", "Filter", 0.0f, 3.0f, 1.0f, -1, -1, 2u, true },
    { 6u, "cutoff", "TVF Cutoff", "Filter", 0.0f, 127.0f, 127.0f, 74, 2, 1u, true },
    { 7u, "resonance", "TVF Resonance", "Filter", 0.0f, 127.0f, 0.0f, 71, 3, 1u, true },
    { 8u, "tvfEnvDepth", "TVF Env Depth", "Filter", -64.0f, 63.0f, 0.0f, -1, -1, 1u, true },
    { 9u, "tvaT1", "TVA Attack", "TVA Env", 0.0f, 127.0f, 127.0f, -1, -1, 1u, true },
    { 10u, "tvaT2", "TVA Decay", "TVA Env", 0.0f, 127.0f, 80.0f, -1, -1, 1u, true },
    { 11u, "tvaL3", "TVA Sustain", "TVA Env", 0.0f, 127.0f, 100.0f, -1, -1, 1u, true },
    { 12u, "tvaT4", "TVA Release", "TVA Env", 0.0f, 127.0f, 75.0f, -1, -1, 1u, true },
    { 13u, "lfoWaveform", "LFO Wave", "LFO", 0.0f, 7.0f, 0.0f, -1, -1, 2u, true },
    { 14u, "lfoRate", "LFO Rate", "LFO", 0.0f, 127.0f, 45.0f, -1, -1, 1u, true },
    { 15u, "lfoTvfDepth", "LFO TVF Depth", "LFO", -64.0f, 63.0f, 0.0f, -1, -1, 1u, true },
    { 16u, "chorus.enabled", "Chorus Power", "Effects", 0.0f, 1.0f, 0.0f, -1, -1, 3u, true },
    { 17u, "chorus.mode", "Chorus Mode", "Effects", 0.0f, 7.0f, 0.0f, -1, -1, 1u, true },
    { 18u, "chorus.rate", "Chorus Rate", "Effects", 0.0f, 1.0f, 0.35f, -1, -1, 0u, false },
    { 19u, "chorus.depth", "Chorus Depth", "Effects", 0.0f, 1.0f, 0.45f, -1, -1, 0u, false },
    { 20u, "chorus.mix", "Chorus Mix", "Effects", 0.0f, 1.0f, 0.2f, 93, 4, 0u, false },
    { 21u, "reverb.enabled", "Reverb Power", "Effects", 0.0f, 1.0f, 1.0f, -1, -1, 3u, true },
    { 22u, "reverb.program", "Reverb Program", "Effects", 0.0f, 7.0f, 2.0f, -1, -1, 1u, true },
    { 23u, "reverb.mix", "Reverb Mix", "Effects", 0.0f, 1.0f, 0.22f, 91, 5, 0u, false }
}};

inline constexpr std::array<ParamLawEntry, kParameterCount> kParamLaws {{
    { 0.0f, 127.0f, 0.0f, 0.0f, 127.0f, 127.0f, 0.0f, 127.0f, 1.0f, 1.0f, 0, 0u, 0u, 0u, false },
    { -64.0f, 63.0f, 64.0f, -64.0f, 63.0f, 0.0f, -64.0f, 63.0f, 1.0f, 1.0f, 1, 0u, 0u, 0u, true },
    { 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, -1, 0u, 0u, 0u, false },
    { -48.0f, 48.0f, 0.0f, -48.0f, 48.0f, 0.0f, -48.0f, 48.0f, 1.0f, 1.0f, -1, 0u, 0u, 0u, false },
    { -50.0f, 50.0f, 0.0f, -50.0f, 50.0f, 0.0f, -50.0f, 50.0f, 1.0f, 1.0f, -1, 0u, 0u, 0u, false },
    { 0.0f, 3.0f, 0.0f, 0.0f, 3.0f, 1.0f, 0.0f, 3.0f, 1.0f, 1.0f, -1, 0u, 0u, 0u, false },
    { 0.0f, 127.0f, 0.0f, 0.0f, 127.0f, 127.0f, 20.0f, 20000.0f, 1.0f, 1.0f, 2, 0u, 0u, 1u, false },
    { 0.0f, 127.0f, 0.0f, 0.0f, 127.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 3, 0u, 0u, 1u, false },
    { -64.0f, 63.0f, 0.0f, -64.0f, 63.0f, 0.0f, -1.0f, 1.0f, 1.0f, 1.0f, -1, 0u, 0u, 0u, false },
    { 0.0f, 127.0f, 0.0f, 0.0f, 127.0f, 127.0f, 0.0f, 127.0f, 1.0f, 1.0f, -1, 0u, 0u, 1u, false },
    { 0.0f, 127.0f, 0.0f, 0.0f, 127.0f, 80.0f, 0.0f, 127.0f, 1.0f, 1.0f, -1, 0u, 0u, 1u, false },
    { 0.0f, 127.0f, 0.0f, 0.0f, 127.0f, 100.0f, 0.0f, 127.0f, 1.0f, 1.0f, -1, 0u, 0u, 0u, false },
    { 0.0f, 127.0f, 0.0f, 0.0f, 127.0f, 75.0f, 0.0f, 127.0f, 1.0f, 1.0f, -1, 0u, 0u, 1u, false },
    { 0.0f, 7.0f, 0.0f, 0.0f, 7.0f, 0.0f, 0.0f, 7.0f, 1.0f, 1.0f, -1, 0u, 0u, 0u, false },
    { 0.0f, 127.0f, 0.0f, 0.0f, 127.0f, 45.0f, 0.1f, 30.0f, 1.0f, 1.0f, -1, 0u, 0u, 0u, false },
    { -64.0f, 63.0f, 0.0f, -64.0f, 63.0f, 0.0f, -1.0f, 1.0f, 1.0f, 1.0f, -1, 0u, 0u, 0u, false },
    { 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, -1, 0u, 0u, 0u, false },
    { 0.0f, 7.0f, 0.0f, 0.0f, 7.0f, 0.0f, 0.0f, 7.0f, 1.0f, 1.0f, -1, 0u, 0u, 0u, false },
    { 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.35f, 0.0f, 1.0f, 1.0f, 1.0f, -1, 0u, 0u, 0u, false },
    { 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.45f, 0.0f, 1.0f, 1.0f, 1.0f, -1, 0u, 0u, 0u, false },
    { 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.2f, 0.0f, 1.0f, 1.0f, 1.0f, 4, 0u, 0u, 0u, false },
    { 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, -1, 0u, 0u, 0u, false },
    { 0.0f, 7.0f, 0.0f, 0.0f, 7.0f, 2.0f, 0.0f, 7.0f, 1.0f, 1.0f, -1, 0u, 0u, 0u, false },
    { 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.22f, 0.0f, 1.0f, 1.0f, 1.0f, 5, 0u, 0u, 0u, false }
}};

[[nodiscard]] inline const ParamSpec* findParameterById(std::string_view id) noexcept {
    for (const auto& entry : kParameters) {
        if (entry.id != nullptr && id == entry.id) return &entry;
    }
    return nullptr;
}

} } // namespace ABDRS760::Registry
