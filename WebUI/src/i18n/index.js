const DICT = {
  es: {
    'navbar.aboutTitle': 'ABDRS760',
    'navbar.aboutSubtitle': 'Roland S-760 / S-7xx Digital Sampler',
    'navbar.initPatch': 'Inicializar Patch',
    'navbar.undo': 'Deshacer',
    'navbar.redo': 'Rehacer',
    'navbar.compare': 'Compare A/B',
    'navbar.randomize': 'Aleatorizar',
    'navbar.panic': 'Pánico (All Notes Off)',
    'navbar.bankManager': 'Gestor de Bancos',
    'hud.hwScan': 'HW Scan', 'hud.audioIdle': 'Inactivo', 'hud.audioReady': '48 kHz',
    'hud.voices': 'Voces', 'hud.midi': 'MIDI', 'hud.light': 'Claro', 'hud.dark': 'Oscuro',
    'lcd.prev': 'Anterior', 'lcd.next': 'Siguiente', 'lcd.init': 'INIT', 'lcd.fx': 'FX', 'lcd.bank': 'BANCOS', 'lcd.panic': 'PANIC', 'lcd.rnd': 'RND',
    'modals.bankTitle': 'Gestor de Bancos (CAS) — Roland S-760', 'modals.close': 'Cerrar',
    'modals.probeTitle': 'ABDRS760 — Sonda de Diagnóstico', 'modals.probeEnable': 'Inyectar tono de prueba 440 Hz (-12 dBFS)',
  },
  en: {
    'navbar.aboutTitle': 'ABDRS760',
    'navbar.aboutSubtitle': 'Roland S-760 / S-7xx Digital Sampler',
    'navbar.initPatch': 'Init Patch',
    'navbar.undo': 'Undo',
    'navbar.redo': 'Redo',
    'navbar.compare': 'Compare A/B',
    'navbar.randomize': 'Randomize',
    'navbar.panic': 'Panic (All Notes Off)',
    'navbar.bankManager': 'Bank Manager',
    'hud.hwScan': 'HW Scan', 'hud.audioIdle': 'Idle', 'hud.audioReady': '48 kHz',
    'hud.voices': 'Voices', 'hud.midi': 'MIDI', 'hud.light': 'Light', 'hud.dark': 'Dark',
    'lcd.prev': 'Prev', 'lcd.next': 'Next', 'lcd.init': 'INIT', 'lcd.fx': 'FX', 'lcd.bank': 'BANKS', 'lcd.panic': 'PANIC', 'lcd.rnd': 'RND',
    'modals.bankTitle': 'Bank Manager (CAS) — Roland S-760', 'modals.close': 'Close',
    'modals.probeTitle': 'ABDRS760 — Diagnostic Probe', 'modals.probeEnable': 'Inject 440 Hz test tone (-12 dBFS)',
  },
};

let activeLocale = 'es';
export const getLocale = () => activeLocale;
export function initI18n(loc) { activeLocale = loc === 'en' ? 'en' : 'es'; return activeLocale; }
export const t = (key) => DICT[activeLocale]?.[key] || DICT.en[key] || key;
