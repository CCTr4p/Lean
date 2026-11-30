# Lean

Trap vocal chain (VST3, Standalone, AU na macOS). Laděný na referenční track *Elektrické pole*:
D# moll, ~152 BPM (half-time 76), −8.8 LUFS, sub 30–60 Hz, skoro mono mix.

Řetězec: Tune → Gate → EQ → Comp → De-ess → Drive → Double → Delay → Verb → Limit.

## Build

### Windows
1. Nainstaluj [CMake](https://cmake.org/download/) a Visual Studio 2022 (workload *Desktop development with C++*).
2. V této složce:
   ```
   cmake -B build -DCMAKE_BUILD_TYPE=Release
   cmake --build build --config Release --parallel
   ```
   (první konfigurace stáhne JUCE 8, chvíli to trvá)
3. Zkopíruj `build\Lean_artefacts\Release\VST3\Lean.vst3` do `C:\Program Files\Common Files\VST3\` a v DAW dej rescan.

### macOS
```
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --config Release --parallel
```
VST3 do `~/Library/Audio/Plug-Ins/VST3/`. Nepodepsaný build: `xattr -dr com.apple.quarantine Lean.vst3`.

### Bez instalace nástrojů
Nahraj složku na GitHub. Workflow `.github/workflows/build.yml` postaví Windows i macOS
a výsledek najdeš v záložce Actions → Artifacts.

## Test bez DAW (Linux)
```
cmake -B build -DLEAN_BUILD_TESTS=ON && cmake --build build --target LeanTest
xvfb-run ./build/LeanTest_artefacts/Release/LeanTest ./out
```
Změří korekci výšky, strop limiteru a vyrenderuje GUI do PNG.

## Poznámky
- Latence ~858 samplů při 44.1 kHz (Tune + lookahead limiter). Plugin ji hlásí hostovi.
- Delay se synchronizuje s tempem projektu. Bez tempa použije 152 BPM.
- Pole Prompt rozumí slovům jako: dark, bright, wide, wet, dry, echo, hard tune, natural, gritty, clean, loud,
  tmavý, široký, prostor, a tónině (např. `F# minor`). Funguje lokálně, bez internetu.
- Licence: JUCE 8 je AGPLv3 nebo komerční. Pro prodej pluginu potřebuješ JUCE licenci.
  Fonty Syncopate (Apache 2.0) a Barlow (OFL) jsou přibalené.
