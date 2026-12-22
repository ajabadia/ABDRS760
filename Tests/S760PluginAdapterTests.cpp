#include "Plugin/S760PluginAdapter.h"
#include "Testing/RtAllocationGuard.h"

ABD_INSTALL_GLOBAL_RT_NEW_HOOKS()

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

namespace
{
int gPassed = 0;
int gFailed = 0;

void check(bool cond, const char* msg)
{
    if (cond) { ++gPassed; std::printf("  [PASS] %s\n", msg); }
    else { ++gFailed; std::printf("  [FAIL] %s\n", msg); }
}

float jsonNumber(const std::string& json, const std::string& field)
{
    const std::string needle = "\"" + field + "\":";
    const auto pos = json.find(needle);
    if (pos == std::string::npos) return -1e9f;
    return std::strtof(json.c_str() + pos + needle.size(), nullptr);
}
} // namespace

int main()
{
    std::printf("=== ABDRS760 PluginAdapter & DAW Roundtrip Tests ===\n");
    const auto& desc = abd::plugin::getPluginDescriptor();
    check(std::string(desc.id) == "com.abdsynths.abdrs760", "plugin id matches com.abdsynths.abdrs760");
    check(std::string(desc.name) == "ABDRS760", "plugin name matches ABDRS760");

    auto engineBase = abd::plugin::createPluginEngine();
    auto* adapter = dynamic_cast<abd::s760::plugin::Abdrs760PluginEngine*>(engineBase.get());
    check(adapter != nullptr, "createPluginEngine returns Abdrs760PluginEngine");
    if (!adapter) return 1;

    adapter->prepare(48000.0, 128);
    check(adapter->getParamCount() == abd::s760::plugin::Abdrs760PluginEngine::kParamCount, "exposes parameters from ParameterRegistry.gen.h");
    check(adapter->supportsDrumMode() == false, "supportsDrumMode is false (S-760 sampler)");
    check(adapter->getLatencySamples() == 0u, "getLatencySamples is 0");

    adapter->setParamByIndex(0u, 80.0f);
    const std::string savedJson = adapter->serializeStateJson();
    check(!savedJson.empty(), "serializeStateJson produces non-empty JSON");

    adapter->setParamByIndex(0u, 10.0f);
    check(adapter->deserializeStateJson(savedJson), "deserializeStateJson succeeds");

    float regVal = 0.0f;
    check(adapter->handleCustomBridgeCall("setParamByKey", "{\"key\":\"fx.reverbMix\",\"value\":64}") == "{\"ok\":true}", "RPC setParamByKey succeeds");
    check(adapter->getParamByKey("fx.reverbMix", regVal), "getParamByKey returns registry units for fx.reverbMix");

    check(adapter->handleCustomBridgeCall("setStateJson", R"({"stateJson":"{\"fx.reverbMix\":55}"})") == "{\"ok\":true}", "RPC setStateJson accepts registry flat state");
    check(adapter->getParamByKey("fx.reverbMix", regVal) && std::fabs(regVal - 55.0f) < 1.0f, "RPC setStateJson converts fx.reverbMix to registry");

    std::array<float, 128> outL {}, outR {};
    outL.fill(0.5f);
    outR.fill(-0.5f);
    adapter->processBlockBypassed(outL.data(), outR.data(), 128);
    float maxBypass = 0.0f;
    for (int i = 0; i < 128; ++i) maxBypass = std::max({ maxBypass, std::fabs(outL[i]), std::fabs(outR[i]) });
    check(maxBypass == 0.0f, "processBlockBypassed clears output buffers");

    const std::string grpResp = adapter->handleCustomBridgeCall("getParamGroups", "{}");
    check(grpResp.find("groupCount") != std::string::npos, "RPC getParamGroups returns groupCount");
    check(adapter->handleCustomBridgeCall("setDiagnosticProbe", "{\"enabled\":true,\"freqHz\":440,\"level\":0.2,\"waveform\":0}") == "{\"ok\":true}", "RPC setDiagnosticProbe succeeds");
    check(adapter->renderBlock(outL.data(), outR.data(), 128), "renderBlock active with DiagnosticSignalProbe");
    float probePeak = 0.0f;
    for (int i = 0; i < 128; ++i) probePeak = std::max(probePeak, std::fabs(outL[i]));
    check(probePeak > 0.05f, "DiagnosticSignalProbe injects audible signal");
    (void)adapter->handleCustomBridgeCall("setDiagnosticProbe", "{\"enabled\":false}");
    const std::string tel = adapter->getTelemetryJson();
    check(tel.find("\"scope\":[") != std::string::npos, "getTelemetryJson includes scope tap samples");

    check(adapter->handleCustomBridgeCall("noteOn", "{\"note\":60,\"velocity\":0.9}") == "{\"ok\":true}", "RPC noteOn accepted");
    float notePeak = 0.0f;
    for (int b = 0; b < 4; ++b)
    {
        outL.fill(0.0f);
        outR.fill(0.0f);
        (void)adapter->renderBlock(outL.data(), outR.data(), 128);
        for (int i = 0; i < 128; ++i) notePeak = std::max(notePeak, std::fabs(outL[i]));
    }
    check(adapter->handleCustomBridgeCall("noteOff", "{\"note\":60}") == "{\"ok\":true}", "RPC noteOff accepted");
    check(adapter->handleCustomBridgeCall("allNotesOff", "{}") == "{\"ok\":true}", "RPC allNotesOff accepted");

    {
        abd::testing::RtAllocationGuard rtGuard;
        adapter->noteOn(60, 0.9f);
        adapter->setParamByIndex(0u, 90.0f);
        const std::array<std::uint8_t, 2> pcMsg {{ 0xC0u, 0x02u }};
        adapter->handleRawMidi(pcMsg.data(), pcMsg.size());
        (void)adapter->renderBlock(outL.data(), outR.data(), 128);
        adapter->noteOff(60);
        adapter->allNotesOff();
        check(rtGuard.isZeroAlloc(), "0 heap allocations on RT noteOn/param/ProgramChange/renderBlock/noteOff");
    }

    check(adapter->handleCustomBridgeCall("mountBankFromFile", R"({"filePath":"../evil.txt"})") == "{\"ok\":false}", "mountBankFromFile rejects traversal / non-.abdbank path");
    check(adapter->handleCustomBridgeCall("mountBankFromFile", R"({"filePath":"/etc/passwd"})") == "{\"ok\":false}", "mountBankFromFile rejects arbitrary system path");
    check(!adapter->getTelemetryJson().empty(), "getTelemetryJson succeeds without deadlock");

    std::printf("Passed: %d, Failed: %d\n", gPassed, gFailed);
    return (gFailed == 0) ? 0 : 1;
}
