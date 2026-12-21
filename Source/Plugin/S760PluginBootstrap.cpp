#include "S760PluginAdapter.h"

#include "SynthEngines/RolandS7xx/RolandS7xxBankLoader.h"
#if defined(ABDRS760_HAS_WORKSPACE_SEEDER)
#include "PluginWrapper/BanksWorkspaceSeeder.h"
#endif

#include <algorithm>
#include <filesystem>
#include <vector>

namespace abd::s760::plugin
{
namespace
{
void mapBankZonesLocked(
    const abd::rompler::RomplerBankIndex& idx,
    abd::rompler::RomplerWavePool& pool,
    abd::synth::roland_s7xx::RolandS7xxSoundEngine& engine) noexcept
{
    if (abd::synth::roland_s7xx::RolandS7xxBankLoader::hasBlock(idx))
    {
        if (abd::synth::roland_s7xx::RolandS7xxBankLoader::load(idx, pool, engine))
            return;
    }

    engine.attachWavePool(&pool);
    engine.releaseActiveWaves();

    const int total = std::min(idx.getWaveDescriptorCount(), abd::synth::roland_s7xx::kZoneCount);
    if (total <= 0) return;

    std::vector<abd::rompler::WaveHandle> acquired;
    acquired.reserve(static_cast<std::size_t>(total));

    int mapped = 0;
    for (int i = 0; i < total; ++i)
    {
        const auto* desc = idx.getWaveDescriptor(i);
        if (!desc) continue;
        const auto h = idx.acquireWaveOnDemand(desc->id, pool);
        if (h == abd::rompler::kInvalidWaveHandle) continue;

        acquired.push_back(h);
        const int lowNote = (mapped == 0) ? 0 : (36 + mapped);
        const int highNote = (i == total - 1) ? 127 : (36 + mapped);
        const int root = (total == 1) ? std::clamp(desc->rootKey, 0, 127) : (36 + mapped);
        engine.setZoneRange(mapped, lowNote, std::max(lowNote, highNote), root);
        engine.setZoneShape(mapped, desc->fineTuneCents, desc->loopStart, desc->loopEnd, desc->isLooping);

        abd::synth::roland_s7xx::SmtLayer layer {};
        layer.wave = h;
        layer.velLow = 1;
        layer.velHigh = 127;
        layer.level = 1.0f;
        engine.setZoneSmtLayer(mapped, 0, layer);
        ++mapped;
    }

    if (mapped == 1)
        engine.setZoneRange(0, 0, 127, 60);
    else if (mapped > 1)
        engine.setZoneRange(mapped - 1, 36 + mapped - 1, 127, 36 + mapped - 1);

    if (!acquired.empty())
        engine.adoptWaveHandles(std::move(acquired));
}
} // namespace

bool Abdrs760PluginEngine::mountBankFromFile(const std::string& filePath, const std::string& bankId, bool append)
{
    if (filePath.empty() || filePath.find('\0') != std::string::npos) return false;
    std::error_code ec;
    const auto canonical = std::filesystem::weakly_canonical(std::filesystem::path(filePath), ec);
    if (ec || canonical.extension() != ".abdbank" || !std::filesystem::is_regular_file(canonical, ec)) return false;
    abd::rompler::RomplerBankIndex nextIdx;
    if (!nextIdx.indexFromFilePath(canonical.string(), bankId)) return false;

    std::lock_guard<std::mutex> lk(engineMutex_);
    if (!append)
    {
        wavePool_.clear();
        mountedWaveCount_.store(0u, std::memory_order_relaxed);
    }
    const std::size_t loaded = nextIdx.preloadAllWaves(wavePool_);
    if (loaded == 0u) return false;
    if (!append) bankIndex_ = std::move(nextIdx);
    mapBankZonesLocked(bankIndex_, wavePool_, engine_);
    bankMounted_.store(true, std::memory_order_relaxed);
    mountedWaveCount_.store((append ? mountedWaveCount_.load(std::memory_order_relaxed) : 0u) + loaded, std::memory_order_relaxed);
    return true;
}

bool Abdrs760PluginEngine::mountBankFromMemory(const void* data, std::size_t sizeBytes, const std::string& bankId, bool append)
{
    if (!data || sizeBytes < 22u) return false;
    abd::rompler::RomplerBankIndex nextIdx;
    if (!nextIdx.indexFromMemory(data, sizeBytes, bankId)) return false;

    std::lock_guard<std::mutex> lk(engineMutex_);
    if (!append)
    {
        wavePool_.clear();
        mountedWaveCount_.store(0u, std::memory_order_relaxed);
    }
    const std::size_t loaded = nextIdx.preloadAllWaves(wavePool_);
    if (loaded == 0u) return false;
    if (!append) bankIndex_ = std::move(nextIdx);
    mapBankZonesLocked(bankIndex_, wavePool_, engine_);
    bankMounted_.store(true, std::memory_order_relaxed);
    mountedWaveCount_.store((append ? mountedWaveCount_.load(std::memory_order_relaxed) : 0u) + loaded, std::memory_order_relaxed);
    return true;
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

} // namespace abd::s760::plugin
