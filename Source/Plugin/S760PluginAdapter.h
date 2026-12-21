#pragma once

#include "DiagnosticProbe/DiagnosticSignalProbe.h"
#include "DspEffects/DspRolandJvChorus.h"
#include "DspEffects/DspRolandJvReverb.h"
#include "PluginWrapper/IPluginEngine.h"
#include "PluginWrapper/SpscQueue.h"
#include "SynthEngines/RolandS7xx/RolandS7xxSoundEngine.h"
#include "SynthEngines/StructuredRompler/RomplerBankIndex.h"
#include "SynthEngines/StructuredRompler/RomplerWavePool.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <type_traits>

namespace abd::s760::plugin
{

struct ParamSpec { std::uint32_t idx; const char* id; const char* name; const char* grp; float lo, hi, def; bool step; bool flag; };

struct UiCommand
{
    enum class Type : std::uint8_t { NoteOn, NoteOff, AllNotesOff, Sustain, LoadPreset, PitchBend, ModWheel };
    Type type { Type::AllNotesOff };
    int a { 0 };
    float b { 0.0f };
    float c { 0.0f };
};
static_assert(std::is_trivially_copyable_v<UiCommand>, "UiCommand must be trivially copyable");

class Abdrs760PluginEngine final : public abd::plugin::IPluginEngine
{
public:
    static constexpr std::size_t kParamCount = 24u;
    static const std::array<ParamSpec, kParamCount> kSpecs;

    Abdrs760PluginEngine();
    ~Abdrs760PluginEngine() override = default;

    void prepare(double sampleRate, int maxBlockSize) noexcept override;
    void reset() noexcept override;

    [[nodiscard]] const char* getEngineTypeId() const noexcept override { return "roland_s7xx_synth"; }
    [[nodiscard]] const char* getEngineDisplayName() const noexcept override { return "ABDRS760"; }
    [[nodiscard]] bool supportsDrumMode() const noexcept override { return false; }
    [[nodiscard]] abd::engines::EngineDescriptor getDescriptor() const noexcept override
    { return { "roland_s7xx_synth", "ABDRS760 (Roland S-760 / S-7xx Sampler)", false, false, 32 }; }

    [[nodiscard]] int getFactoryPresetCount() const noexcept override { return engine_.getFactoryPresetCount(); }
    [[nodiscard]] const char* getFactoryPresetName(int i) const noexcept override { return engine_.getFactoryPresetName(i); }
    [[nodiscard]] int getFactoryPresetCategory(int i) const noexcept override { return engine_.getFactoryPresetCategory(i); }
    [[nodiscard]] bool isFactoryPresetDrumMode(int) const noexcept override { return false; }
    [[nodiscard]] bool isActiveStateDrumMode() const noexcept override { return false; }
    bool loadFactoryPreset(int index) noexcept override;
    [[nodiscard]] const char* getCurrentPresetName() const noexcept override { return engine_.getCurrentPresetName(); }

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
    bool loadFactoryPresetLocked(int index) noexcept;
    void drainUiQueueLocked() noexcept;
    void applyPendingProgramChangeLocked() noexcept;
    void applyFxParamsLocked() noexcept;

    mutable std::mutex engineMutex_;
    abd::plugin::SpscQueue<UiCommand, 256> uiQueue_ {};
    abd::rompler::RomplerWavePool wavePool_ {};
    abd::rompler::RomplerBankIndex bankIndex_ {};
    abd::synth::roland_s7xx::RolandS7xxSoundEngine engine_ {};
    abd::dsp::DspRolandJvChorus chorus_ {};
    abd::dsp::DspRolandJvReverb reverb_ {};
    abd::synth::DiagnosticSignalProbe probe_ {};
    std::array<abd::plugin::ParamDescriptor, kParamCount> descriptors_ {};
    abd::engines::EngineTransportContext liveTransport_ {};

    double sampleRate_ { 48000.0 };
    std::atomic<bool> bankMounted_ { false };
    std::atomic<std::size_t> mountedWaveCount_ { 0u };
    std::atomic<int> pendingProgramChange_ { -1 };
    std::atomic<int> activeVoices_ { 0 };
    std::atomic<float> peakL_ { 0.0f }, peakR_ { 0.0f };
    float fxChorusOn_ { 0.0f }, fxChorusMode_ { 0.0f }, fxChorusRate_ { 0.35f }, fxChorusDepth_ { 0.45f }, fxChorusMix_ { 0.20f };
    float fxRevOn_ { 1.0f }, fxRevProg_ { 2.0f }, fxRevMix_ { 0.22f };
    int currentPreset_ { 0 };
};

} // namespace abd::s760::plugin
