import { createLcdPanel } from '@abdsynths/shared/components';
import { formatDisplayLines } from '@abdsynths/shared/components/unit-kit';
import { t } from '../i18n/index.js';

export function mountTopLcdBar(hostEl, bridge, callbacks = {}) {
  if (!hostEl) return null;
  const bar = document.createElement('div'); bar.className = 's760-top-lcd';
  const leftSlot = document.createElement('div'); leftSlot.className = 's760-lcd-left';
  const centerGroup = document.createElement('div'); centerGroup.className = 's760-lcd-center';
  const lcdHost = document.createElement('div'); lcdHost.className = 's760-lcd-screen'; lcdHost.setAttribute('aria-live', 'polite');
  const actionsStack = document.createElement('div'); actionsStack.className = 's760-lcd-actions';
  centerGroup.append(lcdHost, actionsStack);
  const navGroup = document.createElement('div'); navGroup.className = 's760-lcd-ops';
  bar.append(leftSlot, centerGroup, navGroup);
  hostEl.appendChild(bar);

  let busState = null;
  const lcd = createLcdPanel(lcdHost, {
    menu: [
      { label: 'PATCHES', sub: (bridge.listFactoryPresets?.() || []).map((name, idx) => ({ label: name.slice(0, 18), type: 'action', paramId: `PRESET:${idx}` })) },
      { label: 'TVF CUTOFF', sub: [{ label: 'CUTOFF', paramId: 'cutoff', min: 0, max: 127 }, { label: 'RESO', paramId: 'resonance', min: 0, max: 127 }] },
      { label: 'PANIC (ALL OFF)', type: 'action', paramId: 'PANIC' },
    ],
    lines: 2, widthChars: 20,
    idle: () => {
      if (busState && busState.kind !== 'idle') {
        const lines = formatDisplayLines(busState);
        return [String(lines.top || lines.mid || '').slice(0, 20), String(lines.bot || lines.mid || '').slice(0, 20)];
      }
      const cur = bridge.listFactoryPresets?.() || [];
      const idx = bridge.getPresetIndex?.() ?? 0;
      return [`S-760 P${String(idx + 1).padStart(2, '0')}/${String(Math.max(1, cur.length)).padStart(2, '0')}`, (bridge.getPresetName?.() || 'Init S7xx Patch').slice(0, 20)];
    },
    editValue: (item) => String(Math.round(bridge.getParam?.(item?.paramId) ?? 0)),
    hooks: {
      onEdit: (paramId, delta) => { bridge.setParam?.(paramId, Math.max(0, Math.min(127, Number(bridge.getParam?.(paramId) ?? 0) + delta))); lcd.repaint?.(); },
      onAction: (item) => {
        const pid = String(item?.paramId || '');
        if (pid === 'PANIC') bridge.allNotesOff?.();
        else if (pid.startsWith('PRESET:')) void bridge.loadFactoryPreset?.(Number(pid.split(':')[1]) || 0);
      },
    },
  });

  const stepPreset = (delta) => {
    const cur = bridge.listFactoryPresets?.() || [];
    if (!cur.length) return;
    void bridge.loadFactoryPreset?.(((bridge.getPresetIndex?.() ?? 0) + delta + cur.length) % cur.length);
    lcd.repaint?.();
  };
  const mkBtn = (label, aria, onClick) => {
    const b = document.createElement('button'); b.type = 'button'; b.className = 'abd-engine-btn';
    b.textContent = label; b.setAttribute('aria-label', aria); b.addEventListener('click', onClick); return b;
  };
  const btnPrev = mkBtn('<', t('lcd.prev'), () => stepPreset(-1));
  const btnNext = mkBtn('>', t('lcd.next'), () => stepPreset(1));
  const btnInit = mkBtn(t('lcd.init'), t('navbar.initPatch'), () => callbacks.onAction?.('initPatch'));
  const btnFx = mkBtn(t('lcd.fx'), 'FX Rack', () => callbacks.onAction?.('tabFx'));
  const btnBank = mkBtn(t('lcd.bank'), t('navbar.bankManager'), () => callbacks.onAction?.('openUnifiedBankManager'));
  const btnPanic = mkBtn(t('lcd.panic'), t('navbar.panic'), () => callbacks.onAction?.('panic'));
  const btnRnd = mkBtn(t('lcd.rnd'), t('navbar.randomize'), () => callbacks.onAction?.('randomize'));
  navGroup.append(btnPrev, btnNext, btnInit, btnFx, btnBank, btnPanic, btnRnd);

  const unsubBus = callbacks.displayBus?.subscribe?.((st) => { busState = st; lcd.repaint?.(); }) || null;
  return {
    el: bar,
    mountTelemetry: ({ compareBtn } = {}) => { if (compareBtn) actionsStack.appendChild(compareBtn); },
    sync: () => lcd.repaint?.(),
    setLocale: () => {
      btnPrev.setAttribute('aria-label', t('lcd.prev')); btnNext.setAttribute('aria-label', t('lcd.next'));
      btnInit.textContent = t('lcd.init'); btnFx.textContent = t('lcd.fx');
      btnBank.textContent = t('lcd.bank'); btnPanic.textContent = t('lcd.panic'); btnRnd.textContent = t('lcd.rnd');
    },
    destroy: () => { unsubBus?.(); lcd.destroy?.(); bar.remove(); },
  };
}
