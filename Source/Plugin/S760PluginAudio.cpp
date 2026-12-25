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
namespace
{
struct ScopedDenormalsOff
{
    ScopedDenormalsOff() noexcept
    {
#if defined(_M_X64) || defined(__x86_64__) || defined(_M_IX86) || defined(__i386__)
        prev_ = _mm_getcsr();
        _mm_setcsr(prev_ | 0x8040u);
#endif
    }
    ~ScopedDenormalsOff() noexcept
    {
#if defined(_M_X64) || defined(__x86_64__) || defined(_M_IX86) || defined(__i386__)
        _mm_setcsr(prev_);
#endif
    }
#if defined(_M_X64) || defined(__x86_64__) || defined(_M_IX86) || defined(__i386__)
    unsigned int prev_ { 0u };
#endif
};
} // namespace

void Abdrs760PluginEngine::applyFxAudio(const std::array<float, 8>& fx) noexcept
{
    audioFx_ = fx;
    chorus_.setParameters(static_cast<int>(std::clamp(fx[1], 0.0f, 7.0f)), fx[2], fx[3], 0.25f, fx[0] >= 0.5f ? fx[4] : 0.0f);
    reverb_.setParameters(static_cast<int>(std::clamp(fx[6], 0.0f, 7.0f)), 0.72f, fx[5] >= 0.5f ? std::clamp(fx[7], 0.0f, 1.0f) : 0.0f);
}

void Abdrs760PluginEngine::processMidiChunkAudio(const abd::plugin::SynthRawMidiChunk& chunk) noexcept
{
    if (chunk.size == 0u) return;
    const std::uint8_t status = chunk.bytes[0] & 0xF0u;
    if (status == 0x90u && chunk.size >= 3u)
    {
        const int n = chunk.bytes[1] & 0x7Fu, v = chunk.bytes[2] & 0x7Fu;
        if (v > 0) audioEngine_.noteOn(n, static_cast<float>(v) / 127.0f, 0.0f);
        else audioEngine_.noteOff(n);
    }
    else if (status == 0x80u && chunk.size >= 2u) audioEngine_.noteOff(chunk.bytes[1] & 0x7Fu);
    else if (status == 0xB0u && chunk.size >= 3u)
    {
        const int cc = chunk.bytes[1] & 0x7Fu, val = chunk.bytes[2] & 0x7Fu;
        const float norm = static_cast<float>(val) / 127.0f;
        if (cc == 1) { audioTransport_.modWheel01 = norm; audioEngine_.setTransportContext(audioTransport_); }
        else if (cc == 7) (void)audioEngine_.setParamByKey("patchLevel", static_cast<float>(val));
        else if (cc == 10) (void)audioEngine_.setParamByKey("patchPan", static_cast<float>(val - 64));
        else if (cc == 64) audioEngine_.setSustainPedal(val >= 64);
        else if (cc == 71) (void)audioEngine_.setParamByKey("resonance", static_cast<float>(val));
        else if (cc == 74) (void)audioEngine_.setParamByKey("cutoff", static_cast<float>(val));
        else if (cc == 91) { audioFx_[7] = norm; applyFxAudio(audioFx_); }
        else if (cc == 93) { audioFx_[4] = norm; applyFxAudio(audioFx_); }
        else if (cc == 120 || cc == 123) audioEngine_.allNotesOff();
    }
    else if (status == 0xE0u && chunk.size >= 3u)
    {
        const int raw14 = (chunk.bytes[1] & 0x7Fu) | ((chunk.bytes[2] & 0x7Fu) << 7);
        audioTransport_.pitchBendSemitones = (static_cast<float>(raw14 - 8192) / 8192.0f) * 2.0f;
        audioEngine_.setTransportContext(audioTransport_);
    }
    else if (status == 0xC0u && chunk.size >= 2u)
    {
        const int prog = chunk.bytes[1] & 0x7Fu;
        if (prog >= 0 && prog < factoryPresetCacheCount_)
        {
            const auto& cached = factoryParamCache_[static_cast<std::size_t>(prog)];
            for (int p = 0; p < abd::synth::roland_s7xx::kParamCount; ++p)
                (void)audioEngine_.setParamByKey(abd::synth::roland_s7xx::kParamInfo[p].key, cached[static_cast<std::size_t>(p)]);
            audioEngine_.setCurrentPresetName(factoryPresetNames_[static_cast<std::size_t>(prog)].data());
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
            if (addrLo == 0x00u) (void)audioEngine_.setParamByKey("patchLevel", static_cast<float>(rawVal));
            else if (addrLo == 0x01u) (void)audioEngine_.setParamByKey("patchPan", static_cast<float>(rawVal - 64));
            else if (addrLo == 0x02u) (void)audioEngine_.setParamByKey("cutoff", static_cast<float>(rawVal));
            else if (addrLo == 0x03u) (void)audioEngine_.setParamByKey("resonance", static_cast<float>(rawVal));
            else if (addrLo == 0x04u) { audioFx_[4] = norm; applyFxAudio(audioFx_); }
            else if (addrLo == 0x05u) { audioFx_[7] = norm; applyFxAudio(audioFx_); }
        }
    }
}

