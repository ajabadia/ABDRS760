import { createStandaloneMidiLearn } from '@abdsynths/shared/components/midiLearn.js';
import { PARAMETERS_SPEC } from '../contracts/registry.gen.js';
import '@abdsynths/shared/components/Arpeggiator/styles/groove-arpeggiator-modal.css';
import '@abdsynths/shared/components/MidiFaceplates/styles/midi-faceplates.css';
import '@abdsynths/shared/assets/styles/components/mpc-pad-matrix.css';
import '@abdsynths/shared/assets/styles/components/mpc-pad-modal.css';
import {
  GrooveArpeggiatorModal, MidiFaceplateModal, MidiMonitorModal, MiniWaveScope, PianoRollModal,
  createGlobalSettingsModal, createModalDialog, createStandaloneArpRunner, createStandaloneMidiFxChain,
} from '@abdsynths/shared/components';
import { MpcPadModal } from '@abdsynths/shared/components/Pads/MpcPadModal.js';
import { createWorkspaceStorageDriver } from '@abdsynths/shared/utils/BanksStorage/index.js';
import { t } from '../i18n/index.js';

const S760_ARP_RATES = ['1/2', '1/4', '1/8 D', '1/8', '1/8 S', '1/8 T', '1/16', '1/16 S', '1/16 T', '1/32']
  .map((id) => ({ id, label: id, stepsPerBeat: id.startsWith('1/32') ? 8 : id.startsWith('1/16') ? 4 : id.startsWith('1/8') ? 2 : 1 }));

