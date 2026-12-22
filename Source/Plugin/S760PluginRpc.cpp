#include "S760PluginAdapter.h"

#include <choc/text/choc_JSON.h>

#include <array>
#include <cstdint>
#include <locale>
#include <sstream>
#include <string>

namespace abd::s760::plugin
{

std::string Abdrs760PluginEngine::getTelemetryJson() const
{
    std::ostringstream os;
    os.imbue(std::locale::classic());
    os << "{\"peakL\":" << peakL_.load(std::memory_order_relaxed)
       << ",\"peakR\":" << peakR_.load(std::memory_order_relaxed)
       << ",\"activeVoices\":" << activeVoices_.load(std::memory_order_relaxed)
       << ",\"bankMounted\":" << (isBankMounted() ? "true" : "false")
       << ",\"waveCount\":" << mountedWaveCount()
       << ",\"presetName\":" << choc::json::getEscapedQuotedString(getCurrentPresetName() ? getCurrentPresetName() : "Init S7xx Patch")
       << '}';
    return os.str();
}

std::string Abdrs760PluginEngine::handleCustomBridgeCall(std::string_view method, std::string_view argsJson)
{
    choc::value::Value args;
    bool parsed = false;
    try { if (!argsJson.empty()) { args = choc::json::parse(argsJson); parsed = true; } } catch (...) { parsed = false; }

    if (method == "getStateJson" || method == "getSynthState" || method == "getEngineStateJson")
    {
        if (pendingProgramChange_.load(std::memory_order_relaxed) >= 0)
        {
            std::lock_guard<std::mutex> lk(engineMutex_);
            applyPendingProgramChangeLocked();
        }
        return serializeStateJson();
    }
    if (method == "loadFactoryPreset")
    {
        const int idx = parsed && args.isObject() ? static_cast<int>(args["index"].getWithDefault<double>(0)) : std::atoi(std::string(argsJson).c_str());
        return loadFactoryPreset(idx) ? serializeStateJson() : "{\"ok\":false}";
    }
    if (method == "setStateJson" || method == "setEngineStateJson")
    {
        const std::string raw = (parsed && args.isObject() && args.hasObjectMember("stateJson")) ? args["stateJson"].getWithDefault<std::string>("") : std::string(argsJson);
        return deserializeStateJson(raw) ? "{\"ok\":true}" : "{\"ok\":false}";
    }
    if ((method == "setParamByKey" || method == "setEngineParamByKey") && parsed && args.isObject())
        return setParamByKey(args["key"].getWithDefault<std::string>(""), static_cast<float>(args["value"].getWithDefault<double>(0.0))) ? "{\"ok\":true}" : "{\"ok\":false}";
    if (method == "getParamByKey" && parsed && args.isObject())
    {
        float v = 0.0f;
        if (!getParamByKey(args["key"].getWithDefault<std::string>(""), v)) return "{\"ok\":false}";
        std::ostringstream os; os.imbue(std::locale::classic()); os << "{\"ok\":true,\"value\":" << v << '}';
        return os.str();
    }
    if (method == "noteOn" && parsed && args.isObject())
    { noteOn(static_cast<int>(args["note"].getWithDefault<double>(60)), static_cast<float>(args["velocity"].getWithDefault<double>(0.85))); return "{\"ok\":true}"; }
    if (method == "noteOff" && parsed && args.isObject())
    { noteOff(static_cast<int>(args["note"].getWithDefault<double>(60))); return "{\"ok\":true}"; }
    if (method == "handleRawMidi" && parsed && args.isObject() && args["bytes"].isArray())
    {
        std::array<std::uint8_t, 8> buf {}; std::size_t len = 0;
        const auto& arr = args["bytes"];
        for (std::uint32_t i = 0; i < arr.size() && i < buf.size(); ++i) buf[len++] = static_cast<std::uint8_t>(arr[i].getWithDefault<int>(0) & 0xFF);
        if (len > 0) handleRawMidi(buf.data(), len);
        return "{\"ok\":true}";
    }
    if (method == "mountBankFromFile")
    {
        const std::string fp = (parsed && args.isObject()) ? args["filePath"].getWithDefault<std::string>("") : std::string(argsJson);
        return mountBankFromFile(fp) ? "{\"ok\":true}" : "{\"ok\":false}";
    }
    if (method == "bootstrapWorkspace") return bootstrapWorkspaceAndMountBank() ? "{\"ok\":true}" : "{\"ok\":false}";
    if (method == "setDiagnosticProbe" && parsed && args.isObject())
    {
        probe_.setInjectionPoint(args["enabled"].getWithDefault<int>(0) != 0 ? 1 : 0);
        probe_.setFrequencyHz(static_cast<float>(args["freqHz"].getWithDefault<double>(440.0)));
        probe_.setLevel(static_cast<float>(args["level"].getWithDefault<double>(0.25)));
        return "{\"ok\":true}";
    }
    // Canonical *Json RPC contract (aligned with ABDRD50 / ABDRD110).
    if (method == "getTelemetryJson")
    {
        if (pendingProgramChange_.load(std::memory_order_relaxed) >= 0)
        {
            std::lock_guard<std::mutex> lk(engineMutex_);
            applyPendingProgramChangeLocked();
        }
        return getTelemetryJson();
    }
    if (method == "getBankStatus")
        return std::string("{\"bankMounted\":") + (isBankMounted() ? "true" : "false")
            + ",\"waveCount\":" + std::to_string(mountedWaveCount())
            + ",\"presetCount\":" + std::to_string(getFactoryPresetCount()) + "}";
    if (method == "getFactoryPresets")
    {
        std::ostringstream os;
        os << "{\"bankMounted\":" << (isBankMounted() ? "true" : "false") << ",\"presets\":[";
        const int n = getFactoryPresetCount();
        for (int i = 0; i < n; ++i)
        {
            if (i > 0) os << ',';
            os << "{\"index\":" << i << ",\"name\":" << choc::json::getEscapedQuotedString(getFactoryPresetName(i) ? getFactoryPresetName(i) : "")
               << ",\"categoryId\":" << getFactoryPresetCategory(i) << '}';
        }
        os << "]}";
        return os.str();
    }
    if (method == "allNotesOff") { allNotesOff(); return "{\"ok\":true}"; }
    return "{\"ok\":false,\"error\":\"unknown_method\"}";
}

} // namespace abd::s760::plugin
