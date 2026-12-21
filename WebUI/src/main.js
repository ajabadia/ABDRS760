import { createNoticeService, createStandaloneSynthShell, createThemeManager, ensureWorkspaceGate, getThemeFamily, buildStandardHardwareSubmenu } from '@abdsynths/shared/components';
import { openHardwareMidiModal } from '@abdsynths/shared/components/BankManager/index.js';
import { createWorkspaceStorageDriver } from '@abdsynths/shared/utils/BanksStorage/index.js';
import { RolandS7xxEnginePanel } from '@abdsynths/shared/components/synth-engines';
import { createDisplayStateBus } from '@abdsynths/shared/components/unit-kit';
import { createS760Bridge } from './bridge/s760Bridge.js';
import { getLocale, initI18n, t } from './i18n/index.js';
import { mountTopLcdBar } from './ui/topLcdBar.js';
import { openS760UnifiedBankModal } from './ui/s760BankModal.js';
import '@abdsynths/midi-keyb/keyboard.css';
import '@abdsynths/shared/styles';
import './styles/s760-standalone.css';

function buildMenus(bulkEnabled = false) {
  return [
    { id: 'file', label: 'File', labelEs: 'Archivo', items: [
      { label: 'Bank Manager...', labelEs: 'Gestor de Bancos...', action: 'openUnifiedBankManager' },
      { label: 'Init Patch', labelEs: 'Inicializar Patch', action: 'initPatch' },
    ] },
    { id: 'tools', label: 'Tools', labelEs: 'Herramientas', items: [
      buildStandardHardwareSubmenu({ modelLabel: 'Roland S-760', bulkEnabled }),
      { label: 'Panic (All Notes Off)', labelEs: 'Pánico (All Notes Off)', action: 'panic' },
    ] },
  ];
}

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

  const themeMgr = createThemeManager({ defaultFamily: 'ms2000', familyStorageKey: 'abdrs760.themeFamily', schemeStorageKey: 'abdrs760.polarity' });
  let polarity = options.initialPolarity || themeMgr.getRenderedScheme();
  let activeFamily = themeMgr.getFamily();
  const displayBus = createDisplayStateBus({ idleTitle: bridge.getPresetName?.() || 'Init S7xx Patch' });
  let shell = null, topLcd = null, panel = null;

  const openHwModal = () => void openHardwareMidiModal({ contracts: [], locale });
  const handleAction = (action) => {
    if (action === 'initPatch') void bridge.loadFactoryPreset(0);
    else if (action === 'panic') bridge.allNotesOff();
    else if (action === 'openUnifiedBankManager') openS760UnifiedBankModal({ bridge, locale });
    else if (action === 'scanHardware' || action === 'sendBulkDump' || action === 'fetchBulkDump') openHwModal();
  };

  const fm = getThemeFamily(activeFamily) || getThemeFamily('ms2000');
  shell = createStandaloneSynthShell(rootEl, {
    unitId: 'abdrs760', themeFamily: activeFamily, initialTheme: polarity === 'light' ? fm.lightId : fm.darkId, initialPolarity: polarity, viewMode: 'unified',
    navBar: {
      brand: { title: 'ABDRS760', subtitle: 'ROLAND S-760 / S-7XX DIGITAL SAMPLER' }, brandPosition: 'tabs', locale, menus: buildMenus(false), enableGlobalShortcuts: true,
      aboutDialog: { appName: t('navbar.aboutTitle'), subtitle: t('navbar.aboutSubtitle'), version: '0.1.0', repo: 'ajabadia/ABDRS760', imageSrc: './assets/models/roland-s7xx.webp' },
      onAction: handleAction,
    },
    onThemeChange: (id, pol) => { document.body?.setAttribute('data-theme', id); polarity = pol; },
  });
  shell.bodyEl.classList.add('s760-body', 'abd-theme-bg');
  topLcd = mountTopLcdBar(shell.topStripEl, bridge, { onAction: handleAction, displayBus });
  createNoticeService({ host: shell.topStripEl, t });
  panel = new RolandS7xxEnginePanel(shell.bodyEl, bridge, { locale, showHeaderBar: false, showPresetsTab: false });
  const unsub = bridge.onStateChange?.(() => topLcd?.sync());
  shell.registerCleanup(() => { unsub?.(); topLcd?.destroy?.(); panel?.destroy?.(); themeMgr.destroy(); displayBus.destroy(); bridge.destroy?.(); });
  document.body?.classList.add('is-ready');
  return { shell, panel, bridge, destroy: () => shell.destroy() };
}

if (typeof document !== 'undefined' && document.getElementById('app')) void mountStandaloneS760(document.getElementById('app'));
