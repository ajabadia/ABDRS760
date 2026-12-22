import { BaseWasmAudioBridge, createWebViewBridgeClient, detectHostKind } from '@abdsynths/shared/utils';
import { ROLAND_S7XX_FACTORY_PRESETS, ROLAND_S7XX_PARAM_SPECS } from '@abdsynths/shared/components/synth-engines';
import { parsePresetList } from './rpcResult.js';

const FX_DEFAULTS = {
  'chorus.enabled': 0, 'chorus.mode': 0, 'chorus.rate': 0.35, 'chorus.depth': 0.45, 'chorus.mix': 0.20,
  'reverb.enabled': 1, 'reverb.program': 2, 'reverb.mix': 0.22,
};
const FX_KEYS = Object.keys(FX_DEFAULTS);

export function createS760Bridge() {
  const win = typeof window !== 'undefined' ? window : null;
  const isNative = detectHostKind(win) !== 'wasm';
  const state = { ...FX_DEFAULTS };
  for (const s of ROLAND_S7XX_PARAM_SPECS) state[s.key] = s.defaultValue;
  const listeners = new Set(), telListeners = new Set(), audioListeners = new Set(), midiListeners = new Set();
  let presetIndex = 0, presetName = ROLAND_S7XX_FACTORY_PRESETS[0].presetName, lastStateJson = '', routeMode = 'INT';
  let factoryMeta = ROLAND_S7XX_FACTORY_PRESETS.map((p, index) => ({ index, name: p.presetName, category: 0 }));

  const wasm = !isNative ? new BaseWasmAudioBridge({
    processorName: 's760-wasm-processor',
    workletUrls: ['/wasm/s760Worklet.js', './wasm/s760Worklet.js'],
    wasmUrls: ['/wasm/abdrs760_dsp.wasm', './wasm/abdrs760_dsp.wasm'],
  }) : null;
  const client = createWebViewBridgeClient({ wasmBridge: wasm });
  const rpc = (method, args = {}) => (isNative && win?.__ABD_BRIDGE__?.call ? win.__ABD_BRIDGE__.call(method, args) : client?.call?.(method, args));
  const emit = (meta) => { const snap = { ...state, presetIndex, presetName }; listeners.forEach((fn) => fn(snap, meta)); };

  const applyJson = (raw) => {
    try {
      const str = typeof raw === 'string' ? raw : JSON.stringify(raw);
      if (!str || str === '{}') return;
      const parsed = JSON.parse(str);
      if (!parsed || typeof parsed !== 'object') return;
      lastStateJson = str;
      const src = parsed.params && typeof parsed.params === 'object' ? parsed.params : parsed;
      Object.entries(src).forEach(([k, v]) => { if (typeof v === 'number' && Number.isFinite(v)) state[k] = v; });
      if (Array.isArray(parsed.abdrs760Fx)) FX_KEYS.forEach((k, i) => { const v = Number(parsed.abdrs760Fx[i]); if (Number.isFinite(v)) state[k] = v; });
      if (parsed.presetName) presetName = String(parsed.presetName);
      emit();
    } catch {}
  };

  if (wasm) {
    wasm.onMessage?.((msg) => {
      if (msg?.type === 'WASM_READY') { audioListeners.forEach((fn) => fn('ready', '48 kHz')); wasm.post({ type: 'GET_STATE_JSON' }); }
      else if (msg?.type === 'STATE_JSON' && msg.stateJson) applyJson(msg.stateJson);
      else if (msg?.type === 'TELEMETRY') telListeners.forEach((fn) => fn(msg));
    });
  } else if (isNative) {
    void Promise.resolve(rpc('getStateJson', {})).then(applyJson).catch(() => {});
    void Promise.resolve(rpc('getFactoryPresets', {})).then((r) => {
      const arr = parsePresetList(r);
      if (arr.length) factoryMeta = arr;
    }).catch(() => {});
  }

  return {
    isNative,
    getDescriptor: () => ({ typeId: 'roland_s7xx_synth', displayName: 'ABDRS760 (Roland S-760 / S-7xx)', supportsDrumMode: false, supportsBankArchives: true }),
    initAudio: async () => {
      if (isNative) { audioListeners.forEach((fn) => fn('ready', 'Native')); return true; }
      if (wasm && !wasm.isReady) { await wasm.initAudio(); audioListeners.forEach((fn) => fn('ready', '48 kHz')); }
      return true;
    },
    getState: () => ({ ...state, presetIndex, presetName }),
    getStateJson: () => lastStateJson || JSON.stringify({ params: state, abdrs760Fx: FX_KEYS.map((k) => state[k]), presetName }),
    setStateJson: async (jsonText) => {
      const str = typeof jsonText === 'string' ? jsonText : JSON.stringify(jsonText);
      applyJson(str);
      if (isNative) await rpc('setStateJson', { stateJson: str });
      else if (wasm) wasm.post({ type: 'SET_STATE_JSON', stateJson: str });
    },
    getParam: (k) => state[k] ?? 0,
    setParam: (k, v) => {
      const num = Number(v);
      if (!Number.isFinite(num)) return;
      state[k] = num;
      if (isNative) void rpc('setParamByKey', { key: k, value: num });
      else if (wasm) wasm.post({ type: 'SET_PARAM_KEY', key: k, value: num });
      emit({ key: k, value: num });
    },
    getPresetIndex: () => presetIndex,
    getPresetName: () => presetName,
    listFactoryPresets: () => factoryMeta.map((m) => m.name),
    getFactoryPresetMeta: () => factoryMeta.slice(),
    loadFactoryPreset: (idx) => {
      const i = Math.max(0, Math.min(Math.max(0, factoryMeta.length - 1), Number(idx) | 0));
      const p = ROLAND_S7XX_FACTORY_PRESETS[i];
      presetIndex = i;
      presetName = factoryMeta[i]?.name || p?.presetName || `Patch ${i + 1}`;
      if (p) for (const s of ROLAND_S7XX_PARAM_SPECS) state[s.key] = p[s.key] ?? s.defaultValue;
      if (isNative) void Promise.resolve(rpc('loadFactoryPreset', { index: i })).then(applyJson).catch(() => {});
      else if (wasm) { wasm.post({ type: 'RAW_MIDI', bytes: [0xc0, i & 0x7f] }); wasm.post({ type: 'GET_STATE_JSON' }); }
      emit();
      return true;
    },
    noteOn: (note, vel = 0.85) => {
      const n = Math.max(0, Math.min(127, Number(note) | 0)), v = Math.max(0.01, Math.min(1, Number(vel) || 0.85));
      midiListeners.forEach((fn) => fn({ dir: 'INT', bytes: [0x90, n, Math.round(v * 127)] }));
      if (isNative) void rpc('noteOn', { note: n, velocity: v });
      else if (wasm) { if (!wasm.isReady) void wasm.initAudio().then(() => wasm.post({ type: 'NOTE_ON', note: n, velocity: v })); else wasm.post({ type: 'NOTE_ON', note: n, velocity: v }); }
    },
    noteOff: (note) => {
      const n = Math.max(0, Math.min(127, Number(note) | 0));
      midiListeners.forEach((fn) => fn({ dir: 'INT', bytes: [0x80, n, 0] }));
      if (isNative) void rpc('noteOff', { note: n }); else wasm?.post({ type: 'NOTE_OFF', note: n });
    },
    allNotesOff: () => { if (isNative) void rpc('allNotesOff', {}); else wasm?.post({ type: 'ALL_NOTES_OFF' }); },
    mountBankBinary: async (bytesOrBuffer) => {
      if (isNative || !wasm || !bytesOrBuffer) return false;
      if (!wasm.isReady) await wasm.initAudio();
      const u8 = bytesOrBuffer instanceof Uint8Array ? bytesOrBuffer : new Uint8Array(bytesOrBuffer);
      const copy = u8.slice().buffer;
      wasm.post({ type: 'MOUNT_BANK', binary: copy }, [copy]);
      return true;
    },
    setPitchBend: (v) => {
      const raw14 = Math.max(0, Math.min(16383, Math.round(8192 + Math.max(-1, Math.min(1, Number(v) || 0)) * 8191)));
      if (isNative) void rpc('handleRawMidi', { bytes: [0xe0, raw14 & 0x7f, (raw14 >> 7) & 0x7f] }); else wasm?.post({ type: 'RAW_MIDI', bytes: [0xe0, raw14 & 0x7f, (raw14 >> 7) & 0x7f] });
    },
    setModWheel: (v) => {
      const cc = Math.max(0, Math.min(127, Math.round((Number(v) || 0) * 127)));
      if (isNative) void rpc('handleRawMidi', { bytes: [0xb0, 1, cc] }); else wasm?.post({ type: 'RAW_MIDI', bytes: [0xb0, 1, cc] });
    },
    setSustainPedal: (down) => {
      const cc = down ? 127 : 0;
      if (isNative) void rpc('handleRawMidi', { bytes: [0xb0, 64, cc] }); else wasm?.post({ type: 'RAW_MIDI', bytes: [0xb0, 64, cc] });
    },
    setRouteMode: (m) => { routeMode = String(m || 'INT'); },
    getRouteMode: () => routeMode,
    beginGesture: () => {},
    endGesture: () => {},
    rpc,
    onStateChange: (fn) => { listeners.add(fn); return () => listeners.delete(fn); },
    onTelemetry: (fn) => { telListeners.add(fn); return () => telListeners.delete(fn); },
    onAudioStatus: (fn) => { audioListeners.add(fn); return () => audioListeners.delete(fn); },
    onMidiActivity: (fn) => { midiListeners.add(fn); return () => midiListeners.delete(fn); },
    destroy: () => { listeners.clear(); telListeners.clear(); audioListeners.clear(); midiListeners.clear(); wasm?.destroy?.(); },
  };
}
