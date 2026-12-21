import { ROLAND_S7XX_FACTORY_PRESETS, ROLAND_S7XX_PARAM_SPECS } from '@abdsynths/shared/components/synth-engines';

export function createS760Bridge() {
  const isNative = typeof window !== 'undefined' && Boolean(window.__ABD_BRIDGE__?.callNative);
  const state = {};
  for (const s of ROLAND_S7XX_PARAM_SPECS) state[s.key] = s.defaultValue;
  let presetIndex = 0;
  let presetName = ROLAND_S7XX_FACTORY_PRESETS[0].presetName;
  const listeners = new Set();
  const emit = () => listeners.forEach((fn) => fn(state));

  const rpc = async (method, args = {}) => {
    if (!isNative) return null;
    try {
      const raw = await window.__ABD_BRIDGE__.callNative(method, JSON.stringify(args));
      return typeof raw === 'string' ? JSON.parse(raw) : raw;
    } catch { return null; }
  };

  return {
    isNative,
    rpc,
    getDescriptor: () => ({ typeId: 'roland_s7xx_synth', displayName: 'ABDRS760', supportsDrumMode: false }),
    getState: () => ({ ...state }),
    getParam: (k) => state[k] ?? 0,
    setParam: (k, v) => {
      if (!Number.isFinite(Number(v))) return;
      state[k] = Number(v);
      if (isNative) void rpc('setParamByKey', { key: k, value: Number(v) });
      emit();
    },
    listFactoryPresets: () => ROLAND_S7XX_FACTORY_PRESETS.map((p) => p.presetName),
    getFactoryPresetMeta: () => ROLAND_S7XX_FACTORY_PRESETS.map((p, i) => ({ index: i, name: p.presetName, category: 0 })),
    getPresetIndex: () => presetIndex,
    getPresetName: () => presetName,
    loadFactoryPreset: async (idx) => {
      const i = Math.max(0, Math.min(ROLAND_S7XX_FACTORY_PRESETS.length - 1, Number(idx) || 0));
      const p = ROLAND_S7XX_FACTORY_PRESETS[i];
      presetIndex = i;
      presetName = p.presetName;
      for (const s of ROLAND_S7XX_PARAM_SPECS) state[s.key] = p[s.key] ?? s.defaultValue;
      if (isNative) await rpc('loadFactoryPreset', { index: i });
      emit();
    },
    noteOn: (note, vel = 0.85) => { if (isNative) void rpc('noteOn', { note, velocity: vel }); },
    noteOff: (note) => { if (isNative) void rpc('noteOff', { note }); },
    allNotesOff: () => { if (isNative) void rpc('allNotesOff', {}); },
    beginGesture: () => {},
    endGesture: () => {},
    onStateChange: (fn) => { listeners.add(fn); return () => listeners.delete(fn); },
    destroy: () => listeners.clear(),
  };
}
