#include "S760PluginAdapter.h"
#include "PluginWrapper/StandaloneSynthRpc.h"

namespace abd::s760::plugin
{

std::string Abdrs760PluginEngine::getTelemetryJson() const
{
    {
        std::lock_guard<std::mutex> lk(controlMutex_);
        drainControlMidiMirrorLocked();
    }
    return telemetry_.buildTelemetryJson(isBankMounted(), mountedWaveCount(), getCurrentPresetName());
}

std::string Abdrs760PluginEngine::handleCustomBridgeCall(std::string_view method, std::string_view argsJson)
{
    abd::plugin::CanonicalSynthRpcHooks hooks {};
    hooks.isBankMounted = [this]() { return isBankMounted(); };
    hooks.mountedWaveCount = [this]() { return mountedWaveCount(); };
    hooks.mountBankFromFile = [this](const std::string& fp) { return mountBankFromFile(fp); };
    hooks.mountBankFromMemory = [this](const void* d, std::size_t n) { return mountBankFromMemory(d, n); };
    hooks.bootstrapWorkspace = [this]() { return bootstrapWorkspaceAndMountBank(); };
    hooks.setPitchBend = [this](float v) {
        (void)uiQueue_.push({ abd::plugin::SynthUiCommand::Type::PitchBend, 0, v * 2.0f, 0.0f });
    };
    hooks.setModWheel = [this](float v) {
        (void)uiQueue_.push({ abd::plugin::SynthUiCommand::Type::ModWheel, 0, v, 0.0f });
    };
    return abd::plugin::handleCanonicalSynthRpc(*this, probe_, hooks, method, argsJson);
}

} // namespace abd::s760::plugin
