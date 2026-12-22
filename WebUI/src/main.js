import { createNoticeService, createStandaloneSynthShell, createThemeManager, ensureWorkspaceGate, getThemeFamily } from '@abdsynths/shared/components';
import { openHardwareMidiModal } from '@abdsynths/shared/components/BankManager/index.js';
import rolandS760Contract from '@abdsynths/shared/contracts/roland_s760.json';
import { createWorkspaceStorageDriver } from '@abdsynths/shared/utils/BanksStorage/index.js';
import { RolandS7xxEnginePanel } from '@abdsynths/shared/components/synth-engines';
import { createDisplayStateBus } from '@abdsynths/shared/components/unit-kit';
import { createS760Bridge } from './bridge/s760Bridge.js';
import { getLocale, initI18n, t } from './i18n/index.js';
import { buildS760NavMenus, createNavRightHud } from './ui/s760NavSetup.js';
import { mountTopLcdBar } from './ui/topLcdBar.js';
import { createS760FxRackController } from './ui/s760FxRack.js';
import { mountStandaloneKeyboard } from './ui/keyboardMount.js';
import { openS760UnifiedBankModal } from './ui/s760BankModal.js';
import { createS760ToolsController } from './ui/s760ToolsModals.js';
import { createS760CompareController, createS760PatchHistory, randomizeS760Patch } from './ui/patchHistory.js';
import '@abdsynths/midi-keyb/keyboard.css';
import '@abdsynths/shared/styles';
import './styles/s760-standalone.css';