export function createS760ToolsController(bridge, hooks = {}) {
  const getLocale = hooks.getLocale || (() => 'es');
  let arpModal = null, pr = null, padModal = null, midiModal = null, midiMon = null, probeDlg = null, scopeDlg = null, scopeView = null, settingsModal = null, timer = null;
  const bpm = 120;
  const midiFx = createStandaloneMidiFxChain({ partCount: 1, bpm, emitNoteOn: (_p, n, v) => bridge.noteOn?.(n, v), emitNoteOff: (_p, n) => bridge.noteOff?.(n), isNativeChasePart: () => false });
  const midiModalBridge = midiFx.createModalBridge(0);
  const midiLearn = createStandaloneMidiLearn(bridge, { parameters: PARAMETERS_SPEC.parameters, synthName: 'ABDRS760', storagePrefix: 'abdrs760.midiLearn.', getLocale });
  const fxBridge = { ...bridge, noteOn: (n, v) => midiFx.noteOn(0, n, v), noteOff: (n) => midiFx.noteOff(0, n) };
  const arpEngine = createStandaloneArpRunner(fxBridge, { bpm });
  const seqState = { bars: 1, ppq: 96, mode: 'chromatic', notes: [] };

  const stopPlayback = () => { if (timer) { clearInterval(timer); timer = null; } pr?.setPlaying?.(false); bridge.allNotesOff?.(); };
  const startPlayback = (seq) => {
    stopPlayback();
    const notes = Array.isArray(seq?.notes) ? seq.notes : [];
    if (!notes.length) return;
    const ppq = seq.ppq || 96, totalTicks = Math.max(ppq * 4, (seq.bars || 1) * ppq * 4);
    let tick = 0; const activeOff = new Map(); pr?.setPlaying?.(true);
    timer = setInterval(() => {
      const next = tick + 4;
      for (const [n, offTick] of activeOff.entries()) if (tick >= offTick) { fxBridge.noteOff(n); activeOff.delete(n); }
      for (const n of notes) if (n.startTick >= tick && n.startTick < next) { fxBridge.noteOn(n.midiNote, (n.velocity || 100) / 127); activeOff.set(n.midiNote, n.startTick + n.durationTicks); }
      tick = next >= totalTicks ? 0 : next; pr?.setPlayhead?.(tick);
    }, Math.max(8, Math.round((60000 / (bpm * ppq)) * 4)));
  };

  function openSettings() {
    if (!settingsModal) {
      const storageDriver = createWorkspaceStorageDriver({});
      settingsModal = createGlobalSettingsModal({
        id: 's760-settings-modal',
        initialState: { locale: getLocale(), colorScheme: hooks.getPolarity?.() || 'dark', themeFamily: hooks.getFamily?.() || 's760' },
        isNative: () => Boolean(bridge.isNative),
        sections: { workingDir: false, banksRoot: true },
        getBanksRootDir: () => storageDriver.getConfig?.(),
        pickBanksRootDir: async () => {
          const res = await storageDriver.pickBanksRootDir?.();
          if (res?.configured && res?.banksRootDir && res?.exists !== false) { await bridge.rpc?.('bootstrapWorkspace', {}).catch(() => {}); }
          return res;
        },
        getSampleRate: () => 48000,
        getAudioConfig: () => ({ isStandalone: Boolean(bridge.isNative), audioDevices: [], currentAudioDevice: 0, sampleRates: [44100, 48000], currentSampleRate: 48000, bufferSizes: [128, 256, 512], currentBufferSize: 128 }),
        getMidiDevices: () => ({ isStandalone: true, inputs: [], outputs: [] }),
        onLocaleChange: (loc) => hooks.onLocaleChange?.(loc), onSchemeChange: (sch) => hooks.onSchemeChange?.(sch), onThemeFamilyChange: (fam) => hooks.onThemeFamilyChange?.(fam),
      });
    }
    return settingsModal.open?.();
  }

  return {
    openArpeggiator: () => {
      if (!arpModal) arpModal = new GrooveArpeggiatorModal({ partIndex: 0, locale: getLocale(), stepCount: 32, maxOctaves: 3, swingMin: 50, swingMax: 100, rates: S760_ARP_RATES, onParamChange: (k, v) => arpEngine.setParam(k, v), onStepChange: (i, st) => arpEngine.setStep(i, st) });
      arpModal.open?.();
    },
    openPianoRoll: () => {
      if (!pr) pr = new PianoRollModal({ title: 'ABDRS760 — Piano Roll', locale: getLocale(), bars: seqState.bars, ppq: seqState.ppq, mode: 'chromatic', notes: seqState.notes, onAuditionNote: (n, d) => (d ? fxBridge.noteOn(n, 0.85) : fxBridge.noteOff(n)), onPlay: startPlayback, onStop: stopPlayback, onClose: () => { stopPlayback(); const cur = pr?.getSequence?.(); if (cur) Object.assign(seqState, cur); } });
      pr.open?.();
    },
    openMpcPads: () => {
      if (!padModal) padModal = new MpcPadModal({ partIndex: 0, locale: getLocale(), bpm, allowedModes: ['chromatic', 'chords', '16_levels'], onPadTrigger: (_p, _i, n, v) => fxBridge.noteOn(n, Math.max(0.01, Math.min(1, (v ?? 100) / 127))), onPadRelease: (_p, _i, n) => fxBridge.noteOff(n) });
      padModal.syncPart(0, { kind: 'chromatic', name: bridge.getPresetName?.() || 'S-760 Patch', drumKitPads: [] });
      padModal.open(0);
    },
    openMidiEffects: (algoId = 'chase') => {
      if (!midiModal) midiModal = new MidiFaceplateModal({ partIndex: 0, partCount: 1, mode: 'fx_rack', algoId, locale: getLocale(), bridge: midiModalBridge });
      midiModal.toggle(0, algoId, midiModalBridge);
    },
    openMidiLearn: () => midiLearn.toggleDrawer(),
    startMidiLearn: () => midiLearn.start(),
    handleMidiBytes: (d, p) => midiLearn.handleMidiBytes(d, p),
    openMidiMonitor: () => {
      if (!midiMon) { midiMon = new MidiMonitorModal({ id: 's760-midi-monitor', title: 'ABDRS760 — MIDI Monitor', locale: getLocale() }); midiMon.wrapBridge(bridge, { dir: 'int', source: 'ABDRS760' }); }
      midiMon.toggle();
    },
    openDiagnosticProbe: () => {
      if (!probeDlg) {
        probeDlg = createModalDialog({ id: 's760-probe-modal', title: t('modals.probeTitle'), size: 'sm', mode: 'modeless', bodyHtml: `<label><input type="checkbox" data-probe /> ${t('modals.probeEnable')}</label>` });
        probeDlg.bodyEl?.querySelector('[data-probe]')?.addEventListener('change', (e) => { void bridge.rpc?.('setDiagnosticProbe', { enabled: e.target.checked ? 1 : 0, freqHz: 440, level: 0.25 }); });
      }
      probeDlg.open?.();
    },
    openScope: () => {
      if (!scopeDlg) {
        scopeDlg = createModalDialog({ id: 's760-scope-modal', title: 'ABDRS760 — Scope', size: 'md', mode: 'modeless', bodyHtml: '<div data-scope-host></div>' });
        const host = scopeDlg.bodyEl?.querySelector('[data-scope-host]');
        if (host) scopeView = new MiniWaveScope(host, { width: 360, height: 120 });
      }
      scopeDlg.open?.();
    },
    openSettings,
    handleKeyboardNote: (n, down, v = 0.85) => { if (arpEngine.handleNote(n, down)) return true; if (down) midiFx.noteOn(0, n, v); else midiFx.noteOff(0, n); return true; },
    setLocale: (loc) => { arpModal?.setLocale?.(loc); pr?.setLocale?.(loc); padModal?.setLocale?.(loc); midiModal?.setLocale?.(loc); midiMon?.setLocale?.(loc); },
    destroy: () => { stopPlayback(); arpEngine.destroy?.(); midiFx.destroy?.(); arpModal?.destroy?.(); pr?.destroy?.(); padModal?.destroy?.(); midiModal?.destroy?.(); midiMon?.destroy?.(); midiLearn.destroy(); settingsModal?.destroy?.(); scopeView?.destroy?.(); scopeDlg?.destroy?.(); probeDlg?.destroy?.(); },
  };
}
