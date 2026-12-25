import { describe, expect, it } from 'vitest';
import fs from 'node:fs';
import path from 'node:path';
import { runStandaloneSynthCertification } from '@abdsynths/shared/standalone-host/certification';
import manifest from '../synth.manifest.json';
import { createS760Bridge } from '../WebUI/src/bridge/s760Bridge.js';
import { mountStandaloneS760 } from '../WebUI/src/main.js';

const ROOT = path.resolve(import.meta.dirname, '..');

runStandaloneSynthCertification({
  synthRoot: ROOT,
  manifest,
  createBridge: createS760Bridge,
  mountApp: mountStandaloneS760,
  sampleParamKey: 'chorus.mix',
  sampleParamValue: 0.42,
  expectedMinParams: 24,
  requireWasmBinary: true,
});

describe('ABDRS760 Domain Compliance', () => {
  it('enforces 0 color literals in standalone CSS', () => {
    const cssDir = path.join(ROOT, 'WebUI', 'src', 'styles');
    for (const name of fs.readdirSync(cssDir)) {
      if (!name.endsWith('.css')) continue;
      expect(fs.readFileSync(path.join(cssDir, name), 'utf8')).not.toMatch(/#[0-9a-fA-F]{3,8}\b|rgba?\(|hsla?\(/);
    }
  });

  it('includes boot splash and MultiBusFxRackModal', () => {
    expect(fs.readFileSync(path.join(ROOT, 'WebUI/index.html'), 'utf8')).toContain('abd-boot-splash');
    expect(fs.readFileSync(path.join(ROOT, 'WebUI/src/ui/s760FxRack.js'), 'utf8')).toContain('MultiBusFxRackModal');
  });
});
