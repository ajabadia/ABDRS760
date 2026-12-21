#include "S760PluginAdapter.h"

#if defined(ABDRS760_HAS_WORKSPACE_SEEDER)
#include "PluginWrapper/BanksWorkspaceSeeder.h"
#endif

#include <filesystem>
#include <vector>

namespace abd::s760::plugin
{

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
    engine_.attachWavePool(&wavePool_);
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
    engine_.attachWavePool(&wavePool_);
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
