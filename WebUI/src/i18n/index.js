const DICT = {
  es: {
    'navbar.aboutTitle': 'ABDRS760',
    'navbar.aboutSubtitle': 'Roland S-760 / S-7xx Digital Sampler',
    'navbar.initPatch': 'Inicializar Patch',
    'navbar.panic': 'Pánico (All Notes Off)',
    'navbar.bankManager': 'Gestor de Bancos',
    'lcd.prev': 'Anterior', 'lcd.next': 'Siguiente', 'lcd.init': 'INIT', 'lcd.bank': 'BANCOS', 'lcd.panic': 'PANIC',
    'modals.bankTitle': 'Gestor de Bancos (CAS) — Roland S-760',
    'modals.close': 'Cerrar',
  },
  en: {
    'navbar.aboutTitle': 'ABDRS760',
    'navbar.aboutSubtitle': 'Roland S-760 / S-7xx Digital Sampler',
    'navbar.initPatch': 'Init Patch',
    'navbar.panic': 'Panic (All Notes Off)',
    'navbar.bankManager': 'Bank Manager',
    'lcd.prev': 'Prev', 'lcd.next': 'Next', 'lcd.init': 'INIT', 'lcd.bank': 'BANKS', 'lcd.panic': 'PANIC',
    'modals.bankTitle': 'Bank Manager (CAS) — Roland S-760',
    'modals.close': 'Close',
  },
};

let activeLocale = 'es';
export const getLocale = () => activeLocale;
export function initI18n(loc) { activeLocale = loc === 'en' ? 'en' : 'es'; return activeLocale; }
export const t = (key) => DICT[activeLocale]?.[key] || DICT.en[key] || key;
