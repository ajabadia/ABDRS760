import { FxFaceplateModal, FxRackChassisPanel, MultiBusFxRackModal } from '@abdsynths/shared/components';

const clamp01 = (v) => Math.max(0, Math.min(1, Number(v) || 0));

const S760_BAYS = [
  { algoId: 'roland_jv_chorus', engine: 15, name: 'Roland S-760 Stereo Chorus', enKey: 'chorus.enabled', mixKey: 'chorus.mix', p1Key: 'chorus.mode', p2Key: 'chorus.rate', p1Scale: 7 },
  { algoId: 'roland_jv_reverb', engine: 11, name: 'Roland S-760 Digital Reverb', enKey: 'reverb.enabled', mixKey: 'reverb.mix', p1Key: 'reverb.program', p2Key: 'reverb.mix', p1Scale: 7 },
];

export function createS760FxRackController(bridge, getLocale) {
  let panel = null, faceplate = null, topoModal = null;
  const savedMix = [0.20, 0.22];
  const num = (k, def = 0) => { const v = Number(bridge.getParam?.(k)); return Number.isFinite(v) ? v : def; };

  const readSlots = () => S760_BAYS.map((b, i) => {
    const enabled = num(b.enKey, i === 1 ? 1 : 0) >= 0.5;
    return {
      slot: i, engine: b.engine, algoId: b.algoId, name: b.name, bypass: !enabled,
      mix: clamp01(num(b.mixKey, savedMix[i])),
      p1: clamp01(num(b.p1Key, 0) / (b.p1Scale || 1)), p2: clamp01(num(b.p2Key, 0.5)), chainTarget: -1, params: {},
    };
  });

  function buildFaceplateBridge(bayIdx, b) {
    const readNorm = (key) => {
      if (bayIdx === 0) {
        if (key === 'chorusType' || key === 'mode') return clamp01(num('chorus.mode', 0) / 7);
        if (key === 'rate') return clamp01(num('chorus.rate', 0.35));
        if (key === 'depth') return clamp01(num('chorus.depth', 0.45));
        return clamp01(num('chorus.mix', 0.20));
      }
      if (key === 'program' || key === 'revMode') return clamp01(num('reverb.program', 2) / 7);
      return clamp01(num('reverb.mix', 0.22));
    };
    const writeNorm = (key, val) => {
      const n = clamp01(val);
      if (bayIdx === 0) {
        if (key === 'chorusType' || key === 'mode') bridge.setParam?.('chorus.mode', Math.round(n * 7));
        else if (key === 'rate') bridge.setParam?.('chorus.rate', n);
        else if (key === 'depth') bridge.setParam?.('chorus.depth', n);
        else if (key === 'mix' || key === 'level') { bridge.setParam?.('chorus.enabled', n > 0.001 ? 1 : 0); bridge.setParam?.('chorus.mix', n); }
      } else {
        if (key === 'program' || key === 'revMode') bridge.setParam?.('reverb.program', Math.round(n * 7));
        else if (key === 'mix' || key === 'level') { bridge.setParam?.('reverb.enabled', n > 0.001 ? 1 : 0); bridge.setParam?.('reverb.mix', n); }
      }
    };
    return {
      getDescriptor: () => ({ algoId: b.algoId, name: b.name }),
      getSlotAlgoId: () => b.algoId,
      getParam: readNorm, setParam: writeNorm,
      getSlotParam: (_idx, key) => readNorm(key), setSlotParam: (_idx, key, val) => writeNorm(key, val),
      isBypassed: () => num(b.enKey, 0) < 0.5,
      muteSendBus: (_idx, muted) => toggleBypass(bayIdx, muted),
    };
  }

  const toggleBypass = (bayIdx, nextBypass) => {
    const b = S760_BAYS[bayIdx];
    if (!b) return;
    bridge.setParam?.(b.enKey, nextBypass ? 0 : 1);
    sync();
  };

  const openFaceplate = (bayIdx) => {
    const b = S760_BAYS[bayIdx];
    if (!b) return;
    if (!faceplate) faceplate = new FxFaceplateModal({ locale: getLocale() });
    faceplate.open(bayIdx, b.algoId, b.name, buildFaceplateBridge(bayIdx, b));
  };

  const openTopology = () => {
    if (!topoModal) {
      topoModal = new MultiBusFxRackModal({
        inputMode: 'single', enableSidechainConfig: false, locale: getLocale(),
        initialTopology: 0, initialSendTargets: [0, 1, -1, -1],
        getRackSlots: readSlots, onOpenFaceplate: openFaceplate,
        bridge: { setTopology: () => {}, setBusMute: (i, m) => toggleBypass(i, m) },
      });
    }
    topoModal.toggle();
  };

  function mount(hostEl) {
    if (!hostEl) return;
    panel = new FxRackChassisPanel(hostEl, {
      orientation: 'horizontal', slotCount: 2, collapsible: true, initialCollapsed: true,
      collapsedLabel: 'ROLAND S-760 CHORUS / REVERB',
      inputMode: 'single', lockedSlots: true, showTopology: true, locale: getLocale(),
      getSlots: readSlots, onOpenTopology: openTopology, onOpenFaceplate: openFaceplate, onToggleBypass: toggleBypass,
      onMixChange: (bayIdx, mix01) => {
        const b = S760_BAYS[bayIdx];
        if (!b) return;
        const m = clamp01(mix01);
        if (m > 0.01) savedMix[bayIdx] = m;
        bridge.setParam?.(b.enKey, 1);
        bridge.setParam?.(b.mixKey, m);
      },
    });
  }

  function sync() { panel?.setSlots?.(readSlots()); }
  return {
    mount, sync, openTopology,
    toggle: () => panel?.toggleCollapsed?.(),
    setLocale: (loc) => { panel?.setLocale?.(loc); faceplate?.setLocale?.(loc); topoModal?.setLocale?.(loc); },
    destroy: () => { faceplate?.destroy?.(); faceplate = null; topoModal?.destroy?.(); topoModal = null; panel?.destroy?.(); panel = null; },
  };
}
