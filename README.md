# TROMBOZA – trombon na fizičkom modelu

VST3, AU (macOS) i Standalone, iz jednog koda, za Windows, macOS (Intel + Apple Silicon) i Linux.
Zvuk se računa u realnom vremenu. Nema semplova.

## Kako dobiti plugin

### Bez instaliranja alata (GitHub)
Build se ne pokreće sam, nego samo ručno:
1. Na GitHubu otvori **Actions**, izaberi **build**, pa **Run workflow**. U polju *Which system to build* izaberi sistem ili *all* za sve.
2. Kad se završi, otvori taj build i na dnu preuzmi `Tromboza-Windows`, `Tromboza-macOS` ili `Tromboza-Linux`.

### Na svom računaru
Treba ti CMake 3.22+, Git i kompajler: Visual Studio sa C++ paketom (Windows), Xcode (macOS) ili g++ (Linux).

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release

JUCE 9.0.7 se preuzima sam. Rezultat je u `build/Tromboza_artefacts/Release`.
Na Linuxu prvo instaliraj pakete navedene u `.github/workflows/build.yml`.

### macOS, korak po korak
Treba ti Xcode (iz App Store-a, otvori ga jednom) i CMake (cmake.org ili `brew install cmake`). U Terminalu, iz ovog foldera:

    cmake -B build -DCMAKE_BUILD_TYPE=Release -DTROMBOZA_COPY=ON
    cmake --build build --config Release --parallel
    ctest --test-dir build --output-on-failure
    auval -v aumu Trb1 Trbz

Pravi se univerzalna verzija (Apple Silicon + Intel). `TROMBOZA_COPY=ON` odmah kopira VST3 i AU u tvoj plugin folder.
Zadnja komanda je Appleova provjera AU verzije. Ako kaže da ne nalazi plugin, odjavi se i prijavi na Mac, pa ponovi.

### Gdje se kopira
| Sistem | VST3 | AU |
|---|---|---|
| Windows | `C:\Program Files\Common Files\VST3` | – |
| macOS | `~/Library/Audio/Plug-Ins/VST3` | `~/Library/Audio/Plug-Ins/Components` |
| Linux | `~/.vst3` | – |

Plugin nije potpisan. Ako ga macOS blokira na tvom računaru: `xattr -dr com.apple.quarantine <putanja do plugina>`.
Za distribuciju drugima treba Apple Developer ID i notarizacija.

## Sviranje
- **Dinamika:** dok ne stigne CC2 ili CC11, glasnoću određuje jačina udarca. Čim pomjeriš CC2 (breath) ili CC11 (expression), kontroler preuzima.
- **Legato:** drži notu i pritisni sljedeću. Kulisa klizi; slabiji udarac znači sporije klizanje.
- **Glissando:** `Slide Choice` = Glissando drži isti parcijal dok god kulisa može da dohvati notu.
- **MIDI learn:** desni klik na bilo koju kontrolu, *MIDI learn*, pa pomjeri kontroler.
- Podrazumijevano: CC1 vibrato, CC2 i CC11 ekspresija, CC5 vrijeme kulise, CC64 pedala.

Standalone verzija nema klavijaturu na ekranu, pa joj treba MIDI uređaj.

## Supersaw sloj
Engine je SuperSaw iz projekta MONOLITH, prenesen bez izmjena (`ThirdParty/Monolith`). Svira iste note kao trombon.
- **Mute:** dugmad *Trombone* i *Supersaw* u zaglavlju. Upaljeno = svira. Oba imaju automatizaciju i MIDI learn (desni klik).
- **Saw Voices:** *Follow slide* prati visinu trombona, sa klizanjem i vibratom; *Poly* svira akorde; *Mono* i *Legato* koriste svoj *Glide*.
- **Follow Breath:** koliko dah (CC2/CC11 ili jačina udarca) određuje glasnoću i svjetlinu pile.
- Transpose, štim, temperament, Room, Low, High i Output važe za oba sloja.
- Sloj je na početku mutiran, pa stariji projekti zvuče isto.