export async function mountStandaloneS760(rootEl, options = {}) {
  const bridge = options.bridge || createS760Bridge();
  let locale = initI18n(options.locale || getLocale());
  if (bridge.isNative) {
    const gate = await ensureWorkspaceGate({
      synthName: 'ABDRS760', locale, storageDriver: createWorkspaceStorageDriver({}),
      onProvision: () => bridge.rpc('bootstrapWorkspace', {}),
    });
    if (gate?.configured !== true) return null;
  }

  const themeMgr = createThemeManager({ defaultFamily: 's760', familyStorageKey: 'abdrs760.themeFamily', schemeStorageKey: 'abdrs760.polarity' });
  let polarity = options.initialPolarity || themeMgr.getRenderedScheme();
  let activeFamily = themeMgr.getFamily();
  const displayBus = createDisplayStateBus({ idleTitle: bridge.getPresetName?.() || 'Init S7xx Patch' });
  const compareCtrl = createS760CompareController(bridge, displayBus);
  let panel = null, shell = null, kbd = null, topLcd = null, compareBtn = null, patchHistory = null;
  let rafId = 0, pendingPeaks = null, hardwareReady = false;
  const fxRack = createS760FxRackController(bridge, () => locale);
  const toolsModals = createS760ToolsController(bridge, {
    getLocale: () => locale, getPolarity: () => polarity, getFamily: () => activeFamily,
    onLocaleChange: setLocaleAll, onSchemeChange: (sch) => applyTheme(activeFamily, sch), onThemeFamilyChange: (fam) => applyTheme(fam, polarity),
  });
  const setNavMenus = () => shell?.navBar?.setMenus?.(buildS760NavMenus({ bulkEnabled: hardwareReady }));

  const hud = createNavRightHud(polarity, locale, {
    onUndo: () => patchHistory?.undo(), onRedo: () => patchHistory?.redo(),
    onInitAudio: () => { void bridge.initAudio(); }, onRouteMode: (m) => { bridge.setRouteMode(m); hud.setRouteMode(m); },
    onScanHardware: () => void openHardwareMidiModal({ contracts: [rolandS760Contract], locale, onStatusChange: (st) => { hardwareReady = Boolean(st?.connected); hud.setHardwareStatus({ connected: hardwareReady, portName: st?.deviceName || '' }); setNavMenus(); } }),
    onToggleTheme: () => applyTheme(activeFamily, polarity === 'dark' ? 'light' : 'dark'),
    onToggleLocale: () => setLocaleAll(locale === 'es' ? 'en' : 'es'),
  });
  patchHistory = createS760PatchHistory(bridge, { onRestored: () => { panel?.syncFromBridge?.(); topLcd?.sync?.(); }, onStatus: (st) => hud.setHistoryStatus(st) });

  function applyTheme(nextFam, nextPol) {
    if (nextFam) themeMgr.setFamily(nextFam);
    if (nextPol === 'light' || nextPol === 'dark') themeMgr.setScheme(nextPol);
    activeFamily = themeMgr.getFamily(); polarity = themeMgr.getRenderedScheme();
    const id = themeMgr.apply(polarity);
    if (shell) { shell.themeFamily = activeFamily; shell.applyTheme(id); }
    hud.setPolarity(polarity);
    shell?.navBar?.setActiveValues?.({ ...(shell.navBar.options.activeValues || {}), setThemeFamily: activeFamily, switchLocale: locale });
  }

  function setLocaleAll(nextLoc) {
    locale = initI18n(nextLoc);
    hud.setLocale(locale); panel?.setLocale?.(locale); topLcd?.setLocale?.(locale); kbd?.setLocale?.(locale); toolsModals.setLocale(locale); fxRack.setLocale(locale);
    if (compareBtn) compareBtn.textContent = t('navbar.compare');
    if (shell?.navBar) { shell.navBar.setLocale(locale); setNavMenus(); shell.navBar.setActiveValues?.({ ...(shell.navBar.options.activeValues || {}), setThemeFamily: activeFamily, switchLocale: locale }); }
  }

  const handleAction = (action, value) => {
    if (action === 'undo') patchHistory?.undo();
    else if (action === 'redo') patchHistory?.redo();
    else if (action === 'initPatch') bridge.loadFactoryPreset(0);
    else if (action === 'panic') bridge.allNotesOff();
    else if (action === 'compare') compareCtrl.toggle(compareBtn);
    else if (action === 'randomize') randomizeS760Patch(bridge, displayBus);
    else if (action === 'tabFx') fxRack.toggle();
    else if (action === 'openFxTopology') fxRack.openTopology();
    else if (action === 'openUnifiedBankManager') openS760UnifiedBankModal({ bridge, locale });
    else if (action === 'openArpeggiator') toolsModals.openArpeggiator();
    else if (action === 'openPianoRoll') toolsModals.openPianoRoll();
    else if (action === 'openMpcPads') toolsModals.openMpcPads();
    else if (action === 'openMidiEffects') toolsModals.openMidiEffects();
    else if (action === 'openMidiLearn') toolsModals.openMidiLearn?.();
    else if (action === 'openMidiMonitor') toolsModals.openMidiMonitor();
    else if (action === 'diagnosticProbe') toolsModals.openDiagnosticProbe();
    else if (action === 'openScope') toolsModals.openScope();
    else if (action === 'audioMidiSettings') void toolsModals.openSettings();
    else if (action === 'scanHardware' || action === 'sendBulkDump' || action === 'fetchBulkDump') hud.el.querySelector('[data-el="hw-scan"]')?.click();
    else if (action === 'togglePolarity') applyTheme(activeFamily, polarity === 'dark' ? 'light' : 'dark');
    else if (action === 'setThemeFamily' && value) applyTheme(value, polarity);
    else if (action === 'switchLocale' && value) setLocaleAll(value);
    else if (action === 'toggleKeyboard') document.querySelector('#piano-keyboard .kbd-collapse-btn')?.click();
  };

  const fm = getThemeFamily(activeFamily) || getThemeFamily('s760') || getThemeFamily('ms2000');
  shell = createStandaloneSynthShell(rootEl, {
    unitId: 'abdrs760', themeFamily: activeFamily, initialTheme: polarity === 'light' ? fm.lightId : fm.darkId, initialPolarity: polarity, viewMode: 'unified',
    navBar: {
      brand: { title: 'ABDRS760', subtitle: 'ROLAND S-760 / S-7XX DIGITAL SAMPLER' }, brandPosition: 'tabs', locale, menus: buildS760NavMenus(), rightSlot: hud.el, enableGlobalShortcuts: true,
      activeValues: { setThemeFamily: activeFamily, switchLocale: locale },
      aboutDialog: { appName: t('navbar.aboutTitle'), subtitle: t('navbar.aboutSubtitle'), version: '0.1.0', repo: 'ajabadia/ABDRS760', imageSrc: './assets/models/roland-s7xx.webp' },
      onAction: handleAction,
    },
    onThemeChange: (id, pol) => { document.body?.setAttribute('data-theme', id); hud.setPolarity(pol); },
  });
  applyTheme(activeFamily, polarity);
  shell.bodyEl.classList.add('s760-body', 'abd-theme-bg');
  topLcd = mountTopLcdBar(shell.topStripEl, bridge, { onAction: handleAction, displayBus });
  createNoticeService({ host: shell.topStripEl, t });
  panel = new RolandS7xxEnginePanel(shell.bodyEl, bridge, { locale, showHeaderBar: false, showTabBar: false, displayBus });
  compareBtn = document.createElement('button'); compareBtn.type = 'button'; compareBtn.className = 'abd-engine-btn';
  compareBtn.setAttribute('aria-pressed', 'false'); compareBtn.textContent = t('navbar.compare');
  compareBtn.addEventListener('click', () => compareCtrl.toggle(compareBtn));
  topLcd?.mountTelemetry({ compareBtn });
  const fxHost = document.createElement('div'); fxHost.id = 's760-fx-rack-host';
  shell.keyboardEl?.parentElement?.insertBefore(fxHost, shell.keyboardEl);
  fxRack.mount(fxHost);
  kbd = mountStandaloneKeyboard(shell.keyboardEl, bridge, { locale, onNoteInput: (n, down, v) => toolsModals.handleKeyboardNote(n, down, v) });

  const unsubs = [
    bridge.onStateChange?.(() => { topLcd?.sync(); fxRack.sync(); }),
    bridge.onAudioStatus?.((st, d) => hud.setAudioStatus(st, d)),
    bridge.onMidiActivity?.((m) => hud.midiLed?.pulse(m)),
    bridge.onTelemetry?.((tel) => {
      hud.voicesPill.setValue(`${tel.activeVoices ?? 0}/32`);
      pendingPeaks = [tel.peakL ?? 0, tel.peakR ?? 0];
      if (!rafId && typeof requestAnimationFrame === 'function') rafId = requestAnimationFrame(() => { rafId = 0; if (pendingPeaks) hud.vuMeter.setLevels(pendingPeaks[0], pendingPeaks[1]); });
    }),
  ];
  const prevSettingsFn = typeof window !== 'undefined' ? window.__ABD_BRIDGE__?.openAudioMidiSettings : undefined;
  if (typeof window !== 'undefined' && window.__ABD_BRIDGE__) window.__ABD_BRIDGE__.openAudioMidiSettings = () => void toolsModals.openSettings();
  if (typeof document !== 'undefined') document.getElementById('abd-standalone-am-btn')?.remove();
  const onFirstGesture = () => { if (!bridge.isNative) void bridge.initAudio?.(); };
  if (typeof window !== 'undefined' && !bridge.isNative) { ['pointerdown', 'keydown'].forEach((ev) => window.addEventListener(ev, onFirstGesture, { once: true, capture: true })); }
  shell.registerCleanup(() => {
    if (rafId && typeof cancelAnimationFrame === 'function') cancelAnimationFrame(rafId);
    if (typeof window !== 'undefined') { ['pointerdown', 'keydown'].forEach((ev) => window.removeEventListener(ev, onFirstGesture, { capture: true })); if (window.__ABD_BRIDGE__ && prevSettingsFn !== undefined) window.__ABD_BRIDGE__.openAudioMidiSettings = prevSettingsFn; }
    unsubs.forEach((u) => u?.()); fxRack.destroy(); toolsModals.destroy(); patchHistory.destroy(); topLcd?.destroy?.(); panel?.destroy?.(); kbd?.destroy?.(); hud.destroy(); themeMgr.destroy(); displayBus.destroy();
    if (!options.bridge) bridge.destroy?.();
  });
  toolsModals.startMidiLearn?.(); document.body?.classList.add('is-ready');
  return { shell, panel, bridge, kbd, destroy: () => shell.destroy() };
}
if (typeof document !== 'undefined' && document.getElementById('app')) void mountStandaloneS760(document.getElementById('app'));
