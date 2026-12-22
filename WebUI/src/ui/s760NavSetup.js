import {
  CompactStereoVu, NAV_REDO_SVG, NAV_UNDO_SVG,
  buildStandardHardwareSubmenu, buildStandardHelpMenu, buildStandardViewMenu,
  createKitStatusPill, createMidiActivityLed,
} from '@abdsynths/shared/components';
import { t } from '../i18n/index.js';

export function buildS760NavMenus({ bulkEnabled = false } = {}) {
  return [
    {
      name: 'File', nameEs: 'Archivo',
      items: [
        { label: 'Init Patch', labelEs: 'Inicializar Patch', action: 'initPatch', shortcut: 'Ctrl+N' },
        { separator: true },
        { label: 'Bank Manager (CAS)...', labelEs: 'Gestor de Bancos (CAS)...', action: 'openUnifiedBankManager', shortcut: 'Ctrl+B' },
      ],
    },
    {
      name: 'Edit', nameEs: 'Editar',
      items: [
        { label: 'Undo', labelEs: 'Deshacer', action: 'undo', shortcut: 'Ctrl+Z' },
        { label: 'Redo', labelEs: 'Rehacer', action: 'redo', shortcut: 'Ctrl+Y' },
        { separator: true },
        { label: 'Compare A/B', labelEs: 'Comparar A/B', action: 'compare', shortcut: 'Ctrl+Shift+B' },
        { label: 'Randomize Sound', labelEs: 'Aleatorizar Sonido', action: 'randomize', shortcut: 'Ctrl+Shift+R' },
        { separator: true },
        { label: 'Panic (All Notes Off)', labelEs: 'Panic (All Notes Off)', action: 'panic', shortcut: 'Ctrl+Q' },
      ],
    },
    {
      name: 'Tools', nameEs: 'Herramientas',
      items: [
        buildStandardHardwareSubmenu({ deviceLabel: 'Roland S-760 / S-7xx', bulkEnabled }),
        { separator: true },
        { label: 'Arpeggiator (Groove)...', labelEs: 'Arpegiador (Groove)...', action: 'openArpeggiator', shortcut: 'Ctrl+Shift+A' },
        { label: 'Piano Roll (Sequencer)...', labelEs: 'Piano Roll (Secuenciador)...', action: 'openPianoRoll', shortcut: 'Ctrl+P' },
        { label: '16 Pads (MPC 4x4)...', labelEs: 'Matriz 16 Pads (MPC 4x4)...', action: 'openMpcPads', shortcut: 'Ctrl+Shift+P' },
        { label: 'MIDI Effects (6 Modules)...', labelEs: 'Efectos MIDI (6 Módulos)...', action: 'openMidiEffects', shortcut: 'Ctrl+Shift+M' },
        { label: 'MIDI Learn...', labelEs: 'MIDI Learn...', action: 'openMidiLearn', shortcut: 'Ctrl+L' },
        { label: 'FX Topology & Routing...', labelEs: 'Topología y Enrutado FX...', action: 'openFxTopology' },
        { separator: true },
        { label: 'Diagnostic Probe', labelEs: 'Sonda de Diagnóstico', action: 'diagnosticProbe' },
        { label: 'Oscilloscope (Scope)...', labelEs: 'Osciloscopio (Scope)...', action: 'openScope' },
        { label: 'MIDI Monitor...', labelEs: 'Monitor MIDI...', action: 'openMidiMonitor', shortcut: 'Ctrl+Shift+L' },
        { separator: true },
        { label: 'Audio & MIDI Settings', labelEs: 'Ajustes Audio y MIDI', action: 'audioMidiSettings', shortcut: 'Ctrl+,' },
      ],
    },
    buildStandardViewMenu({ toggleKeyboard: true }),
    buildStandardHelpMenu({ aboutLabel: 'About ABDRS760...', aboutLabelEs: 'Acerca de ABDRS760...' }),
  ];
}

