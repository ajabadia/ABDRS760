#include "S760PluginAdapter.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#if defined(_M_X64) || defined(__x86_64__) || defined(_M_IX86) || defined(__i386__)
#include <xmmintrin.h>
#include <pmmintrin.h>
#endif

namespace abd::s760::plugin
{

namespace {
struct ScopedDenormalsOff {
    ScopedDenormalsOff() noexcept {
#if defined(_M_X64) || defined(__x86_64__) || defined(_M_IX86) || defined(__i386__)
        prev_ = _mm_getcsr();
        _mm_setcsr(prev_ | 0x8040u);
#endif
    }
    ~ScopedDenormalsOff() noexcept {
#if defined(_M_X64) || defined(__x86_64__) || defined(_M_IX86) || defined(__i386__)
        _mm_setcsr(prev_);
#endif
    }
#if defined(_M_X64) || defined(__x86_64__) || defined(_M_IX86) || defined(__i386__)
    unsigned int prev_ { 0u };
#endif
};

bool validateRolandChecksum(const std::uint8_t* data, std::size_t size) noexcept {
    if (!data || size < 10u || data[0] != 0xF0u || data[size - 1u] != 0xF7u) return false;
    std::uint32_t sum = 0u;
    for (std::size_t i = 5u; i + 2u < size; ++i) sum += (data[i] & 0x7Fu);
    const std::uint8_t expected = static_cast<std::uint8_t>((128u - (sum & 0x7Fu)) & 0x7Fu);
    return (data[size - 2u] & 0x7Fu) == expected;
}
} // namespace

void Abdrs760PluginEngine::noteOn(int m, float v, float a) noexcept { (void)uiQueue_.push({ UiCommand::Type::NoteOn, std::clamp(m, 0, 127), std::clamp(v, 0.0f, 1.0f), a }); }
void Abdrs760PluginEngine::noteOff(int m) noexcept { (void)uiQueue_.push({ UiCommand::Type::NoteOff, std::clamp(m, 0, 127), 0.0f, 0.0f }); }
void Abdrs760PluginEngine::allNotesOff() noexcept { (void)uiQueue_.push({ UiCommand::Type::AllNotesOff, 0, 0.0f, 0.0f }); }
void Abdrs760PluginEngine::setSustainPedal(bool d) noexcept { (void)uiQueue_.push({ UiCommand::Type::Sustain, d ? 1 : 0, 0.0f, 0.0f }); }

void Abdrs760PluginEngine::drainUiQueueLocked() noexcept
{
    UiCommand cmd {};
    while (uiQueue_.pop(cmd))
    {
        if (cmd.type == UiCommand::Type::NoteOn) engine_.noteOn(cmd.a, cmd.b, cmd.c);
        else if (cmd.type == UiCommand::Type::NoteOff) engine_.noteOff(cmd.a);
        else if (cmd.type == UiCommand::Type::AllNotesOff) engine_.allNotesOff();
        else if (cmd.type == UiCommand::Type::Sustain) engine_.setSustainPedal(cmd.a != 0);
        else if (cmd.type == UiCommand::Type::LoadPreset) (void)loadFactoryPresetLocked(cmd.a);
        else if (cmd.type == UiCommand::Type::PitchBend) { liveTransport_.pitchBendSemitones = cmd.b; engine_.setTransportContext(liveTransport_); }
        else if (cmd.type == UiCommand::Type::ModWheel) { liveTransport_.modWheel01 = cmd.b; engine_.setTransportContext(liveTransport_); }
    }
}

void Abdrs760PluginEngine::applyPendingProgramChangeLocked() noexcept
{
    const int p = pendingProgramChange_.exchange(-1, std::memory_order_relaxed);
    if (p >= 0 && p < getFactoryPresetCount()) (void)loadFactoryPresetLocked(p);
}

void Abdrs760PluginEngine::handleRawMidi(const std::uint8_t* data, std::size_t size) noexcept
{
    if (!data || size == 0) return;
    const std::uint8_t status = data[0] & 0xF0u;
    std::unique_lock<std::mutex> lk(engineMutex_, std::try_to_lock);
    if (!lk.owns_lock())
    {
        if (status == 0x90u && size >= 3)
        {
            const int n = data[1] & 0x7Fu, v = data[2] & 0x7Fu;
            if (v > 0) (void)uiQueue_.push({ UiCommand::Type::NoteOn, n, static_cast<float>(v) / 127.0f, 0.0f });
            else (void)uiQueue_.push({ UiCommand::Type::NoteOff, n, 0.0f, 0.0f });
        }
        else if (status == 0x80u && size >= 2) (void)uiQueue_.push({ UiCommand::Type::NoteOff, static_cast<int>(data[1] & 0x7Fu), 0.0f, 0.0f });
        else if (status == 0xC0u && size >= 2)
        {
            const int prog = data[1] & 0x7Fu;
            if (prog < getFactoryPresetCount()) pendingProgramChange_.store(prog, std::memory_order_relaxed);
        }
        return;
    }

    if (status == 0x90u && size >= 3)
    {
        const int n = data[1] & 0x7Fu, v = data[2] & 0x7Fu;
        if (v > 0) engine_.noteOn(n, static_cast<float>(v) / 127.0f, 0.0f);
        else engine_.noteOff(n);
    }
    else if (status == 0x80u && size >= 2) engine_.noteOff(static_cast<int>(data[1] & 0x7Fu));
    else if (status == 0xB0u && size >= 3)
    {
        const int cc = data[1] & 0x7Fu, val = data[2] & 0x7Fu;
        const float norm = static_cast<float>(val) / 127.0f;
        if (cc == 1) { liveTransport_.modWheel01 = norm; engine_.setTransportContext(liveTransport_); }
        else if (cc == 7) (void)engine_.setParamByKey("patchLevel", static_cast<float>(val));
        else if (cc == 10) (void)engine_.setParamByKey("patchPan", static_cast<float>(val - 64));
        else if (cc == 64) engine_.setSustainPedal(val >= 64);
        else if (cc == 71) (void)engine_.setParamByKey("resonance", static_cast<float>(val));
        else if (cc == 74) (void)engine_.setParamByKey("cutoff", static_cast<float>(val));
        else if (cc == 91) { fxRevMix_ = norm; applyFxParamsLocked(); }
        else if (cc == 93) { fxChorusMix_ = norm; applyFxParamsLocked(); }
        else if (cc == 120 || cc == 123) engine_.allNotesOff();
    }
    else if (status == 0xE0u && size >= 3)
    {
        const int raw14 = (data[1] & 0x7Fu) | ((data[2] & 0x7Fu) << 7);
        liveTransport_.pitchBendSemitones = (static_cast<float>(raw14 - 8192) / 8192.0f) * 2.0f;
        engine_.setTransportContext(liveTransport_);
    }
    else if (status == 0xC0u && size >= 2)
    {
        const int prog = data[1] & 0x7Fu;
        if (prog < getFactoryPresetCount())
        {
#if defined(__EMSCRIPTEN__)
            (void)loadFactoryPresetLocked(prog);
#else
            pendingProgramChange_.store(prog, std::memory_order_relaxed);
#endif
        }
    }
    else if (data[0] == 0xF0u && size >= 11u && data[1] == 0x41u && data[3] == 0x50u && data[4] == 0x12u && validateRolandChecksum(data, size))
    {
        const std::uint8_t addrHi = data[5] & 0x7Fu, addrMid = data[6] & 0x7Fu, addrLo = data[7] & 0x7Fu;
        const std::uint8_t rawVal = data[8] & 0x7Fu;
        const float norm = static_cast<float>(rawVal) / 127.0f;
        if (addrHi == 0x00u && addrMid == 0x01u)
        {
            if (addrLo == 0x00u) (void)engine_.setParamByKey("patchLevel", static_cast<float>(rawVal));
            else if (addrLo == 0x01u) (void)engine_.setParamByKey("patchPan", static_cast<float>(rawVal - 64));
            else if (addrLo == 0x02u) (void)engine_.setParamByKey("cutoff", static_cast<float>(rawVal));
            else if (addrLo == 0x03u) (void)engine_.setParamByKey("resonance", static_cast<float>(rawVal));
            else if (addrLo == 0x04u) { fxChorusMix_ = norm; applyFxParamsLocked(); }
            else if (addrLo == 0x05u) { fxRevMix_ = norm; applyFxParamsLocked(); }
        }
    }
}

bool Abdrs760PluginEngine::renderBlock(float* outL, float* outR, int numSamples) noexcept
{
    if (!outL || !outR || numSamples <= 0) return false;
    ScopedDenormalsOff denormGuard;
    std::memset(outL, 0, sizeof(float) * static_cast<std::size_t>(numSamples));
    std::memset(outR, 0, sizeof(float) * static_cast<std::size_t>(numSamples));
    std::unique_lock<std::mutex> lk(engineMutex_, std::try_to_lock);
    if (!lk.owns_lock()) return false;

    drainUiQueueLocked();
    const bool active = engine_.renderBlock(outL, outR, numSamples);
    const float zeros[64] {};
    const bool chorusOn = fxChorusOn_ >= 0.5f && fxChorusMix_ > 0.001f;
    const bool revOn = fxRevOn_ >= 0.5f && fxRevMix_ > 0.001f;
    float tmpL[64], tmpR[64];
    for (int off = 0; off < numSamples; off += 64)
    {
        const int n = std::min(64, numSamples - off);
        chorus_.process(chorusOn ? (outL + off) : zeros, chorusOn ? (outR + off) : zeros, tmpL, tmpR, n);
        if (chorusOn)
            for (int i = 0; i < n; ++i) { outL[off + i] += tmpL[i]; outR[off + i] += tmpR[i]; }
    }
    for (int off = 0; off < numSamples; off += 64)
    {
        const int n = std::min(64, numSamples - off);
        reverb_.process(revOn ? (outL + off) : zeros, revOn ? (outR + off) : zeros, tmpL, tmpR, n);
        if (revOn)
            for (int i = 0; i < n; ++i) { outL[off + i] += tmpL[i]; outR[off + i] += tmpR[i]; }
    }
    if (probe_.isEnabled())
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float s = probe_.nextSample();
            outL[i] += s;
            outR[i] += s;
        }
    }
    float pL = 0.0f, pR = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        float l = std::isfinite(outL[i]) ? std::clamp(outL[i], -4.0f, 4.0f) : 0.0f;
        float r = std::isfinite(outR[i]) ? std::clamp(outR[i], -4.0f, 4.0f) : 0.0f;
        if (std::fabs(l) < 1.0e-18f) l = 0.0f;
        if (std::fabs(r) < 1.0e-18f) r = 0.0f;
        outL[i] = l; outR[i] = r;
        pL = std::max(pL, std::fabs(l)); pR = std::max(pR, std::fabs(r));
    }
    activeVoices_.store(engine_.getActiveVoiceCount(), std::memory_order_relaxed);
    peakL_.store(pL, std::memory_order_relaxed); peakR_.store(pR, std::memory_order_relaxed);
    return active || probe_.isEnabled() || pL > 1e-6f || pR > 1e-6f;
}

} // namespace abd::s760::plugin
