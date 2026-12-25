#pragma once

#include "DiagnosticProbe/DiagnosticSignalProbe.h"
#include "DspEffects/DspRolandJvChorus.h"
#include "DspEffects/DspRolandJvReverb.h"
#include "PluginWrapper/AudioPatchMailbox.h"
#include "PluginWrapper/IPluginEngine.h"
#include "PluginWrapper/PluginEngineBase.h"
#include "PluginWrapper/SpscQueue.h"
#include "PluginWrapper/StandaloneSynthCommands.h"
#include "PluginWrapper/StandaloneSynthTelemetry.h"
#include "../Generated/ParameterRegistry.gen.h"
#include "SynthEngines/RolandS7xx/RolandS7xxSoundEngine.h"
#include "SynthEngines/StructuredRompler/RomplerBankIndex.h"
#include "SynthEngines/StructuredRompler/RomplerWavePool.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>

namespace abd::s760::plugin
{

struct S760PatchSnapshot
{
    std::array<float, abd::synth::roland_s7xx::kParamCount> params {};
    std::array<float, 8> fx { 0.0f, 0.0f, 0.35f, 0.45f, 0.20f, 1.0f, 2.0f, 0.22f };
    int presetIndex { 0 };
    std::array<char, 64> presetName {};
};

struct S760BankBundle
{
    abd::rompler::RomplerWavePool pool {};
    std::array<abd::synth::roland_s7xx::Zone, abd::synth::roland_s7xx::kZoneCount> zones {};
};

[[nodiscard]] inline bool validateRolandChecksum(const std::uint8_t* data, std::size_t size) noexcept
{
    if (!data || size < 10u || data[0] != 0xF0u || data[size - 1u] != 0xF7u) return false;
    std::uint32_t sum = 0u;
    for (std::size_t i = 5u; i + 2u < size; ++i) sum += (data[i] & 0x7Fu);
    const std::uint8_t expected = static_cast<std::uint8_t>((128u - (sum & 0x7Fu)) & 0x7Fu);
    return (data[size - 2u] & 0x7Fu) == expected;
}

class Abdrs760PluginEngine final : public abd::plugin::PluginEngineBase
{
public:
    static constexpr std::size_t kScopeSize = 128;
    static constexpr std::size_t kParamCount = ABDRS760::Registry::kParameterCount;

    Abdrs760PluginEngine();
    ~Abdrs760PluginEngine() override = default;

    void prepare(double sampleRate, int maxBlockSize) noexcept override;
    void reset() noexcept override;

    [[nodiscard]] const char* getEngineTypeId() const noexcept override { return "roland_s7xx_synth"; }
    [[nodiscard]] const char* getEngineDisplayName() const noexcept override { return "ABDRS760"; }
    [[nodiscard]] bool supportsDrumMode() const noexcept override { return false; }
    [[nodiscard]] abd::engines::EngineDescriptor getDescriptor() const noexcept override
    { return { "roland_s7xx_synth", "ABDRS760 (Roland S-760 / S-7xx Sampler)", false, true, 32 }; }

    [[nodiscard]] int getFactoryPresetCount() const noexcept override { return controlEngine_.getFactoryPresetCount(); }
    [[nodiscard]] const char* getFactoryPresetName(int i) const noexcept override { return controlEngine_.getFactoryPresetName(i); }
    [[nodiscard]] int getFactoryPresetCategory(int i) const noexcept override { return controlEngine_.getFactoryPresetCategory(i); }
    [[nodiscard]] bool isFactoryPresetDrumMode(int) const noexcept override { return false; }
    [[nodiscard]] bool isActiveStateDrumMode() const noexcept override { return false; }
    bool loadFactoryPreset(int index) noexcept override;
    [[nodiscard]] const char* getCurrentPresetName() const noexcept override;

    bool setParamByKey(std::string_view key, float value) noexcept override;
    bool getParamByKey(std::string_view key, float& outValue) const noexcept override;
    [[nodiscard]] std::string serializeStateJson() const override;
    bool deserializeStateJson(std::string_view jsonText) override;

    [[nodiscard]] const abd::engines::EngineControlInputDescriptor* getControlInputDescriptors(std::size_t& n) const noexcept override;
    void setControlInputs(const float* v, std::size_t n) noexcept override;
    void clearControlInputs() noexcept override;
    void setTransportContext(const abd::engines::EngineTransportContext& ctx) noexcept override;

    void noteOn(int midiNote, float velocity01, float accent01 = 0.0f) noexcept override;
    void noteOff(int midiNote) noexcept override;
    void allNotesOff() noexcept override;
    void setSustainPedal(bool down) noexcept override;
    bool renderBlock(float* outL, float* outR, int numSamples) noexcept override;
    void processBlockBypassed(float* outL, float* outR, int numSamples) noexcept;

