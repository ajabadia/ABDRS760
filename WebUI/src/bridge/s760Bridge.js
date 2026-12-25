import { createUniversalSynthBridge } from '@abdsynths/shared/standalone-host';
import { ROLAND_S7XX_FACTORY_PRESETS, ROLAND_S7XX_PARAM_SPECS } from '@abdsynths/shared/components/synth-engines';

const FX_DEFAULTS = {
  'chorus.enabled': 0, 'chorus.mode': 0, 'chorus.rate': 0.35, 'chorus.depth': 0.45, 'chorus.mix': 0.20,
  'reverb.enabled': 1, 'reverb.program': 2, 'reverb.mix': 0.22,
};
const FX_KEYS = Object.keys(FX_DEFAULTS);

const DEFAULT_STATE = { ...FX_DEFAULTS };
for (const s of ROLAND_S7XX_PARAM_SPECS) DEFAULT_STATE[s.key] = s.defaultValue;

export function createS760Bridge() {
  return createUniversalSynthBridge({
    descriptor: {
      typeId: 'roland_s7xx_synth',
      displayName: 'ABDRS760 (Roland S-760 / S-7xx)',
      supportsDrumMode: false,
      supportsBankArchives: true,
    },
    defaultState: DEFAULT_STATE,
    factoryPresets: ROLAND_S7XX_FACTORY_PRESETS.map((p) => p.presetName),
    processorName: 'abd-universal-wasm-processor',
    workletUrls: ['/wasm/universalSynthWorklet.js', './wasm/universalSynthWorklet.js'],
    wasmUrls: ['/wasm/abdrs760_dsp.wasm', './wasm/abdrs760_dsp.wasm'],
    bankFetchUrls: [],
    parseStateJson: (_str, parsed) => {
      const flat = {};
      const src = parsed.params && typeof parsed.params === 'object' ? parsed.params : parsed;
      Object.entries(src).forEach(([k, v]) => {
        if (typeof v === 'number' && Number.isFinite(v)) flat[k] = v;
      });
      if (Array.isArray(parsed.abdrs760Fx)) {
        FX_KEYS.forEach((k, i) => {
          const v = Number(parsed.abdrs760Fx[i]);
          if (Number.isFinite(v)) flat[k] = v;
        });
      }
      return { flat };
    },
  });
}