## Efekti (strana Effects)
Redoslijed: distorzija po sloju, prostorija (Room), Grains, Tape, Wow, Stutter, Delay, Space, Master Tone, Output.
- **Trombone Dirt / Supersaw Dirt:** *Fuzz*, *Fold* (wavefolder), *Crush* (bitcrusher) i *Ring* (ring modulacija), posebno za svaki sloj. *Clean Low* vraća čist bas ispod distorzije.
- **On/Off:** svaki sloj ima svoje dugme za distorziju. Na početku je isključena, a knobovi pamte položaj. Radi i preko MIDI learn-a i automatizacije.
- **Breath to Dirt:** jači dah, više distorzije.
- **Swarm:** *Players* je broj trombona (1-8), a *Scatter* koliko daleko klize svako za sebe. Na 0 se svi sretnu na noti. Novi broj svirača važi od sljedeće note.
- **Stutter:** hvata i ponavlja zadnji trenutak dok je uključen; *Rush* ga ubrzava. Najzgodniji je na MIDI learn dugmetu.
- **Tape:** unazad ili pola brzine, i *Wow* za istrošenu traku.
- Vremena su u milisekundama i ne prate tempo projekta.

## Fabrički preseti
- **Trombon:** Init Tenor, Alto Classical, Orchestral Tenor, Jazz Lead, Smooth Ballad, Funk Bass Bone, Contrabass Doom, Harmon Wah, Plunger Growl, Cup Mute Section, Glissando FX, Valve Trombone
- **Trombon + Supersaw:** Trombone + Supersaw, Bass Bone + Saw Wall, Supersaw Only
- **Eksperimentalni (sa distorzijom):** Experiment 1 - Drone, Experiment 2 - Machine, Experiment 3 - Swarm, Experiment 4 - Tape, Fuzz Lead, Half-Speed Doom, Folded Harmon
- **Trailer:** BRAAM Trailer (malo distorzije) i BRAAM Trailer Dirty (jaka distorzija na oba sloja). Najbolje zvuči sa oktavom i kvintom u dubokom registru, npr. C1 + C2 + G2.

Preseti otvaraju sesiju od nule: biraju se iz menija u zaglavlju, a sopstvene čuvaš dugmetom *Save* (fajl `.tromboza`).

## Stanje
Verzija 1.0.0. Sve funkcije su ugrađene.
- **Provjereno na Linuxu:** kompajliranje sa g++ i Clangom i svi testovi: intonacija, legato, efekti, preseti, čuvanje sesije, MIDI learn i oba prozora.
- **Provjereno na Windowsu (GitHub, 23. 12. 2026):** VST3 i Standalone se kompajliraju i svi testovi prolaze.
- **Nije provjereno:** build na macOS-u, AU verzija i rad u DAW-u.
- **Nije ugrađeno:** AAX, MPE, sinhronizacija Delay i Stutter vremena sa tempom i jedan glavni Dirt knob po sloju.

## Struktura
| Fajl | Šta radi |
|---|---|
| `Source/Engine.h` | Cijeli zvuk: usne, cijev, kulisa, levak, sordine, prostor. Čist C++, bez JUCE-a |
| `Source/Rig.h` | Spaja trombon i supersaw: mute, zajednička visina, dah i prostor |
| `Source/Effects.h` | Distorzija i zajednički efekti |
| `Source/Params.h` | Tabela parametara i fabrički preseti |
| `Source/TuningTable.inc` | Izmjerena korekcija intonacije (generisana) |
| `Source/Processor.*` | MIDI, automatizacija, čuvanje stanja |
| `Source/Editor.*` | Prozor plugina |
| `Tests/engine_test.cpp` | Testovi zvuka (`ctest --test-dir build -C Release`) |
| `Tests/rig_test.cpp` | Testovi oba sloja zajedno |
| `Tests/calibrate.cpp` | Pokreni ponovo ako mijenjaš jednačine usana ili cijevi: `calibrate > Source/TuningTable.inc` |
| `Tests/plugin_test.cpp` | Test plugina bez DAW-a (`-DTROMBOZA_PLUGIN_TEST=ON`) |

Novi preset dodaješ kao jedan red u `Params.h`. Boja instrumenata je u tabeli `specs` u `Engine.h`.

## Licence
JUCE je dostupan pod AGPLv3 ili komercijalnom JUCE licencom. Ako plugin distribuiraš sa zatvorenim kodom, treba ti komercijalna.
`Tromboza Audio`, `com.trombozaaudio.tromboza` i kodovi `Trbz`/`Trb1` u `CMakeLists.txt` su privremeni: zamijeni ih svojim prije prvog objavljivanja.
