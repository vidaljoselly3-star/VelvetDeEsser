# VelvetDeEsser by Vidal (Velvet Suite)

- JUCE 8.0.4 (FetchContent) + CMake, formato VST3, Windows/REAPER.
- Compilar local: `cmake -S . -B build -A x64 && cmake --build build --config Release`
- CI: `.github/workflows/build.yml` (windows-latest, sube el VST3 como artefacto).

## Cadena DSP
Input -> Crossover LR4 (fc 4-12 kHz) -> [low | high]
high -> |x| (linkeado L/R) -> envolvente (A 0.4 ms / R 40 ms) -> dB
     -> gain computer soft-knee (thr -40..0 dB, ratio 8:1, knee 6 dB)
     -> limitado por Range (0..-20 dB) -> ganancia lineal g
Split Band: out = low + high*g     |  Wide Band: out = in*g
Listen: out = high (banda de detección)
-> Drive (tanh asimétrica con ADAA + DC blocker, mezcla sutil) -> Output
Medición: GR (dB) por bloque -> LED meter 30 Hz con peak hold.
Latencia: 0 muestras.
