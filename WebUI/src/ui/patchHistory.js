import { createHistoryManager } from '@abdsynths/shared/components';

export function createS760PatchHistory(bridge, { onRestored, onStatus } = {}) {
  const mgr = createHistoryManager({
    maxSteps: 50,
    coalesceMs: 350,
    serialize: (s) => (typeof s === 'string' ? s : JSON.stringify(s)),
    deserialize: (raw) => raw,
  });
  let restoring = false;
  mgr.init(bridge.getStateJson?.() || '{}', { resetBaseline: true });

  const unsubStatus = mgr.subscribe?.((st) => onStatus?.(st));
  const unsub = bridge.onStateChange?.((_snap, meta) => {
    if (restoring) return;
    mgr.push(bridge.getStateJson?.() || '{}', meta?.key || 'change', { key: meta?.key });
  });

  const applySnap = async (snap) => {
    if (!snap) return;
    restoring = true;
    try { await bridge.setStateJson?.(snap); onRestored?.(); }
    finally { restoring = false; onStatus?.(mgr.getStatus()); }
  };

  return {
    undo: () => { const prev = mgr.undo?.(); if (prev) void applySnap(prev); },
    redo: () => { const next = mgr.redo?.(); if (next) void applySnap(next); },
    destroy: () => { unsub?.(); unsubStatus?.(); },
  };
}

export function createS760CompareController(bridge, displayBus) {
  let savedA = null, activeB = false;
  return {
    toggle: (btn) => {
      if (!activeB) { savedA = bridge.getStateJson?.() || ''; activeB = true; }
      else if (savedA) { void bridge.setStateJson?.(savedA); activeB = false; }
      if (btn) btn.setAttribute('aria-pressed', String(activeB));
      displayBus?.showNotice?.('Compare', activeB ? 'Buffer B' : 'Buffer A');
    },
  };
}

export function randomizeS760Patch(bridge, displayBus) {
  const cut = Math.round(25 + Math.random() * 102);
  const res = Math.round(Math.random() * 80);
  bridge.setParam?.('cutoff', cut);
  bridge.setParam?.('resonance', res);
  bridge.setParam?.('chorus.mix', Math.round(Math.random() * 65) / 100);
  bridge.setParam?.('reverb.mix', Math.round(Math.random() * 65) / 100);
  displayBus?.showNotice?.('Randomize', `TVF ${cut}`);
}
