import '@abdsynths/shared/components/BankManager/unifiedBank.css';
import {
  UnifiedBankModal, createWorkspacePropertiesSaver, decodeAbdbankForRegistry, ensureWorkspaceGate,
} from '@abdsynths/shared/components/BankManager/index.js';
import { createWorkspaceStorageDriver } from '@abdsynths/shared/utils/BanksStorage/index.js';
import { encodeCoverToWebpDataUrl, scanWorkspace, storeCoverDataUrl } from '@abdsynths/bank-manager-workspace';
import { t } from '../i18n/index.js';

export const S760_SCOPE_MODELS = ['abdrs760', 'abd-rs760', 'roland-s760', 'roland-s7xx', 'abd-mcx0x'];
export const S760_CATALOG = [
  { modelId: 'abdrs760', modelName: 'ABDRS760', brand: 'ABDSynths' },
  { modelId: 'roland-s760', modelName: 'Roland S-760 / S-7xx', brand: 'Roland' },
  { modelId: 'abd-mcx0x', modelName: 'ABDMCX0X', brand: 'ABDSynths' },
];

const s760Registry = {
  async decodeFile(bytes, hints) {
    return decodeAbdbankForRegistry(bytes, hints, 'abdrs760', 'S-760');
  },
};

export function openS760UnifiedBankModal({ bridge, locale = 'es', onClose } = {}) {
  const storageDriver = createWorkspaceStorageDriver({});
  let modal = null, workspaceRoot = '', mountedBankRel = '';
  const buildBuiltIns = () => [{
    relPath: 'builtin:s760_factory', id: 's760-factory', name: 'Roland S-760 Factory Init (4 Patches)',
    bankName: 'Roland S-760 Factory Init (4 Patches)', brand: 'Roland / ABDSynths', modelId: 'abdrs760', modelName: 'ABDRS760',
    kind: 'Banks', origin: 'factory', author: 'Roland S-760', presetCount: (bridge?.getFactoryPresetMeta?.() || []).length || 4, coverDataUrl: './assets/models/roland-s7xx.webp',
    presets: (bridge?.getFactoryPresetMeta?.() || []).map((p, idx) => ({ index: idx, programIndex: p.index ?? idx, name: p.name || `Patch ${idx + 1}`, category: 'S-760' })),
  }];

  const refreshWorkspace = async () => {
    let cfg = await storageDriver.getConfig?.().catch(() => null);
    if (!cfg?.configured || !cfg?.banksRootDir || cfg?.exists === false) {
      cfg = await ensureWorkspaceGate({ storageDriver, locale, synthName: 'ABDRS760', onProvision: () => bridge?.rpc?.('bootstrapWorkspace', {}) });
      if (cfg?.configured !== true) return;
    }
    workspaceRoot = String(cfg?.banksRootDir || '').replace(/\\/g, '/').replace(/\/+$/, '');
    const result = await scanWorkspace({ driver: storageDriver, registry: s760Registry, scopeModels: S760_SCOPE_MODELS, modelCatalog: S760_CATALOG }).catch(() => ({ banks: [] }));
    const wsBanks = Array.isArray(result?.banks) ? result.banks : [];
    modal?.setWorkspaceData({ banks: wsBanks, builtInBanks: buildBuiltIns() });
  };

  modal = new UnifiedBankModal({
    modelId: 'abdrs760', locale, badge: 'S-760', title: t('modals.bankTitle'),
    size: 'xl', mode: 'modal', closedby: 'any', closeLabel: t('modals.close'),
    scopeModels: S760_SCOPE_MODELS, modelCatalog: S760_CATALOG, builtInBanks: buildBuiltIns(), banks: [],
    onRefresh: async () => refreshWorkspace(),
    ...createWorkspacePropertiesSaver({ storageDriver, defaultModelId: 'abdrs760', encodeCover: encodeCoverToWebpDataUrl, storeCoverDataUrl, onSaved: refreshWorkspace }),
    getBankPresets: async (bank) => {
      if (Array.isArray(bank?.presets) && bank.presets.length) return bank.presets;
      if (Array.isArray(bank?.presetNames) && bank.presetNames.length) {
        return bank.presetNames.map((name, idx) => ({ index: idx, programIndex: idx, name: String(name || `Patch ${idx + 1}`), category: 'S-760' }));
      }
      return bank?.isBuiltIn ? buildBuiltIns()[0].presets : [];
    },
    onLoadSlot: async (slot, slotIdx, bank) => {
      if (!slot) return false;
      const rel = String(bank?.relPath || '');
      if (bank && !bank.isBuiltIn && rel && !rel.startsWith('builtin:') && mountedBankRel !== rel) {
        if (bridge?.isNative && workspaceRoot) {
          await bridge?.rpc?.('mountBankFromFile', { filePath: `${workspaceRoot}/${rel.replace(/\\/g, '/').replace(/^\/+/, '')}` }).catch(() => {});
          mountedBankRel = rel;
        } else if (!bridge?.isNative && typeof bridge?.mountBankBinary === 'function') {
          const readRes = await storageDriver.readFile?.(rel, 'base64').catch(() => null);
          const b64 = typeof readRes === 'string' ? readRes : (readRes?.data || readRes?.content || readRes?.base64 || '');
          if (b64) {
            const binStr = atob(b64);
            const bytes = new Uint8Array(binStr.length);
            for (let i = 0; i < binStr.length; ++i) bytes[i] = binStr.charCodeAt(i);
            await bridge.mountBankBinary(bytes);
            mountedBankRel = rel;
          }
        }
      }
      const idx = Number.isFinite(Number(slot?.programIndex)) ? Number(slot.programIndex) : Number(slot?.index ?? slotIdx);
      if (Number.isFinite(idx)) { await bridge?.loadFactoryPreset?.(idx); return true; }
      return false;
    },
    onClose,
  });
  modal.open();
  void refreshWorkspace();
  return modal;
}
