import { describe, expect, it } from 'vitest';
import fs from 'node:fs';
import path from 'node:path';

const root = path.resolve(__dirname, '..');
const read = (rel) => fs.readFileSync(path.join(root, rel), 'utf8');

describe('ABDRS760 suite compliance', () => {
  it('has mandatory root docs', () => {
    for (const f of ['README.md', 'CHANGELOG.md', 'HANDOFF.md', 'ROADMAP.md']) {
      expect(fs.existsSync(path.join(root, f))).toBe(true);
    }
  });

  it('uses boot splash, WorkspaceGate, UnifiedBankModal and showPresetsTab: false', () => {
    expect(read('WebUI/index.html')).toContain('abd-boot-splash');
    const main = read('WebUI/src/main.js');
    expect(main).toContain('ensureWorkspaceGate');
    expect(main).toContain('showPresetsTab: false');
    expect(main).toContain('scanHardware');
    expect(main).toContain('sendBulkDump');
    expect(main).toContain('fetchBulkDump');
    expect(read('WebUI/src/ui/s760BankModal.js')).toContain('UnifiedBankModal');
  });

  it('has zero hardcoded color literals in standalone CSS', () => {
    const css = read('WebUI/src/styles/s760-standalone.css').replace(/\/\*[\s\S]*?\*\//g, '');
    expect(/#[0-9a-fA-F]{3,8}\b|\brgba?\(|\bhsla?\(/.test(css)).toBe(false);
  });

  it('keeps JS/CSS files under 200 lines', () => {
    for (const rel of ['WebUI/src/main.js', 'WebUI/src/bridge/s760Bridge.js', 'WebUI/src/ui/s760BankModal.js', 'WebUI/src/ui/topLcdBar.js', 'WebUI/src/styles/s760-standalone.css']) {
      const lines = read(rel).split('\n').length;
      expect(lines).toBeLessThan(200);
    }
  });
});