export function createNavRightHud(polarity, locale, cb = {}) {
  const el = document.createElement('div');
  el.className = 's760-nav-hud';

  const hwPill = createKitStatusPill(el, { label: 'HW', value: t('hud.hwScan'), hasLed: true, lit: false });
  hwPill.pillEl.classList.add('s760-clickable-pill');
  hwPill.pillEl.setAttribute('role', 'button'); hwPill.pillEl.setAttribute('tabindex', '0');
  hwPill.pillEl.dataset.el = 'hw-scan'; hwPill.pillEl.dataset.navPriority = '5';
  hwPill.pillEl.addEventListener('click', () => cb.onScanHardware?.());

  const audioPill = createKitStatusPill(el, { label: 'WASM', value: t('hud.audioIdle'), hasLed: true, lit: false });
  audioPill.pillEl.classList.add('s760-clickable-pill');
  audioPill.pillEl.setAttribute('role', 'button'); audioPill.pillEl.setAttribute('tabindex', '0');
  audioPill.pillEl.dataset.el = 'audio-enable'; audioPill.pillEl.dataset.navPriority = '6';
  audioPill.pillEl.addEventListener('click', () => cb.onInitAudio?.());

  const voicesPill = createKitStatusPill(el, { label: t('hud.voices'), value: '0/32', hasLed: false, lit: true });
  voicesPill.pillEl.dataset.navPriority = '1';

  const vuHost = document.createElement('div'); vuHost.className = 's760-hud-vu'; vuHost.dataset.navPriority = '4';
  el.appendChild(vuHost);
  const vuMeter = new CompactStereoVu(vuHost, { showModal: true, title: 'Stereo VU' });

  const midiLed = createMidiActivityLed(el, { label: t('hud.midi'), holdMs: 90, ariaLabel: t('hud.midi') });
  midiLed.element.dataset.navPriority = '2';

  const routeGroup = document.createElement('div'); routeGroup.className = 's760-route-group'; routeGroup.dataset.navPriority = '3';
  const routeBtns = ['INT', 'EXT', 'A+B'].map((m) => {
    const b = document.createElement('button'); b.type = 'button'; b.className = 's760-route-btn';
    b.textContent = m; b.setAttribute('aria-pressed', String(m === 'INT'));
    b.addEventListener('click', () => cb.onRouteMode?.(m));
    routeGroup.appendChild(b);
    return { m, b };
  });
  el.appendChild(routeGroup);

  const mkNavBtn = (cls, dEl, prio, html, aria, onClick) => {
    const b = document.createElement('button'); b.type = 'button'; b.className = cls;
    b.dataset.el = dEl; b.dataset.navPriority = String(prio); b.innerHTML = html;
    b.setAttribute('aria-label', aria); b.title = aria; b.addEventListener('click', onClick);
    el.appendChild(b); return b;
  };
  const undoBtn = mkNavBtn('abd-engine-btn', 'undo-btn', 7, NAV_UNDO_SVG, t('navbar.undo'), () => cb.onUndo?.());
  undoBtn.disabled = true;
  const redoBtn = mkNavBtn('abd-engine-btn', 'redo-btn', 7, NAV_REDO_SVG, t('navbar.redo'), () => cb.onRedo?.());
  redoBtn.disabled = true;
  const polBtn = mkNavBtn('abd-engine-btn', 'theme-toggle', 8, polarity === 'dark' ? t('hud.light') : t('hud.dark'), 'Theme', () => cb.onToggleTheme?.());
  const locBtn = mkNavBtn('abd-engine-btn', 'locale-toggle', 9, locale.toUpperCase(), 'Language', () => cb.onToggleLocale?.());

  let curPol = polarity;
  return {
    el, voicesPill, vuMeter, midiLed,
    setAudioStatus: (st, detail) => { const on = st === 'ready' || st === 'running'; audioPill.setLit(on); audioPill.setValue(detail || (on ? t('hud.audioReady') : t('hud.audioIdle'))); },
    setHardwareStatus: ({ connected, portName } = {}) => { hwPill.setLit(Boolean(connected)); hwPill.setValue(connected ? (portName || 'S-760').slice(0, 12) : t('hud.hwScan')); },
    setRouteMode: (mode) => routeBtns.forEach(({ m, b }) => b.setAttribute('aria-pressed', String(m === mode))),
    setHistoryStatus: ({ canUndo, canRedo } = {}) => { undoBtn.disabled = !canUndo; redoBtn.disabled = !canRedo; },
    setPolarity: (p) => { curPol = p; polBtn.textContent = p === 'dark' ? t('hud.light') : t('hud.dark'); },
    setLocale: (loc) => { locBtn.textContent = loc.toUpperCase(); voicesPill.setLabel?.(t('hud.voices')); polBtn.textContent = curPol === 'dark' ? t('hud.light') : t('hud.dark'); },
    destroy: () => { vuMeter?.destroy?.(); midiLed?.destroy?.(); },
  };
}
