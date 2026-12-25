#include "S760PluginAdapter.h"

#include "SynthCore/MiniJsonParser.h"
#include "SynthEngines/RolandS7xx/RolandS7xxBankLoader.h"
#if defined(ABDRS760_HAS_WORKSPACE_SEEDER)
#include "PluginWrapper/BanksWorkspaceSeeder.h"
#endif

#include <algorithm>
#include <filesystem>
#include <memory>
#include <vector>

namespace abd::s760::plugin
{
namespace
{
bool populateZonesFromManifest(
    const abd::rompler::RomplerBankIndex& idx,
    S760BankBundle& bundle) noexcept
{
    abd::synth::json::JsonValue root;
    abd::synth::json::Parser parser(idx.getManifestJson());
    if (!parser.parse(root) || !root.isObject()) return false;
    const auto* meta = root.find("rolandS7xx");
    if (!meta || !meta->isObject()) return false;

    const auto* partials = meta->find("partials");
    if (!partials || !partials->isArray()) return true;
    const auto& arr = partials->arrVal;
    for (std::size_t i = 0; i < arr.size() && i < static_cast<std::size_t>(abd::synth::roland_s7xx::kZoneCount); ++i)
    {
        const auto& p = arr[i];
        if (!p.isObject()) continue;
        auto& z = bundle.zones[i];
        z.lowNote = 0;
        z.highNote = 127;
        z.rootKey = 60;
        const auto* smt = p.find("smt");
        if (!smt || !smt->isArray()) continue;
        for (std::size_t l = 0; l < smt->arrVal.size() && l < static_cast<std::size_t>(abd::synth::roland_s7xx::kSmtLayers); ++l)
        {
            const auto& lobj = smt->arrVal[l];
            if (!lobj.isObject()) continue;
            auto& layer = z.smt[l];
            if (const auto* wid = lobj.find("waveId"); wid && wid->isString())
                layer.wave = idx.acquireWaveOnDemand(wid->strVal, bundle.pool);
            if (const auto* v = lobj.find("velLow"); v && v->isNumber()) layer.velLow = static_cast<int>(v->numVal);
            if (const auto* v = lobj.find("velHigh"); v && v->isNumber()) layer.velHigh = static_cast<int>(v->numVal);
            if (const auto* v = lobj.find("fadeLow"); v && v->isNumber()) layer.fadeLow = static_cast<int>(v->numVal);
            if (const auto* v = lobj.find("fadeHigh"); v && v->isNumber()) layer.fadeHigh = static_cast<int>(v->numVal);
            if (const auto* v = lobj.find("pan"); v && v->isNumber()) layer.pan = static_cast<float>(v->numVal) / 64.0f;
            if (const auto* v = lobj.find("level"); v && v->isNumber()) layer.level = static_cast<float>(v->numVal) / 127.0f;
        }
    }
    return true;
}

void populateDefaultZones(const abd::rompler::RomplerBankIndex& idx, S760BankBundle& bundle) noexcept
{
    const int total = std::min(idx.getWaveDescriptorCount(), abd::synth::roland_s7xx::kZoneCount);
    if (total <= 0) return;

    int mapped = 0;
    for (int i = 0; i < total; ++i)
    {
        const auto* desc = idx.getWaveDescriptor(i);
        if (!desc) continue;
        const auto h = idx.acquireWaveOnDemand(desc->id, bundle.pool);
        if (h == abd::rompler::kInvalidWaveHandle) continue;

        auto& z = bundle.zones[static_cast<std::size_t>(mapped)];
        z.lowNote = (mapped == 0) ? 0 : (36 + mapped);
        z.highNote = std::max(z.lowNote, (i == total - 1) ? 127 : (36 + mapped));
        z.rootKey = (total == 1) ? std::clamp(desc->rootKey, 0, 127) : (36 + mapped);
        z.fineCents = desc->fineTuneCents;
        z.loopStart = desc->loopStart;
        z.loopEnd = desc->loopEnd;
        z.loopEnable = desc->isLooping;
        z.smt[0] = { h, 1, 127, 0, 0, 0.0f, 1.0f };
        ++mapped;
    }
    if (mapped == 1)
    {
        bundle.zones[0].lowNote = 0;
        bundle.zones[0].highNote = 127;
        bundle.zones[0].rootKey = 60;
    }
    else if (mapped > 1)
    {
        auto& last = bundle.zones[static_cast<std::size_t>(mapped - 1)];
        last.lowNote = 36 + mapped - 1;
        last.highNote = 127;
        last.rootKey = 36 + mapped - 1;
    }
}

void applyZonesToControlEngine(
    const S760BankBundle& bundle,
    abd::rompler::RomplerWavePool& pool,
    abd::synth::roland_s7xx::RolandS7xxSoundEngine& engine) noexcept
{
    engine.attachWavePool(&pool);
    engine.releaseActiveWaves();
    std::vector<abd::rompler::WaveHandle> acquired;
    for (int i = 0; i < abd::synth::roland_s7xx::kZoneCount; ++i)
    {
        const auto& z = bundle.zones[static_cast<std::size_t>(i)];
        engine.setZoneRange(i, z.lowNote, z.highNote, z.rootKey);
        engine.setZoneShape(i, z.fineCents, z.loopStart, z.loopEnd, z.loopEnable);
        for (int l = 0; l < abd::synth::roland_s7xx::kSmtLayers; ++l)
        {
            (void)engine.setZoneSmtLayer(i, l, z.smt[static_cast<std::size_t>(l)]);
            if (z.smt[static_cast<std::size_t>(l)].wave != abd::rompler::kInvalidWaveHandle)
                acquired.push_back(z.smt[static_cast<std::size_t>(l)].wave);
        }
    }
    if (!acquired.empty()) engine.adoptWaveHandles(std::move(acquired));
}
} // namespace

bool Abdrs760PluginEngine::commitLoadedBank(abd::rompler::RomplerBankIndex&& nextIdx, bool append)
{
    auto nextBundle = std::make_unique<S760BankBundle>();
    const std::size_t loaded = nextIdx.preloadAllWaves(nextBundle->pool);
    if (loaded == 0u) return false;

    std::lock_guard<std::mutex> lk(controlMutex_);
    if (!append) bankIndex_ = std::move(nextIdx);
    const std::size_t total = (append ? mountedWaveCount_.load(std::memory_order_relaxed) : 0u) + loaded;
    const bool hasS7xxBlock = abd::synth::roland_s7xx::RolandS7xxBankLoader::hasBlock(bankIndex_);
    if (hasS7xxBlock && populateZonesFromManifest(bankIndex_, *nextBundle))
        (void)abd::synth::roland_s7xx::RolandS7xxBankLoader::load(bankIndex_, nextBundle->pool, controlEngine_);
    else
    {
        populateDefaultZones(bankIndex_, *nextBundle);
        applyZonesToControlEngine(*nextBundle, nextBundle->pool, controlEngine_);
    }

    mountedWaveCount_.store(total, std::memory_order_relaxed);
    bankMounted_.store(true, std::memory_order_relaxed);
    bankSlot_.publishFromControl(std::move(nextBundle), total);
    publishSnapshotLocked();
    return true;
}

bool Abdrs760PluginEngine::mountBankFromFile(const std::string& filePath, const std::string& bankId, bool append)
{
    if (filePath.empty() || filePath.find('\0') != std::string::npos) return false;
    std::error_code ec;
    const auto canonical = std::filesystem::weakly_canonical(std::filesystem::path(filePath), ec);
    if (ec || canonical.extension() != ".abdbank" || !std::filesystem::is_regular_file(canonical, ec)) return false;
    abd::rompler::RomplerBankIndex nextIdx;
    if (!nextIdx.indexFromFilePath(canonical.string(), bankId)) return false;
    return commitLoadedBank(std::move(nextIdx), append);
}

bool Abdrs760PluginEngine::mountBankFromMemory(const void* data, std::size_t sizeBytes, const std::string& bankId, bool append)
{
    if (!data || sizeBytes < 22u) return false;
    abd::rompler::RomplerBankIndex nextIdx;
    if (!nextIdx.indexFromMemory(data, sizeBytes, bankId)) return false;
    return commitLoadedBank(std::move(nextIdx), append);
}

bool Abdrs760PluginEngine::bootstrapWorkspaceAndMountBank()
{
#if defined(ABDRS760_HAS_WORKSPACE_SEEDER)
    std::vector<abd::plugin::FactoryBankSeed> seeds;
    const auto res = abd::plugin::ensureModelWorkspace("ABDRS760", seeds);
    return res.configured;
#else
    return false;
#endif
}

void Abdrs760PluginEngine::seedFallbackWavePools()
{
    auto makeSawAsset = []() {
        abd::rompler::WaveAsset asset {};
        asset.bankId = "s760_fallback";
        asset.waveId = "init_saw";
        asset.name = "Init Saw";
        asset.isLooping = true;
        asset.rootKey = 60;
        asset.sampleRate = 180.0 * 261.6255653;
        asset.loopStart = 0;
        asset.loopEnd = 180;
        asset.sampleDataL.resize(180);
        constexpr double kTwoPi = 6.28318530717958647692;
        for (int i = 0; i < 180; ++i)
        {
            const double ph = static_cast<double>(i) / 180.0;
            double s = 0.0;
            for (int h = 1; h <= 8; ++h) s += std::sin(kTwoPi * static_cast<double>(h) * ph) / static_cast<double>(h);
            asset.sampleDataL[static_cast<std::size_t>(i)] = static_cast<float>(0.45 * s);
        }
        asset.peakAmplitude = 0.85f;
        return asset;
    };
    const auto seedEngine = [&](abd::rompler::RomplerWavePool& pool, abd::synth::roland_s7xx::RolandS7xxSoundEngine& eng) {
        const auto h = pool.registerOrAcquire(makeSawAsset());
        if (h == abd::rompler::kInvalidWaveHandle) return;
        eng.setZoneRange(0, 0, 127, 60);
        eng.setZoneShape(0, 0.0f, 0, 180, true);
        (void)eng.setZoneSmtLayer(0, 0, { h, 1, 127, 0, 0, 0.0f, 1.0f });
        eng.adoptWaveHandles({ h });
    };
    seedEngine(controlFallbackWavePool_, controlEngine_);
    seedEngine(audioFallbackWavePool_, audioEngine_);
}

} // namespace abd::s760::plugin
