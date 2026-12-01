# ACHTACHT

**Bis Version 0.1 hieß ACHTACHT „JP8888“.** Beim Update die alte `JP8888.vst3` (Mac: auch `JP8888.component`, `JP8888.app`) löschen, sonst steht das Plugin zweimal in der Liste. Eigene Patches und Einstellungen werden beim ersten Start von `Dokumente/JP8888` nach `Dokumente/ACHTACHT` übernommen; alte Projekte laden wie gewohnt.

A polyphonic synthesizer by **swtdr34mz**, in the spirit of the Roland JP-8080 – the
SUPER SAW, the FEEDBACK OSC, TRI MOD, the thirteen multi-effects and the arpeggio with its beat patterns, laid out
like the JP-8080's rack front (envelopes, cutoff and resonance on faders) in lavender-blue satin and matt black, with the
JP's own knobs (fluted black skirt, cream cap) - a knob, fader or key for every function.
VST3 for Windows, VST3 / AU / Standalone for the Mac (with an installer), VST3 / LV2 / Standalone for Linux.

![ACHTACHT](docs/panel.jpg)

## Klang

- **OSC 1:** SUPER SAW (CTRL 1 Detune, CTRL 2 Mix der sechs Nachbarn), TRI MOD (Spread, Modulation), NOISE (Farbe,
  Resonanz auf dem gespielten Ton), FEEDBACK OSC (Feedback, Länge), SQUARE (Pulsbreite, PWM von LFO 1), SAW (Sync im
  Inneren, Sync von LFO 1), TRIANGLE (Wavefolder, Fold von LFO 1).
- **OSC 2:** Square, Saw, Triangle, Noise mit CTRL 1 / 2, RANGE (±24 Halbtöne), FINE, SYNC auf OSC 1.
- **OSC COMMON:** BALANCE, X-MOD (OSC 2 moduliert die Frequenz von OSC 1), RING, LFO 1 auf die Tonhöhe, OSC SHIFT
  (±2 Oktaven), Pitch-Hüllkurve (Attack, Decay, Depth).
- **Filter:** HPF / BPF / LPF, -12 oder -24 dB, Cutoff, Resonanz, Key Follow, LFO 1, eigene Hüllkurve mit Velocity.
- **Amp:** Level, LFO 1 (Tremolo), Velocity, eigene Hüllkurve.
- **LFO 1:** Tri, Saw, Square, S&H, Rate, Fade, Tempo-Sync (Taste *tempo*). **LFO 2:** Rate, Depth auf Pitch /
  Filter / Amp (Ziel mit den drei Tasten wählen; benutzte Ziele leuchten schwach).
- **Voice:** Mono, Legato, Unison (mit Detune), Portamento, Bend Range, 4–16 Stimmen (10 wie beim JP-8080).
- **Arpeggio:** Up, Down, Up&Down, Random, As Played über 1–4 Oktaven, 16 Beat-Patterns (1/4 … 1/32, Swing, Trance
  Gate, Gallop, Echo, Seq A/B …), eigenes Tempo oder das der DAW, Hold.
- **Effekte:** Tone (Bass, Treble), Multi-FX (Super Chorus Slow/Mid/Fast/Clear, Flanger Slow/Deep/Fast, Deep Phasing,
  Jet Phasing, Twisting, Freeze Phase 1/2, Distortion), Delay (Panning L>R, R>L, Short, Long; Mono Short, Long; frei
  oder im Tempo).
- **46 Werks-Patches:** Leads, Pads, Bässe, Poly, Arpeggios, Effekte.

## Bedienung

- **Regler:** ziehen (Shift: fein), Doppelklick: Grundwert, Mausrad. **Rechtsklick:** das Menü der DAW (MIDI Learn,
  Automation) – auf Reglern und Tasten. **CC 74** verschiebt den Cutoff um die Reglerstellung herum, ohne ihn
  festzuhalten. Mod-Rad (Vibrato), Pitchbend, Aftertouch (auf den Cutoff), Sustain.
- **Display:** zeigt den zuletzt bewegten Parameter mit Wert – bei CTRL 1 / 2 auch, was der Regler bei dieser Wellenform
  tut. Klick aufs Display: Patch-Liste; Mausrad: nächster Patch.
- **VALUE:** stellt den zuletzt bewegten Parameter in Schritten (z. B. die Tempo-Teilung von LFO / Delay), sonst den
  Patch. **dec / inc:** Patch zurück / vor, **write:** speichern (Dokumente/ACHTACHT/Patches), **compare:**
  gespeicherte Fassung gegen die bearbeitete.
- **Section-Zoom:** Auf den Namen einer Sektion klicken (eine Lupe erscheint) – sie kommt groß und scharf nach vorn.
  Zurück: das X, ESC, ein Klick daneben oder nochmal auf den Namen.

![Section-Zoom](docs/zoom.jpg)

- **FADERS** (im PATCH-Feld) schaltet auf die Fader-Seite um – wie bei JD-NEIN, SCHULTZ und SUPERLOVA, in derselben
  Fenstergröße: alle Parameter auf einmal, ohne Auswahl. **PANEL** schaltet zurück.

![ACHTACHT mit Fadern](docs/panel-faders.jpg)

- Die Fenstergröße (an der Ecke ziehen) merkt sich das Plugin – im Projekt und für die nächste Instanz.

## Download

[Releases](https://github.com/swtdr34mz-afk/ACHTACHT/releases) → the newest → **ACHTACHT-<Version>-Windows.zip**,
**ACHTACHT-<Version>-macOS.pkg** (installer) / **…-macOS.zip** or **…-Linux.tar.gz**.

## Installieren

- **Windows:** Zip entpacken, den Ordner `ACHTACHT.vst3` nach `C:\Program Files\Common Files\VST3\` kopieren, in der
  DAW die Plugins neu einlesen. Hersteller: swtdr34mz.
- **Mac:** `ACHTACHT-<Version>-macOS.pkg` doppelklicken – VST3, AU und App landen in den richtigen Ordnern, kein Terminal nötig.
  Beim ersten Mal: Systemeinstellungen → Datenschutz & Sicherheit → *Trotzdem öffnen*.
- **Linux:** `tar xzf ACHTACHT-<Version>-Linux.tar.gz`; `ACHTACHT.vst3` nach `~/.vst3/`, `ACHTACHT.lv2` nach `~/.lv2/`. `ACHTACHT` ist
  die Standalone-App.

## Building

    cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release

JUCE 8 comes from GitHub (or `-DJP_JUCE_DIR=/path/to/JUCE`). The engine (`dsp/`) is plain C; its tests:

    cd tests && mkdir -p out && cc -O2 -o demo demo.c ../dsp/[a-z]*.c -lm && ./demo

The factory patches are written in `tools/make_presets.py` (`python3 tools/make_presets.py > dsp/presets.c`;
`tools/calibrate.sh` evens out their levels). `tools/render` draws the panel without a DAW and checks it
(`jp_ui_test`: nothing on the panel in another's way).

JP-8080 is a trademark of Roland Corporation; ACHTACHT is an independent instrument, unofficial and not affiliated with Roland.