void Abdrs760PluginEngine::drainAudioQueues() noexcept
{
    if (auto* bundle = bankSlot_.tryAcquireForAudio())
    {
        audioEngine_.allNotesOff();
        audioEngine_.attachWavePool(&bundle->pool);
        for (int i = 0; i < abd::synth::roland_s7xx::kZoneCount; ++i)
        {
            const auto& z = bundle->zones[static_cast<std::size_t>(i)];
            audioEngine_.setZoneRange(i, z.lowNote, z.highNote, z.rootKey);
            audioEngine_.setZoneShape(i, z.fineCents, z.loopStart, z.loopEnd, z.loopEnable);
            for (int l = 0; l < abd::synth::roland_s7xx::kSmtLayers; ++l)
                (void)audioEngine_.setZoneSmtLayer(i, l, z.smt[static_cast<std::size_t>(l)]);
        }
    }

    S760PatchSnapshot snap {};
    if (patchMailbox_.tryConsumeForAudio(snap))
    {
        for (int i = 0; i < abd::synth::roland_s7xx::kParamCount; ++i)
            (void)audioEngine_.setParamByKey(abd::synth::roland_s7xx::kParamInfo[i].key, snap.params[static_cast<std::size_t>(i)]);
        audioEngine_.setCurrentPresetName(snap.presetName.data());
        applyFxAudio(snap.fx);
    }

    audioTransport_.bpm = transportBpmAtomic_.load(std::memory_order_relaxed);
    audioTransport_.masterTuneSemitones = transportMasterTuneAtomic_.load(std::memory_order_relaxed);
    audioEngine_.setTransportContext(audioTransport_);

    abd::plugin::SynthUiCommand cmd {};
    while (uiQueue_.pop(cmd))
    {
        switch (cmd.type)
        {
            case abd::plugin::SynthUiCommand::Type::NoteOn: audioEngine_.noteOn(cmd.a, cmd.b, cmd.c); break;
            case abd::plugin::SynthUiCommand::Type::NoteOff: audioEngine_.noteOff(cmd.a); break;
            case abd::plugin::SynthUiCommand::Type::AllNotesOff: audioEngine_.allNotesOff(); break;
            case abd::plugin::SynthUiCommand::Type::Sustain: audioEngine_.setSustainPedal(cmd.a != 0); break;
            case abd::plugin::SynthUiCommand::Type::PitchBend:
                audioTransport_.pitchBendSemitones = cmd.b; audioEngine_.setTransportContext(audioTransport_); break;
            case abd::plugin::SynthUiCommand::Type::ModWheel:
                audioTransport_.modWheel01 = std::clamp(cmd.b, 0.0f, 1.0f); audioEngine_.setTransportContext(audioTransport_); break;
            default: break;
        }
    }

    abd::plugin::SynthRawMidiChunk chunk {};
    while (audioMidiQueue_.pop(chunk)) processMidiChunkAudio(chunk);
}

void Abdrs760PluginEngine::noteOn(int m, float v, float a) noexcept
{ (void)uiQueue_.push({ abd::plugin::SynthUiCommand::Type::NoteOn, std::clamp(m, 0, 127), std::clamp(v, 0.0f, 1.0f), a }); }

void Abdrs760PluginEngine::noteOff(int m) noexcept
{ (void)uiQueue_.push({ abd::plugin::SynthUiCommand::Type::NoteOff, std::clamp(m, 0, 127), 0.0f, 0.0f }); }

void Abdrs760PluginEngine::allNotesOff() noexcept
{ (void)uiQueue_.push({ abd::plugin::SynthUiCommand::Type::AllNotesOff, 0, 0.0f, 0.0f }); }

void Abdrs760PluginEngine::setSustainPedal(bool d) noexcept
{ (void)uiQueue_.push({ abd::plugin::SynthUiCommand::Type::Sustain, d ? 1 : 0, 0.0f, 0.0f }); }

void Abdrs760PluginEngine::handleRawMidi(const std::uint8_t* data, std::size_t size) noexcept
{
    if (!data || size == 0u) return;
    abd::plugin::SynthRawMidiChunk chunk {};
    const std::size_t copyLen = std::min(size, sizeof(chunk.bytes));
    std::memcpy(chunk.bytes, data, copyLen);
    chunk.size = static_cast<std::uint16_t>(copyLen);
    (void)audioMidiQueue_.push(chunk);
    (void)controlMidiMirrorQueue_.push(chunk);
}

bool Abdrs760PluginEngine::renderBlock(float* outL, float* outR, int numSamples) noexcept
{
    if (!outL || !outR || numSamples <= 0) return false;
    ScopedDenormalsOff denormGuard;
    std::memset(outL, 0, sizeof(float) * static_cast<std::size_t>(numSamples));
    std::memset(outR, 0, sizeof(float) * static_cast<std::size_t>(numSamples));
    drainAudioQueues();

    const bool active = audioEngine_.renderBlock(outL, outR, numSamples);
    const float zeros[64] {};
    const bool chorusOn = audioFx_[0] >= 0.5f && audioFx_[4] > 0.001f;
    const bool revOn = audioFx_[5] >= 0.5f && audioFx_[7] > 0.001f;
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
    return telemetry_.processOutputAndCapture(outL, outR, numSamples, probe_, audioEngine_.getActiveVoiceCount(), active);
}

void Abdrs760PluginEngine::processBlockBypassed(float* outL, float* outR, int numSamples) noexcept
{
    if (!outL || numSamples <= 0) return;
    float* right = outR ? outR : outL;
    drainAudioQueues();
    audioEngine_.allNotesOff();
    (void)audioEngine_.renderBlock(outL, right, numSamples);
    telemetry_.clearOnBypass(outL, right, numSamples);
}

} // namespace abd::s760::plugin
