# VoidSynth

Polyfonní VST3 / AU syntezátor inspirovaný **Thorem z Reasonu** — tři zaměnitelné
oscilátorové sloty, dva zaměnitelné filtrové sloty, modulační matice a 16krokový
sekvencer, jehož curve lane je sama modulačním zdrojem.

Postaveno na [JUCE](https://juce.com) 8, kompiluje se v GitHub Actions pro
Windows, macOS (universal) a Linux.

**Náhled GUI:** <https://claude.ai/code/artifact/b7ebfbb7-3523-454e-b4ba-d2754a617f6b>

---

## Co je hotové (milník 1)

### Oscilátory — 3 sloty, každý libovolného typu

| Typ | Shape | Mod | Sync |
|---|---|---|---|
| **Analog** | pulse width | úroveň sub-oscilátoru (čtverec, −1 okt.) | hard sync 1× – 8× |
| **Multi Osc** | rozladění 7-hlasého stacku | mix středu / stran | — |
| **FM Pair** | poměr modulátoru (kvantovaný) | index FM (0–8 rad) | — |
| **Noise** | barva (pink → white) | hustota (sample & hold) | — |

Pily, čtverce a pulsy jsou band-limited přes **PolyBLEP**; trojúhelník se získává
integrací korigovaného čtverce. Každý slot má oktávu, půltóny, fine (centy),
úroveň, pan a vypínatelný keyboard tracking.

**Hard sync** je band-limited bez latence: oscilátor se o jeden sample dopředu
podívá, jestli master v příštím kroku projde nulou, spočítá skutečnou velikost
skoku z hodnot vlny před a po resetu a dvoubodové BLEP residuum rozloží mezi
tento a následující sample. Na samplu po resetu se zároveň potlačí běžná
wrap-korekce, která by jinak opravovala skok, co se nestal. Trojúhelník sync
nekoriguje — jde z integrátoru, takže reset mu mění sklon, ne hodnotu.

### Filtry — 2 sloty, sériově nebo paralelně

- **Ladder** — čtyři TPT jednopóly v saturující zpětné vazbě, 2× oversampling;
  tapy pro LP 24 dB, LP 12 dB a BP
- **State Variable** (Simper TPT) — LP / HP / BP / Notch, 12 dB
- **Comb** ± — ladění podle cutoffu, tlumení ve smyčce

Každý slot má cutoff, rezonanci, drive, obálkový offset (bipolární) a keyboard
tracking. Signálová cesta je **stereo už před filtry**, aby pan jednotlivých
oscilátorů něco znamenal.

### Modulace

- 3 obálky — Amp, Filter, Mod (analogové exponenciální segmenty)
- LFO 1 per voice (key sync, delay), LFO 2 globální; oba volitelně tempo-synced
- **Mod matice, 8 sběrnic**: zdroj → cíl, s *scale* vstupem, který moduluje
  samotné množství (klasický Thor trik: mod wheel na hloubku vibrata)
- 16 zdrojů (LFO, obálky, velocity, key track, wheel, bend, aftertouch,
  expression, seq curve, seq velocity, note random, constant)
- 28 cílů (pitch, shape, mod, sync a level všech oscilátorů, cutoff /
  rezonance / drive obou filtrů, balance, amp, pan, rychlosti obou LFO)

### Sekvencer — 16 kroků

Nota (±24 půltónů), velocity, délka gate (>100 % = ligatura) a **curve**, která
na nic nehraje — publikuje se do mod matice. Curve a velocity lane se mění
přesně na tom samplu, kde se mění krok (sekvencer je nese jako součást eventu),
a běží i na vypnutých krocích — jsou to samostatné modulační dráhy, ne vedlejší
produkt noty.

Režimy: **Off** / **Run** (zamkne se na transport hostitele a pak běží na
double akumulátoru, takže nedrift) / **Key Trigger** (start a transpozice
klávesou) / **Step** (jeden krok na každou příchozí notu).
Směry: forward, reverse, pendulum, random. Rate je nota-dělení včetně trioli
a tečkovaných.

### Engine

- 16 hlasů, poly 1–16, krádež hlasu (nejtišší uvolňovaný → nejstarší)
- Glide: off / legato / always
- Sustain pedál, pitch bend s nastavitelným rozsahem, mod wheel, aftertouch
- Audio se renderuje **per sample**, modulace každých 16 samplů; amp obálka
  běží per sample, protože schodovitá amp obálka lupe
- Blok se dělí na segmenty v každém MIDI i sekvencerovém eventu → **sample
  accurate timing** bez ohledu na buffer hostitele

---

## Build

Lokálně nic instalovat nemusíš — CI to postaví. Pokud chceš lokálně:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

JUCE se stáhne automaticky přes `FetchContent` (tag se dá přepsat:
`-DVOIDSYNTH_JUCE_TAG=8.0.6`).

Artefakty skončí v `build/VoidSynth_artefacts/Release/`:

| Platforma | Výstupy |
|---|---|
| Windows | `VST3/VoidSynth.vst3`, `Standalone/VoidSynth.exe` |
| macOS | `VST3`, `AU` (`.component`), `Standalone/VoidSynth.app` — universal |
| Linux | `VST3`, `Standalone/VoidSynth` |

GitHub Actions (`.github/workflows/build.yml`) staví všechny tři platformy při
každém pushi a nahraje je jako artifacts.

### Standalone

Standalone je plnohodnotná aplikace, ne jen testovací wrapper — spustíš ji
rovnou z artifactu, nic se neinstaluje. Výběr audio a MIDI zařízení je
v nabídce **Options → Audio/MIDI Settings**, nastavení si pamatuje.

Protože bez MIDI kontroleru na syntezátor nezahraješ, **standalone build má
vespod klávesnici na obrazovce** (C1–C8, rolovatelná, hraje i z počítačové
klávesnice, když na ni klikneš). V pluginu se nezobrazuje — v hostiteli už
klávesnici máš a strip by jen bral místo. Noty z ní se slučují do příchozího
MIDI ještě před enginem, takže jdou úplně stejnou cestou jako noty z hostitele.

Standalone si nežádá o přístup k mikrofonu ani kameře (`MICROPHONE_PERMISSION_ENABLED
FALSE`) — syntezátor nic nenahrává, takže by to na macOS byl jen zbytečný dialog.

---

## Struktura

```
Source/
  Parameters/   ParamIDs.h – enumy, choice listy a generátory ID
                ParameterLayout.cpp – celý parametrový strom (~193 parametrů)
  DSP/          DSPUtils.h – PolyBLEP/BLAMP, fast sin, šum, vyhlazování
                Oscillator, LadderFilter, StateVariableFilter, CombFilter,
                FilterSlot, Envelope, LFO, ModMatrix, StepSequencer,
                Voice (jeden hlas), SynthEngine (alokace hlasů + globál)
  GUI/          VoidLookAndFeel – paleta a kreslení ovladačů
                Widgets – knob, segmentový přepínač, LED, modulový rám
                OscillatorPanel, FilterPanel, ModulationPanel,
                ModMatrixPanel, SequencerPanel, GlobalPanel
  PluginProcessor / PluginEditor
```

Parametry se čtou z APVTS **jednou za blok** do plain structů
(`GlobalParamSnapshot`). Hlasy se parametrů nikdy nedotknou, takže ve vnitřních
smyčkách nejsou žádné atomické loady.

### Barevný kód panelu

Tři odstíny kódují tok signálu, nic jiného v panelu barevné není:

| Barva | Význam |
|---|---|
| tyrkysová | zdroje — oscilátory, voice |
| oranžová | tvarování — filtry, routing, shaper |
| violetová | modulace — obálky, LFO, matice |
| žlutá | sekvencer |

---

## Co zatím chybí (milník 2+)

- **Wavetable a Phase Mod** oscilátorové typy
- **Formant filtr**
- Globální obálka a třetí (globální) filtr jako v Thoru
- Unison / spread na úrovni hlasu
- Delay a chorus na výstupu
- Správa presetů (zatím jen stav pluginu v projektu hostitele)
- Sync u trojúhelníku zůstává nekorigovaný (slope diskontinuita by chtěla
  polyBLAMP, ne polyBLEP)
- Při velmi malém sync amount, kdy master a slave padnou do stejného samplu,
  zůstává malá reziduální chyba — dvoubodové polyBLEP neumí dvě diskontinuity
  v jednom samplu, chtělo by to obecnější akumulátor

---

## Licence

JUCE je pod GPLv3 nebo komerční licencí. Dokud je repo veřejné a pod GPLv3,
je to v pořádku; pro closed-source distribuci je potřeba licence od JUCE.
`JUCE_DISPLAY_SPLASH_SCREEN` je proto v `CMakeLists.txt` zapnuté — vypnutí
vyžaduje licenci.