    [[nodiscard]] std::size_t getParamCount() const noexcept override { return kParamCount; }
    [[nodiscard]] const abd::plugin::ParamDescriptor* getParamDescriptors() const noexcept override { return descriptors_.data(); }
    void setParamByIndex(std::uint32_t i, float plainValue) noexcept override;
    [[nodiscard]] float getParamByIndex(std::uint32_t i) const noexcept override;
    void handleRawMidi(const std::uint8_t* data, std::size_t size) noexcept override;
    [[nodiscard]] std::uint32_t getTailSamples() const noexcept override;
    bool mountBankMemory(const void* data, std::size_t sizeBytes) override { return mountBankFromMemory(data, sizeBytes); }
    [[nodiscard]] std::string getTelemetryJson() const override;
    std::string handleCustomBridgeCall(std::string_view method, std::string_view argsJson) override;

    bool mountBankFromFile(const std::string& filePath, const std::string& bankId = "roland_s760", bool append = false);
    bool mountBankFromMemory(const void* data, std::size_t sizeBytes, const std::string& bankId = "roland_s760", bool append = false);
    bool bootstrapWorkspaceAndMountBank();
    [[nodiscard]] bool isBankMounted() const noexcept { return bankMounted_.load(std::memory_order_relaxed); }
    [[nodiscard]] std::size_t mountedWaveCount() const noexcept { return mountedWaveCount_.load(std::memory_order_relaxed); }

private:
    void publishSnapshotLocked() noexcept;
    void drainControlMidiMirrorLocked() const noexcept;
    void applyFxAudio(const std::array<float, 8>& fx) noexcept;
    void drainAudioQueues() noexcept;
    void processMidiChunkAudio(const abd::plugin::SynthRawMidiChunk& chunk) noexcept;
    bool commitLoadedBank(abd::rompler::RomplerBankIndex&& nextIdx, bool append);
    void seedFallbackWavePools();

    mutable std::mutex controlMutex_;
    abd::rompler::RomplerWavePool controlFallbackWavePool_ {};
    mutable abd::synth::roland_s7xx::RolandS7xxSoundEngine controlEngine_ {};
    abd::rompler::RomplerBankIndex bankIndex_ {};
    mutable std::array<float, 8> controlFx_ { 0.0f, 0.0f, 0.35f, 0.45f, 0.20f, 1.0f, 2.0f, 0.22f };
    mutable int controlPreset_ { 0 };
    mutable std::array<char, 64> currentPresetName_ {};

    abd::plugin::AudioPatchMailbox<S760PatchSnapshot> patchMailbox_ {};
    abd::plugin::LockFreeBankSlot<S760BankBundle> bankSlot_ {};
    abd::plugin::SpscQueue<abd::plugin::SynthUiCommand, 256> uiQueue_ {};
    abd::plugin::SpscQueue<abd::plugin::SynthRawMidiChunk, 64> audioMidiQueue_ {};
    mutable abd::plugin::SpscQueue<abd::plugin::SynthRawMidiChunk, 64> controlMidiMirrorQueue_ {};

    abd::rompler::RomplerWavePool audioFallbackWavePool_ {};
    abd::synth::roland_s7xx::RolandS7xxSoundEngine audioEngine_ {};
    abd::dsp::DspRolandJvChorus chorus_ {};
    abd::dsp::DspRolandJvReverb reverb_ {};
    abd::synth::DiagnosticSignalProbe probe_ {};
    abd::plugin::StandaloneSynthTelemetry<kScopeSize> telemetry_ {};
    std::array<float, 8> audioFx_ { 0.0f, 0.0f, 0.35f, 0.45f, 0.20f, 1.0f, 2.0f, 0.22f };
    abd::engines::EngineTransportContext audioTransport_ {};
    std::array<std::array<float, abd::synth::roland_s7xx::kParamCount>, 8> factoryParamCache_ {};
    std::array<std::array<char, 64>, 8> factoryPresetNames_ {};
    int factoryPresetCacheCount_ { 0 };

    std::array<abd::plugin::ParamDescriptor, kParamCount> descriptors_ {};
    double sampleRate_ { 48000.0 };
    std::atomic<bool> bankMounted_ { false };
    std::atomic<std::size_t> mountedWaveCount_ { 0u };
    std::atomic<float> revOnAtomic_ { 1.0f };
    std::atomic<float> revMixAtomic_ { 0.22f };
    std::atomic<double> transportBpmAtomic_ { 120.0 };
    std::atomic<float> transportMasterTuneAtomic_ { 0.0f };
};

} // namespace abd::s760::plugin
