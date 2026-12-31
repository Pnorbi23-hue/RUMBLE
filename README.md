# RUMBLE

**Techno rumble generátor – AU és VST3 effekt Apple Silicon Mac-re.**

A RUMBLE a bejövő kickből készít zengetett, torzított, a kick alá pumpáló rumble-t. Nem szintetizátor: MIDI és külső sidechain nélkül működik, elég a kick sávjára tenni.

*English: RUMBLE is a native JUCE/C++ audio effect that turns an incoming kick into a techno rumble (reverb → distortion → filtering → curve-based volume shaper).*

![A RUMBLE felülete](docs/screenshot.png)

> 🤖 A projekt **[Claude Code](https://claude.com/claude-code)**-dal (Anthropic) készült.

## Használat

1. Tedd a RUMBLE-t a kick sávjára.
2. A **DRY GAIN** az eredeti kick, a **RUMBLE GAIN** a rumble hangereje.
3. Válassz presetet, majd állítsd be a zengést (Size, Decay), a karaktert (Body, Drive) és a shaper görbéjét.

Return sávon a DRY GAIN legyen MUTE.

## Jelút

```
Bemenet ─┬─ késleltetés-kompenzáció (16 minta) ───────────────── DRY GAIN ────┐
         │                                                                    ├─ Kimenet
         └─ Reverb → High Cut → Body/Drive → Tone → High Cut → Low Cut        │
              → Mono → Shaper → RUMBLE GAIN ──────────────────────────────────┘
```

## Paraméterek

| Paraméter | Tartomány | Alapérték | Mit csinál |
| --- | --- | --- | --- |
| **SPACE** | | | |
| Size | 0–100% | 65% | A zengő tér mérete. |
| Decay | 0,15–12 s | 1,80 s | A lecsengés hossza. |
| High Cut | 100–20000 Hz | 20000 Hz | A zengés magasvágása a torzítás **előtt**, 24 dB/okt. |
| **CHARACTER** | | | |
| Body | 0–100% | 50% | Meleg mélytartomány-szaturáció: vastagabb, súlyosabb alap. |
| Drive | 0–100% | 25% | Torzítás az enyhe koszostól a schranzig. 4× túlmintavételezett. |
| Tone | −100…+100% | NEUTRAL | Balra sötétebb, jobbra élesebb. |
| High Cut | 100–20000 Hz | 20000 Hz | Magasvágás a torzítás **után**, a felharmonikusokat is vágja, 24 dB/okt. |
| **LOW END** | | | |
| Mono Below | 20–250 Hz | 130 Hz | Ez alatt fokozatosan megszűnik a rumble sztereó szélessége (Side jel, 24 dB/okt). |
| Full Mono | ki/be | ki | Az egész rumble mono. |
| **SHAPER** | | | |
| Audio Trigger / Host Sync | – | Audio Trigger | A görbét a kick vagy a DAW tempója indítja. Álló lejátszásnál a Host Sync is a kickre vált. |
| Ciklus | 1/32–1/1 | 1/4 | A görbe egy ciklusának hossza. |
| Görbe | max. 32 pont | PUMP | A rumble hangereje a cikluson belül. |
| Amount | 0–100% | 100% | A shaper mélysége. 100%-on a görbe nullája teljes némítás. |
| Low Cut | 20–1000 Hz | 20 Hz | A rumble mélyvágása, 24 dB/okt. |
| **LEVELS** | | | |
| Dry Gain | MUTE…+6 dB | 0 dB | Az eredeti kick szintje. |
| Rumble Gain | MUTE…+6 dB | −9 dB | A rumble szintje. |
| Bypass | ki/be | ki | Kattanásmentes átkapcsolás. |

**Görbe szerkesztése:** a pontok húzhatók, a vonal húzással hajlítható, dupla kattintás hozzáad vagy töröl egy pontot. Kiinduló formák: PUMP, TIGHT, GATE, LONG, SWELL, OFFBEAT.

**Hullámforma:** Host Sync módban a kick és a rumble időzítése látszik, 1 ütéstől 8 ütemig.

**Presetek:** 6 gyári preset; a sajátok `.rumblepreset` fájlba menthetők (SAVE/LOAD).

## Fordítás

Kell hozzá:

- Apple Silicon Mac, macOS 12 vagy újabb
- Xcode
- Python 3
- [JUCE](https://github.com/juce-framework/JUCE) 9.0.3, a mappájában a lefordított `Projucer.app`-pal

```bash
JUCE_PATH="$HOME/Downloads/JUCE" bash build-mac.sh
```

A szkript lefordítja az AU, VST3 és önálló változatot a `Binaries/` mappába, majd lefuttatja a DSP-teszteket. A processzor és a felület tesztje:

```bash
python3 Tests/run-host-tests.py
```

A `CMakeLists.txt` alternatíva, de nincs kipróbálva.

## Telepítés

Zárd be a DAW-ot, majd a fordítás után:

```bash
bash Install.command
```

A telepítő megmutatja a régi RUMBLE-példányokat, és csak a `REMOVE` beírása után cseréli le őket. Eltávolítás: `bash "Uninstall RUMBLE.command"`.

A build helyi (ad hoc) aláírású, Apple-notarizáció nincs.

## Felépítés

| Hely | Tartalom |
| --- | --- |
| `Source/RumbleDSP.h` | A teljes hangfeldolgozás, JUCE nélkül is fordul |
| `Source/PluginProcessor.*` | Paraméterek, presetek, állapotmentés |
| `Source/PluginEditor.*` | Kezelőfelület |
| `Source/ScopeData.h` | Hullámforma-adatok zárolásmentes átadása |
| `Tests/` | DSP-, felület-, AU- és telepítőtesztek |
| `UPDATE-REPORT.md` | Az aktuális verzió változásai |

## Licencek

- **JUCE:** AGPLv3 vagy kereskedelmi JUCE-licenc, lásd [ThirdParty/JUCE-LICENSE.md](ThirdParty/JUCE-LICENSE.md). A JUCE nincs a repóban.
- **Grafikai elemek:** Free Neptune Kit, Nataliia Hera (UI Mother), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), átszínezve. Részletek: [Resources/CREDITS.md](Resources/CREDITS.md).
- A saját kódhoz még nincs licenc megadva.
