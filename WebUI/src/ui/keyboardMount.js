import { createKeyboard } from '@abdsynths/midi-keyb';
import { UnitBindingScope, mountKeyboardMasterStrip } from '@abdsynths/shared/components/unit-kit';

export function mountStandaloneKeyboard(keyboardEl, bridge, options = {}) {
  if (!keyboardEl) return null;
  keyboardEl.innerHTML = `
    <footer class="keyboard-container s760-keyboard-footer" id="synth-keyboard-footer">
      <div class="keyboard-lower-section">
        <div class="wheels-block"><div id="pitch-wheel-container"></div><div id="mod-wheel-container"></div></div>
        <div class="kbd-octave-controls">
          <button id="oct-down" class="kbd-octave-btn" type="button"><span>OCT -</span><div class="kbd-octave-led" id="led-down"></div></button>
          <button id="oct-up" class="kbd-octave-btn" type="button"><span>OCT +</span><div class="kbd-octave-led" id="led-up"></div></button>
          <button type="button" id="kbd-transpose-btn" class="kbd-octave-btn kbd-transpose-btn" title="Live Transpose (Alt+T)" aria-pressed="false">
            <span>TR</span>
            <span class="kbd-transpose-val" id="kbd-transpose-val">0</span>
            <div class="kbd-octave-led" id="led-transpose"></div>
          </button>
        </div>
        <div id="piano-keyboard"></div>
        <div class="kbd-master-volume" id="kbd-master-volume"></div>
      </div>
    </footer>`;

  let transposeSt = 0;
  const shiftNote = (n) => Math.max(0, Math.min(127, n + transposeSt));
  const kbd = createKeyboard({
    containerId: 'piano-keyboard',
    wheelPitchId: 'pitch-wheel-container',
    wheelModId: 'mod-wheel-container',
    octUpId: 'oct-up', octDownId: 'oct-down', ledUpId: 'led-up', ledDownId: 'led-down',
    transposeBtnId: 'kbd-transpose-btn', transposeValId: 'kbd-transpose-val', transposeLedId: 'led-transpose',
    onTransposeChange: (st) => { transposeSt = Number(st) || 0; },
    onNoteOn: (n, v) => { const nn = shiftNote(n); if (!options.onNoteInput?.(nn, true, v)) bridge.noteOn(nn, v); },
    onNoteOff: (n) => { const nn = shiftNote(n); if (!options.onNoteInput?.(nn, false, 0)) bridge.noteOff(nn); },
    onPitchBend: (v) => bridge.setPitchBend?.(v),
    onModWheel: (v) => bridge.setModWheel?.(v),
    onSustainChange: (d) => bridge.setSustainPedal?.(d),
    onPanic: () => bridge.allNotesOff?.(),
    onCollapseChange: (c) => document.getElementById('synth-keyboard-footer')?.classList.toggle('collapsed', c),
    config: {
      numOctaves: 4, startNote: 36, maxOctaveShift: 3, velocitySource: 'yPosition', velocityCurve: 'normal',
      enableCollapse: true, enableIvoryTexture: true, enableQwerty: true, showQwertyLabels: true,
      enableAccessibility: true, showOctaveControls: true, showTransposeControls: true,
      showVelocityControl: true, showChordControls: true, enableHold: false, enableRetrig: false, enableTouch: true,
    },
  });

  const masterHost = keyboardEl.querySelector('#kbd-master-volume');
  const scope = new UnitBindingScope();
  let locale = options.locale === 'en' ? 'en' : 'es';
  const masterStrip = masterHost ? mountKeyboardMasterStrip(masterHost, {
    bridge, scope, unitId: 'abdrs760',
    tuneSpec: { key: 'fineTune', label: 'Fine', labelEs: 'Afin.', min: -50, max: 50, defaultValue: 0, bipolar: true, intStep: true },
    panSpec: { key: 'patchPan', label: 'Pan', labelEs: 'Pan', min: -64, max: 63, defaultValue: 0, bipolar: true, intStep: true },
    volumeSpec: { key: 'patchLevel', label: 'Level', labelEs: 'Volumen', min: 0, max: 127, defaultValue: 127, intStep: true },
    getLocale: () => locale, size: 46, numLeds: 15,
  }) : null;
  scope.sync(bridge?.getState?.() || {}, bridge);
  const unsub = bridge?.onStateChange?.((st) => scope.sync(st, bridge));

  return {
    ...kbd,
    setLocale: (nextLoc) => { locale = nextLoc === 'en' ? 'en' : 'es'; masterStrip?.setLocale?.(locale); },
    destroy: () => { unsub?.(); masterStrip?.destroy?.(); scope.destroy(); kbd?.destroy?.(); },
  };
}
