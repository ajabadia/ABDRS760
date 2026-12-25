#include "S760PluginAdapter.h"

#include <choc/text/choc_JSON.h>

#include <algorithm>
#include <cmath>
#include <locale>
#include <memory>
#include <sstream>

namespace abd::s760::plugin
{
namespace
{
int findFxIndex(std::string_view key) noexcept
{
    static constexpr const char* kFxKeys[8] = {
        "chorus.enabled", "chorus.mode", "chorus.rate", "chorus.depth", "chorus.mix",
        "reverb.enabled", "reverb.program", "reverb.mix",
    };
    for (int i = 0; i < 8; ++i) if (key == kFxKeys[i]) return i;
    return -1;
}

bool setFxValue(std::array<float, 8>& fx, int idx, float value) noexcept
{
    if (idx == 0 || idx == 5) { fx[static_cast<std::size_t>(idx)] = value >= 0.5f ? 1.0f : 0.0f; return true; }
    if (idx == 1 || idx == 6) { fx[static_cast<std::size_t>(idx)] = std::clamp(value, 0.0f, 7.0f); return true; }
    if (idx >= 0 && idx < 8) { fx[static_cast<std::size_t>(idx)] = std::clamp(value, 0.0f, 1.0f); return true; }
    return false;
}
} // namespace

Abdrs760PluginEngine::Abdrs760PluginEngine()
{
    for (std::size_t i = 0; i < kParamCount; ++i)
    {
        const auto& s = ABDRS760::Registry::kParameters[i];
        std::uint32_t f = abd::plugin::kParamAutomatable;
        if (s.valueType == 3u) f |= abd::plugin::kParamBoolean;
        else if (s.isDiscrete) f |= abd::plugin::kParamStepped;
        descriptors_[i] = { s.index, s.id, s.name, s.group, s.minValue, s.maxValue, s.defaultValue, f };
    }
    factoryPresetCacheCount_ = std::min(8, controlEngine_.getFactoryPresetCount());
    for (int i = 0; i < factoryPresetCacheCount_; ++i)
    {
        if (controlEngine_.loadFactoryPreset(i))
        {
            for (int p = 0; p < abd::synth::roland_s7xx::kParamCount; ++p)
            {
                factoryParamCache_[static_cast<std::size_t>(i)][static_cast<std::size_t>(p)] =
                    controlEngine_.param(static_cast<abd::synth::roland_s7xx::ParamId>(p));
            }
            abd::plugin::copyFixedSynthName(
                factoryPresetNames_[static_cast<std::size_t>(i)].data(),
                factoryPresetNames_[static_cast<std::size_t>(i)].size(),
                controlEngine_.getCurrentPresetName());
        }
    }
    controlEngine_.attachWavePool(&controlFallbackWavePool_);
    audioEngine_.attachWavePool(&audioFallbackWavePool_);
    abd::plugin::copyFixedSynthName(currentPresetName_.data(), currentPresetName_.size(), "roland_s7xx_init");
    prepare(48000.0, 512);
    (void)loadFactoryPreset(0);
    seedFallbackWavePools();
}

void Abdrs760PluginEngine::prepare(double sampleRate, int maxBlockSize) noexcept
{
    std::lock_guard<std::mutex> lk(controlMutex_);
    sampleRate_ = sampleRate > 8000.0 ? sampleRate : 48000.0;
    const int block = maxBlockSize > 0 ? maxBlockSize : 512;
    controlEngine_.prepare(sampleRate_, block);
    audioEngine_.prepare(sampleRate_, block);
    chorus_.prepare(sampleRate_);
    reverb_.prepare(sampleRate_);
    probe_.prepare(sampleRate_);
    telemetry_.reset();
    applyFxAudio(controlFx_);
}

void Abdrs760PluginEngine::reset() noexcept
{
    std::lock_guard<std::mutex> lk(controlMutex_);
    controlEngine_.reset();
    audioEngine_.reset();
    chorus_.reset();
    reverb_.reset();
    probe_.reset();
    telemetry_.reset();
    audioTransport_ = {};
}

void Abdrs760PluginEngine::publishSnapshotLocked() noexcept
{
    auto& slot = patchMailbox_.stagingSlot();
    for (int i = 0; i < abd::synth::roland_s7xx::kParamCount; ++i)
        slot.params[static_cast<std::size_t>(i)] = controlEngine_.param(static_cast<abd::synth::roland_s7xx::ParamId>(i));
    slot.fx = controlFx_;
    slot.presetIndex = controlPreset_;
    abd::plugin::copyFixedSynthName(slot.presetName.data(), slot.presetName.size(), controlEngine_.getCurrentPresetName());
    currentPresetName_ = slot.presetName;
    revOnAtomic_.store(controlFx_[5], std::memory_order_relaxed);
    revMixAtomic_.store(controlFx_[7], std::memory_order_relaxed);
    patchMailbox_.publishFromControl();
}

void Abdrs760PluginEngine::drainControlMidiMirrorLocked() const noexcept
{
    abd::plugin::SynthRawMidiChunk chunk {};
    while (controlMidiMirrorQueue_.pop(chunk))
    {
        if (chunk.size == 0u) continue;
        const std::uint8_t status = chunk.bytes[0] & 0xF0u;
        if (status == 0xB0u && chunk.size >= 3u)
        {
            const int cc = chunk.bytes[1] & 0x7Fu, val = chunk.bytes[2] & 0x7Fu;
            const float norm = static_cast<float>(val) / 127.0f;
            if (cc == 7) (void)controlEngine_.setParamByKey("patchLevel", static_cast<float>(val));
            else if (cc == 10) (void)controlEngine_.setParamByKey("patchPan", static_cast<float>(val - 64));
            else if (cc == 71) (void)controlEngine_.setParamByKey("resonance", static_cast<float>(val));
            else if (cc == 74) (void)controlEngine_.setParamByKey("cutoff", static_cast<float>(val));
            else if (cc == 91) controlFx_[7] = norm;
            else if (cc == 93) controlFx_[4] = norm;
        }
        else if (status == 0xC0u && chunk.size >= 2u)
        {
            const int prog = chunk.bytes[1] & 0x7Fu;
            if (prog >= 0 && prog < controlEngine_.getFactoryPresetCount())
            {
                controlPreset_ = prog;
                (void)controlEngine_.loadFactoryPreset(prog);
                abd::plugin::copyFixedSynthName(currentPresetName_.data(), currentPresetName_.size(), controlEngine_.getCurrentPresetName());
            }
        }
        else if (chunk.bytes[0] == 0xF0u && chunk.size >= 11u && chunk.bytes[1] == 0x41u && chunk.bytes[3] == 0x50u
                 && chunk.bytes[4] == 0x12u && validateRolandChecksum(chunk.bytes, chunk.size))
        {
            const std::uint8_t addrHi = chunk.bytes[5] & 0x7Fu;
            const std::uint8_t addrMid = chunk.bytes[6] & 0x7Fu;
            const std::uint8_t addrLo = chunk.bytes[7] & 0x7Fu;
            const std::uint8_t rawVal = chunk.bytes[8] & 0x7Fu;
            const float norm = static_cast<float>(rawVal) / 127.0f;
            if (addrHi == 0x00u && addrMid == 0x01u)
            {
                if (addrLo == 0x00u) (void)controlEngine_.setParamByKey("patchLevel", static_cast<float>(rawVal));
                else if (addrLo == 0x01u) (void)controlEngine_.setParamByKey("patchPan", static_cast<float>(rawVal - 64));
                else if (addrLo == 0x02u) (void)controlEngine_.setParamByKey("cutoff", static_cast<float>(rawVal));
                else if (addrLo == 0x03u) (void)controlEngine_.setParamByKey("resonance", static_cast<float>(rawVal));
                else if (addrLo == 0x04u) controlFx_[4] = norm;
                else if (addrLo == 0x05u) controlFx_[7] = norm;
            }
        }
    }
}

const char* Abdrs760PluginEngine::getCurrentPresetName() const noexcept { return currentPresetName_.data(); }

std::uint32_t Abdrs760PluginEngine::getTailSamples() const noexcept
{
    const float on = revOnAtomic_.load(std::memory_order_relaxed);
    const float mix = revMixAtomic_.load(std::memory_order_relaxed);
    return (on >= 0.5f && mix > 0.001f) ? static_cast<std::uint32_t>(sampleRate_ * 2.0) : 0u;
}

bool Abdrs760PluginEngine::loadFactoryPreset(int index) noexcept
{
    std::lock_guard<std::mutex> lk(controlMutex_);
    drainControlMidiMirrorLocked();
    const int count = controlEngine_.getFactoryPresetCount();
    if (count <= 0) return false;
    controlPreset_ = std::clamp(index, 0, count - 1);
    const bool ok = controlEngine_.loadFactoryPreset(controlPreset_);
    if (ok) publishSnapshotLocked();
    return ok;
}

bool Abdrs760PluginEngine::setParamByKey(std::string_view key, float value) noexcept
{
    if (!std::isfinite(value)) return false;
    std::lock_guard<std::mutex> lk(controlMutex_);
    drainControlMidiMirrorLocked();
    const int fxIdx = findFxIndex(key);
    const bool ok = (fxIdx >= 0) ? setFxValue(controlFx_, fxIdx, value) : controlEngine_.setParamByKey(key, value);
    if (ok) publishSnapshotLocked();
    return ok;
}

bool Abdrs760PluginEngine::getParamByKey(std::string_view key, float& outValue) const noexcept
{
    std::lock_guard<std::mutex> lk(controlMutex_);
    drainControlMidiMirrorLocked();
    const int fxIdx = findFxIndex(key);
    if (fxIdx >= 0) { outValue = controlFx_[static_cast<std::size_t>(fxIdx)]; return true; }
    return controlEngine_.getParamByKey(key, outValue);
}

std::string Abdrs760PluginEngine::serializeStateJson() const
{
    std::lock_guard<std::mutex> lk(controlMutex_);
    drainControlMidiMirrorLocked();
    std::string inner = controlEngine_.serializeStateJson();
    if (!inner.empty() && inner.back() == '}') inner.pop_back();
    std::ostringstream os;
    os.imbue(std::locale::classic());
    os << inner
       << ",\"abdrs760Fx\":[" << controlFx_[0] << ',' << controlFx_[1] << ',' << controlFx_[2] << ','
       << controlFx_[3] << ',' << controlFx_[4] << ',' << controlFx_[5] << ',' << controlFx_[6] << ',' << controlFx_[7] << "]}";
    return os.str();
}

bool Abdrs760PluginEngine::deserializeStateJson(std::string_view j)
{
    bool engineOk = false;
    {
        std::lock_guard<std::mutex> lk(controlMutex_);
        drainControlMidiMirrorLocked();
        bool hasParams = false;
        try
        {
            const auto v = choc::json::parse(j);
            hasParams = v.isObject() && v.hasObjectMember("params");
            if (v.isObject() && v.hasObjectMember("abdrs760Fx") && v["abdrs760Fx"].isArray())
            {
                const auto& a = v["abdrs760Fx"];
                auto numAt = [&](std::uint32_t i, float def) { return i < a.size() ? static_cast<float>(a[i].getWithDefault<double>(def)) : def; };
                for (std::uint32_t i = 0; i < 8u; ++i) (void)setFxValue(controlFx_, static_cast<int>(i), numAt(i, controlFx_[i]));
            }
        }
        catch (...) {}
        if (hasParams)
        {
            engineOk = controlEngine_.deserializeStateJson(j);
            if (engineOk) publishSnapshotLocked();
            return engineOk;
        }
    }
    const bool fallbackOk = abd::plugin::deserializeEngineStateJson(*this, j);
    if (fallbackOk) { std::lock_guard<std::mutex> lk(controlMutex_); publishSnapshotLocked(); }
    return fallbackOk;
}

const abd::engines::EngineControlInputDescriptor* Abdrs760PluginEngine::getControlInputDescriptors(std::size_t& n) const noexcept
{ return controlEngine_.getControlInputDescriptors(n); }
void Abdrs760PluginEngine::setControlInputs(const float*, std::size_t) noexcept {}
void Abdrs760PluginEngine::clearControlInputs() noexcept {}

void Abdrs760PluginEngine::setTransportContext(const abd::engines::EngineTransportContext& ctx) noexcept
{
    transportBpmAtomic_.store(ctx.bpm, std::memory_order_relaxed);
    transportMasterTuneAtomic_.store(ctx.masterTuneSemitones, std::memory_order_relaxed);
}

void Abdrs760PluginEngine::setParamByIndex(std::uint32_t i, float v) noexcept
{ if (i < kParamCount) (void)setParamByKey(ABDRS760::Registry::kParameters[i].id, v); }

float Abdrs760PluginEngine::getParamByIndex(std::uint32_t i) const noexcept
{ float v = 0.0f; return (i < kParamCount && getParamByKey(ABDRS760::Registry::kParameters[i].id, v)) ? v : 0.0f; }

} // namespace abd::s760::plugin

namespace abd::plugin
{
const PluginDescriptor& getPluginDescriptor()
{
    static const PluginDescriptor kDesc {
        "com.abdsynths.abdrs760", "ABDRS760", "ABD Synths", "https://github.com/ajabadia/ABDRS760", "0.1.0",
        "Roland S-760 / S-7xx Digital Sampler", 0x53373630u, 1024, 768, true, true, 0u
    };
    return kDesc;
}
std::unique_ptr<IPluginEngine> createPluginEngine() { return std::make_unique<abd::s760::plugin::Abdrs760PluginEngine>(); }
} // namespace abd::plugin
