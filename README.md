# ABDRS760 — Roland S-760 / S-7xx Digital Sampler

Emulación standalone y plugin (`CLAP`, `VST3`, `AUv2`, `VST2`, `WASM`) de la familia de samplers digitales **Roland S-760 / S-7xx / S-5xx** construida sobre la arquitectura modular **ABDSynths** (`0 %` JUCE).

## Arquitectura (4 capas asépticas)
- **Motor C++20:** `ABDShared/Code/SynthEngines/RolandS7xx/` (`roland_s7xx_synth`, `RolandS7xxSoundEngine`).
- **Panel UI compartido:** `ABDShared/Components/SynthEngines/RolandS7xx/RolandS7xxEnginePanel.js`.
- **Host multi-motor:** integrado en `ABDMCX0X`.
- **Standalone / WebUI:** este repositorio (`ABDRS760`), con `StandaloneSynthShell`, `UnifiedBankModal` y `showPresetsTab: false`.

## Características DSP
- Polifonía de 32 voces con capas SMT (`SmtLayer`) y rangos de nota por zona.
- Filtro resonante **TVF (ZDF)** con envolvente 4 tiempos / 4 niveles (`T1..T4`, `L1..L4`).
- Sección **TVA** con envolvente 4 tiempos / 3 niveles (`T1..T4`, `L1..L3`).
- **LFO** y modulación de tono/filtro/amplitud.
- Carga de bancos `.abdbank` y muestras vía `RomplerWavePool`.

## Estado
- Scaffolding inicial listo (`v0.1.0-alpha`).
- Pendiente: `dry/CMakeLists.txt`, `wasm/CMakeLists.txt`, `WebUI/` completo, faceplate/icono dedicados y smoke tests.
