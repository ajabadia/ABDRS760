import '@abdsynths/midi-keyb/keyboard.css';
import { createKeyboard } from '@abdsynths/midi-keyb';
import '@abdsynths/shared/styles';
import './styles/s760-standalone.css';

import { mountStandaloneSynthApp } from '@abdsynths/shared/standalone-host';
import { RolandS7xxEnginePanel } from '@abdsynths/shared/components/SynthEngines/RolandS7xx/index.js';
import rolandS760Contract from '@abdsynths/shared/contracts/roland_s760.json';
import manifest from '../../synth.manifest.json';
import { PARAMETERS_SPEC } from './contracts/registry.gen.js';
import { createS760Bridge } from './bridge/s760Bridge.js';
import * as i18n from './i18n/index.js';
import { createS760FxRackController } from './ui/s760FxRack.js';

export function mountStandaloneS760(rootEl, options = {}) {
  return mountStandaloneSynthApp(rootEl, {
    manifest,
    createBridge: createS760Bridge,
    createPanel: (el, br, opts) => new RolandS7xxEnginePanel(el, br, opts),
    createFxRack: createS760FxRackController,
    openBankModal: (opts) => import('./ui/s760BankModal.js').then((m) => m.openS760UnifiedBankModal(opts)),
    hardwareContract: rolandS760Contract,
    parameters: PARAMETERS_SPEC.parameters,
    i18n,
    maxVoices: 32,
    aboutRepo: 'ajabadia/ABDRS760',
    aboutVersion: '0.1.0',
    aboutImageSrc: './assets/models/roland-s7xx.webp',
    keyboardSpecs: {
      createKeyboardFn: (opts) => createKeyboard(opts),
      tuneSpec: { key: 'fineTuneCents', label: 'Fine', labelEs: 'Afin.', min: -50, max: 50, defaultValue: 0, bipolar: true },
      panSpec: { key: 'pan', label: 'Pan', labelEs: 'Pan', min: -1, max: 1, defaultValue: 0, bipolar: true },
      volumeSpec: { key: 'masterLevel', label: 'Level', labelEs: 'Volumen', min: 0, max: 1.5, defaultValue: 0.88 },
    },
    randomizeParams: [
      { key: 'tvfCutoffHz', min: 400, max: 16000, step: 1 },
      { key: 'tvfResonance', min: 0, max: 0.75, step: 0.01 },
      { key: 'chorus.mix', min: 0, max: 0.65, step: 0.01 },
      { key: 'reverb.mix', min: 0, max: 0.65, step: 0.01 },
    ],
    options,
  });
}

if (typeof document !== 'undefined' && document.getElementById('app')) void mountStandaloneS760(document.getElementById('app'));
