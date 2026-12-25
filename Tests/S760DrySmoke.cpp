#include "../Source/Plugin/S760PluginAdapter.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

static int gPass = 0, gFail = 0;
static void check(bool ok, const char* msg)
{
    if (ok) { ++gPass; std::printf("[PASS] %s\n", msg); }
    else    { ++gFail; std::printf("[FAIL] %s\n", msg); }
}

int main()
{
    abd::s760::plugin::Abdrs760PluginEngine engine;
    engine.prepare(48000.0, 256);

    check(std::string(engine.getEngineTypeId()) == "roland_s7xx_synth", "typeId == roland_s7xx_synth");
    check(std::string(engine.getEngineDisplayName()) == "ABDRS760", "displayName == ABDRS760");
    check(engine.getParamCount() == 24u, "paramCount == 24");
    check(engine.getFactoryPresetCount() == 4, "factoryPresetCount == 4");
    check(std::string(engine.getFactoryPresetName(0)) == "roland_s7xx_init", "preset 0 == roland_s7xx_init");

    check(engine.setParamByKey("cutoff", 84.0f), "setParamByKey cutoff");
    float v = 0.0f;
    check(engine.getParamByKey("cutoff", v) && std::fabs(v - 84.0f) < 0.01f, "getParamByKey cutoff round-trip");

    // Probe 440 Hz renders finite non-silent stereo audio
    (void)engine.handleCustomBridgeCall("setDiagnosticProbe", "{\"enabled\":1,\"freqHz\":440,\"level\":0.25}");
    std::vector<float> bufL(256, 0.0f), bufR(256, 0.0f);
    const bool active = engine.renderBlock(bufL.data(), bufR.data(), 256);
    float peak = 0.0f;
    bool allFinite = true;
    for (std::size_t i = 0; i < 256; ++i)
    {
        if (!std::isfinite(bufL[i]) || !std::isfinite(bufR[i])) allFinite = false;
        peak = std::max(peak, std::max(std::fabs(bufL[i]), std::fabs(bufR[i])));
    }
    check(active && allFinite && peak > 0.01f, "DiagnosticProbe renders finite non-silent stereo audio");
    (void)engine.handleCustomBridgeCall("setDiagnosticProbe", "{\"enabled\":0}");

    // Every factory preset loads and renders finite audio with a held note (no NaN/Inf, no crash).
    {
        bool allLoaded = true, allFinite = true;
        for (int p = 0; p < engine.getFactoryPresetCount(); ++p)
        {
            engine.allNotesOff();
            allLoaded = engine.loadFactoryPreset(p) && allLoaded;
            engine.noteOn(60, 0.9f, 0.0f);
            for (int b = 0; b < 8; ++b)
            {
                (void)engine.renderBlock(bufL.data(), bufR.data(), 256);
                for (std::size_t i = 0; i < 256; ++i)
                    if (!std::isfinite(bufL[i]) || !std::isfinite(bufR[i])) allFinite = false;
            }
            engine.noteOff(60);
        }
        check(allLoaded, "All factory presets load");
        check(allFinite, "All factory presets render finite audio with a held note");
        float cut = 0.0f;
        check(engine.getParamByKey("cutoff", cut) && std::isfinite(cut), "Params stay finite after preset sweep");
    }

    const std::string json = engine.serializeStateJson();
    check(!json.empty() && engine.deserializeStateJson(json), "State JSON round-trip succeeds");

    // Canonical *Json RPC contract
    {
        const std::string presets = engine.handleCustomBridgeCall("getFactoryPresets", "");
        check(presets.find("\"presets\":[{\"index\":0,") != std::string::npos
              && presets.find("\"name\":\"roland_s7xx_init\"") != std::string::npos, "RPC getFactoryPresets returns canonical preset list");
        const std::string bank = engine.handleCustomBridgeCall("getBankStatus", "");
        const std::string tel = engine.handleCustomBridgeCall("getTelemetryJson", "");
        const std::string rpcState = engine.handleCustomBridgeCall("getStateJson", "");
        const std::string rpcSetState = engine.handleCustomBridgeCall("setStateJson", R"({"stateJson":"{\"reverb.mix\":0.42}"})");
        float rpcMix = 0.0f;
        check(rpcSetState == "{\"ok\":true}" && engine.getParamByKey("reverb.mix", rpcMix)
              && std::abs(rpcMix - 0.42f) < 0.01f, "RPC setStateJson applies state JSON");
        const std::string rpcGetParam = engine.handleCustomBridgeCall("getParamByKey", R"({"key":"reverb.mix"})");
        check(rpcGetParam.find("\"ok\":true") != std::string::npos && rpcGetParam.find("\"value\":0.42") != std::string::npos,
              "RPC getParamByKey returns reverb.mix 0.42");
        const std::string unk = engine.handleCustomBridgeCall("noSuchMethod", "");
        check(bank.find("\"presetCount\":4") != std::string::npos, "RPC getBankStatus reports presetCount 4");
        check(tel.find("\"peakL\":") != std::string::npos && tel.find("\"peakR\":") != std::string::npos,
              "RPC getTelemetryJson returns peak telemetry");
        check(rpcState.find("\"engine\":\"roland_s7xx_synth\"") != std::string::npos, "RPC getStateJson returns canonical state");
        check(unk == "{\"ok\":false,\"error\":\"unknown_method\"}", "RPC unknown method returns canonical error");
    }

    std::printf("ABDRS760_DrySmoke: %d passed, %d failed\n", gPass, gFail);
    return gFail == 0 ? 0 : 1;
}
