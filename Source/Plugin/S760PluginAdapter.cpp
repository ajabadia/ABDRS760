#include "S760PluginAdapter.h"

#include <choc/text/choc_JSON.h>

#include <algorithm>
#include <cmath>
#include <locale>
#include <sstream>

namespace abd::s760::plugin
{

Abdrs760PluginEngine::Abdrs760PluginEngine()
{
    for (std::size_t i = 0; i < kParamCount; ++i)
    {
        const auto& s = ABDRS760::Registry::kParameters[i];
        std::uint32_t f = abd::plugin::kParamAutomatable;
        if (s.valueType == 3u) f |= abd::plugin::kParamBoolean; else if (s.isDiscrete) f |= abd::plugin::kParamStepped;
        descriptors_[i] = { s.index, s.id, s.name, s.group, s.minValue, s.maxValue, s.defaultValue, f };
    }
    engine_.attachWavePool(&wavePool_);
    (void)engine_.loadFactoryPreset(0);
    applyFxParamsLocked();
}

void Abdrs760PluginEngine::prepare(double sampleRate, int maxBlockSize) noexcept
{
    std::lock_guard<std::mutex> lk(engineMutex_);
    sampleRate_ = sampleRate > 8000.0 ? sampleRate : 48000.0;
    engine_.prepare(sampleRate_, maxBlockSize > 0 ? maxBlockSize : 512);
    chorus_.prepare(sampleRate_);
    reverb_.prepare(sampleRate_);
    probe_.prepare(sampleRate_);
    applyFxParamsLocked();
}

void Abdrs760PluginEngine::reset() noexcept
{
    std::lock_guard<std::mutex> lk(engineMutex_);
    engine_.reset();
    chorus_.reset();
    reverb_.reset();
    probe_.reset();
}

void Abdrs760PluginEngine::applyFxParamsLocked() noexcept
{
    chorus_.setParameters(static_cast<int>(std::clamp(fxChorusMode_, 0.0f, 7.0f)), fxChorusRate_, fxChorusDepth_, 0.25f, fxChorusOn_ >= 0.5f ? fxChorusMix_ : 0.0f);
    reverb_.setParameters(static_cast<int>(std::clamp(fxRevProg_, 0.0f, 7.0f)), 0.72f, fxRevOn_ >= 0.5f ? std::clamp(fxRevMix_, 0.0f, 1.0f) : 0.0f);
}

std::uint32_t Abdrs760PluginEngine::getTailSamples() const noexcept
{
    return (fxRevOn_ >= 0.5f && fxRevMix_ > 0.001f) ? static_cast<std::uint32_t>(sampleRate_ * 2.0) : 0u;
}

bool Abdrs760PluginEngine::loadFactoryPresetLocked(int index) noexcept
{
    const int count = engine_.getFactoryPresetCount();
    if (count <= 0) return false;
    currentPreset_ = std::clamp(index, 0, count - 1);
    return engine_.loadFactoryPreset(currentPreset_);
}

bool Abdrs760PluginEngine::loadFactoryPreset(int index) noexcept
{
    std::lock_guard<std::mutex> lk(engineMutex_);
    return loadFactoryPresetLocked(index);
}

bool Abdrs760PluginEngine::setParamByKey(std::string_view key, float value) noexcept
{
    if (!std::isfinite(value)) return false;
    std::lock_guard<std::mutex> lk(engineMutex_);
    if (key == "chorus.enabled") { fxChorusOn_ = value >= 0.5f ? 1.0f : 0.0f; applyFxParamsLocked(); return true; }
    if (key == "chorus.mode")    { fxChorusMode_ = std::clamp(value, 0.0f, 7.0f); applyFxParamsLocked(); return true; }
    if (key == "chorus.rate")    { fxChorusRate_ = std::clamp(value, 0.0f, 1.0f); applyFxParamsLocked(); return true; }
    if (key == "chorus.depth")   { fxChorusDepth_ = std::clamp(value, 0.0f, 1.0f); applyFxParamsLocked(); return true; }
    if (key == "chorus.mix")     { fxChorusMix_ = std::clamp(value, 0.0f, 1.0f); applyFxParamsLocked(); return true; }
    if (key == "reverb.enabled") { fxRevOn_ = value >= 0.5f ? 1.0f : 0.0f; applyFxParamsLocked(); return true; }
    if (key == "reverb.program") { fxRevProg_ = std::clamp(value, 0.0f, 7.0f); applyFxParamsLocked(); return true; }
    if (key == "reverb.mix")     { fxRevMix_ = std::clamp(value, 0.0f, 1.0f); applyFxParamsLocked(); return true; }
    return engine_.setParamByKey(key, value);
}

bool Abdrs760PluginEngine::getParamByKey(std::string_view key, float& outValue) const noexcept
{
    std::lock_guard<std::mutex> lk(engineMutex_);
    if (key == "chorus.enabled") { outValue = fxChorusOn_; return true; }
    if (key == "chorus.mode")    { outValue = fxChorusMode_; return true; }
    if (key == "chorus.rate")    { outValue = fxChorusRate_; return true; }
    if (key == "chorus.depth")   { outValue = fxChorusDepth_; return true; }
    if (key == "chorus.mix")     { outValue = fxChorusMix_; return true; }
    if (key == "reverb.enabled") { outValue = fxRevOn_; return true; }
    if (key == "reverb.program") { outValue = fxRevProg_; return true; }
    if (key == "reverb.mix")     { outValue = fxRevMix_; return true; }
    return engine_.getParamByKey(key, outValue);
}

std::string Abdrs760PluginEngine::serializeStateJson() const
{
    std::lock_guard<std::mutex> lk(engineMutex_);
    std::string inner = engine_.serializeStateJson();
    if (!inner.empty() && inner.back() == '}') inner.pop_back();
    std::ostringstream os;
    os.imbue(std::locale::classic());
    os << inner
       << ",\"abdrs760Fx\":[" << fxChorusOn_ << ',' << fxChorusMode_ << ',' << fxChorusRate_ << ','
       << fxChorusDepth_ << ',' << fxChorusMix_ << ',' << fxRevOn_ << ',' << fxRevProg_ << ',' << fxRevMix_ << "]}";
    return os.str();
}

bool Abdrs760PluginEngine::deserializeStateJson(std::string_view j)
{
    std::lock_guard<std::mutex> lk(engineMutex_);
    try
    {
        const auto v = choc::json::parse(j);
        if (v.isObject() && v.hasObjectMember("abdrs760Fx") && v["abdrs760Fx"].isArray())
        {
            const auto& a = v["abdrs760Fx"];
            auto numAt = [&](std::uint32_t i, float def) { return i < a.size() ? static_cast<float>(a[i].getWithDefault<double>(def)) : def; };
            fxChorusOn_ = numAt(0, fxChorusOn_); fxChorusMode_ = numAt(1, fxChorusMode_);
            fxChorusRate_ = numAt(2, fxChorusRate_); fxChorusDepth_ = numAt(3, fxChorusDepth_);
            fxChorusMix_ = numAt(4, fxChorusMix_); fxRevOn_ = numAt(5, fxRevOn_);
            fxRevProg_ = numAt(6, fxRevProg_); fxRevMix_ = numAt(7, fxRevMix_);
            applyFxParamsLocked();
        }
    }
    catch (...) {}
    return engine_.deserializeStateJson(j);
}

const abd::engines::EngineControlInputDescriptor* Abdrs760PluginEngine::getControlInputDescriptors(std::size_t& n) const noexcept { return engine_.getControlInputDescriptors(n); }
void Abdrs760PluginEngine::setControlInputs(const float* v, std::size_t n) noexcept { std::lock_guard<std::mutex> lk(engineMutex_); engine_.setControlInputs(v, n); }
void Abdrs760PluginEngine::clearControlInputs() noexcept { std::lock_guard<std::mutex> lk(engineMutex_); engine_.clearControlInputs(); }
void Abdrs760PluginEngine::setTransportContext(const abd::engines::EngineTransportContext& ctx) noexcept
{
    std::lock_guard<std::mutex> lk(engineMutex_);
    auto eff = ctx;
    if (std::abs(ctx.pitchBendSemitones) < 1e-4f && std::abs(liveTransport_.pitchBendSemitones) > 1e-4f) eff.pitchBendSemitones = liveTransport_.pitchBendSemitones;
    engine_.setTransportContext(eff);
}
void Abdrs760PluginEngine::setParamByIndex(std::uint32_t i, float v) noexcept { if (i < kParamCount) (void)setParamByKey(ABDRS760::Registry::kParameters[i].id, v); }
float Abdrs760PluginEngine::getParamByIndex(std::uint32_t i) const noexcept { float v = 0.0f; return (i < kParamCount && getParamByKey(ABDRS760::Registry::kParameters[i].id, v)) ? v : 0.0f; }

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
