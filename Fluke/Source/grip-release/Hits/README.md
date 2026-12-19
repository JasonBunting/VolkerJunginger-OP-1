# HITS 1.5.3 · Sample-Modelle

Testbuild für den originalen OP-1 mit Firmware R246, gebaut mit dem OPUS SDK für Core 2.69.

Synthese und Samples sind Modelle desselben HITS-Kits. Der blaue Encoder wechselt das Modell des ausgewählten Pads. Ein Kit kann Samples und Synthese-Modelle gleichzeitig verwenden.

## Installieren und Samples laden

1. Im OPUS-Menü den Entwicklermodus aktivieren. Den OP-1 mit Shift + COM, dann T3 in den Disk-Modus versetzen und die vorhandene `hits.opmod` in `mods` ersetzen.
2. Den OP-1 auswerfen und neu starten. In der Mod-Liste prüfen, ob **Hits 1.5.3** geladen ist.
3. Wieder den Disk-Modus öffnen. HITS stellt dort `mods/hits` bereit. Kopiere bis zu sechs WAV-Dateien hinein, beispielsweise `01_Kick.wav`, `03_Metal.wav` und `06_Clap.wav`. Lücken sind möglich.
4. Den OP-1 auswerfen und neu starten. In **Drum → Shift + T1** die Engine **HITS** wählen. Das gewünschte Pad auswählen und **Blau drücken**, bis der Sample-Name erscheint. Auf die Synthese-Modelle folgen die geladenen Samples in der Reihenfolge **01–06**. Freie Plätze werden übersprungen.
5. Kits aus den Testversionen 1.1.0 und 1.1.1, die eine separat registrierte WAV-Engine voraussetzen, in HITS neu anlegen. Bestehende HITS-Synth-Kits behalten ihre Modellnummern.

HITS liest **16-Bit-PCM-WAV, mono oder stereo, 8–48 kHz, bis 2 Sekunden und 448 KiB je Datei**. Stereo wird in Mono gemischt. Der Teil nach `NN_` liefert den Engine-Namen. Er darf 1–15 ASCII-Zeichen lang sein und Buchstaben, Ziffern, innere Leerzeichen, Bindestrich und Unterstrich enthalten. Die Namen müssen auch bei unterschiedlicher Groß-/Kleinschreibung eindeutig sein. `hits` ist für die bestehende Engine reserviert.

Die Sample-Nummer ist die Referenz im Kit. Beim Austausch mit neuem Namen die alte Datei aus dem USB-Ordner entfernen und dieselbe Nummer verwenden. Nach einem Neustart verwenden die Pads das neue WAV unter diesem Platz. Ein gespeichertes Pad mit fehlendem WAV zeigt „sample missing“ und bleibt still, bis die Nummer wieder belegt oder ein anderes Modell gewählt ist.

## Bedienung

| Encoder | Normal | Shift |
|---|---|---|
| Blau | Pitch · −24 bis +24 Halbtöne | Drive · 0 bis +24 dB |
| Grün | Resample · LOW → MID → HIGH → HD → CLEAN | Pad Level · 0–100 % |
| Weiß | Attack · 0–100 ms | Low Cut · aus, 30 Hz bis 3,2 kHz |
| Orange | Length · weicher Ausklang | High Cut · aus, 17 kHz bis 750 Hz |

Beim Wechsel von einem Synth-Modell zum ersten Sample setzt HITS die gemeinsam gespeicherten Werte für Pitch, Resample, Attack, Length und Drive auf Originaltonhöhe, Clean, 0 ms, 100 % und 0 dB. Pad Level und Filterwerte bleiben erhalten. Zwischen Sample-Modellen bleiben alle Werte des Pads erhalten. Kontinuierliche Werte beschleunigen bei schneller Drehung. Grün wechselt im Uhrzeigersinn zu höherer Qualität. Die COOKI-Stufen LOW, MID, HIGH und HD entsprechen 1,5, 3, 6 und 12 kHz bei 8 Bit. CLEAN behält die normale PCM-Wiedergabe. Die in HITS 1.2.0 gespeicherten Qualitätswerte behalten ihre Stufe.

**Grün drücken** wechselt die Choke Group des Pads (00 = aus). Die Gruppe erscheint grün unter dem Sample-Namen. Ein anderes Pad in derselben Gruppe beendet die vorherige Stimme mit einer kurzen Ausblendung. Sample- und Synth-Pads können zur selben Gruppe gehören. Shift + Orange senkt die High-Cut-Frequenz beim Drehen gegen den Uhrzeigersinn.

Kürzere Length-Werte lassen das Sample mit einer quadratischen Hüllkurve bis zum eingestellten Ende ausklingen. 100 % bewahrt die volle Wiedergabe mit einem kurzen End-Fade. In der HITS-Arena steht der weiße Kämpfer einem Roboter gegenüber. Seine Leuchtfarbe kennzeichnet den Sample-Platz.

## Signalweg und Prüfung

Der Sampler interpoliert die PCM-Wiedergabe mit Festkomma und berücksichtigt die Drum-Oktave sowie Sequencer-Transposition. Auf die Eingangsverstärkung folgen in den vier digitalen Qualitätsstufen die gerundete 8-Bit-Quantisierung und der Sample-and-Hold-Takt aus COOKI. Attack, Length-Decay, Low Cut, High Cut und Pad Level formen die Ausgabe. Drive arbeitet wieder wie in 1.2.0 als direkte Eingangsverstärkung vor der Abtastung. Der Ausgangspegel kann bei höherem Drive ansteigen. Die Samples werden beim Start einmal geladen. Im Audio-Callback gibt es weder Dateizugriffe noch Allokationen. Der zusätzliche PCM-Speicher beträgt maximal 1.152.000 Byte. Die Synthese-Engines verwenden weiterhin ihren bisherigen Renderpfad. Die Sampler-Spuren werden mit 44,1 kHz an den HITS-Stem-Abgriff geliefert.

Blackfin-Build, Manifest, das eingebettete SVG sowie HITS-/FLUX- und Sampler-Hosttests unter ASan/UBSan sind geprüft, einschließlich direkter Übernahme, Ausweichkopie mit verkürzten Transfers und gezielten Schreibfehlern. Geprüft sind auch das Weiterschalten mit Blau, das Überspringen leerer Plätze, die gemeinsame Klangerzeugung von Synth- und Sample-Pads, der Wechsel der nativen Grafik, Sample-Choke, die Richtung der Qualitätswahl, Length-Decay und die High-Cut-Drehrichtung und die ursprüngliche Drive-Verstärkung. 

**Auf dem OP-1 offen:** Auswahl der sechs Sample-Modelle, Recall beim WAV-Austausch, native Darstellung und Worst-Case-CPU bei zwölf überlappenden Stimmen mit Drive, Filtern und sechs aktiven SYNC-Sends. Auch den bisherigen HITS-Synth mit einem gespeicherten Kit öffnen und gegenhören.

Die vorhandene HITS-Synthese enthält MIT-lizenzierte Beiträge aus Braids von Emilie Gillet. Die Lizenzangaben stehen in den Quelldateien.

## FLUX: relative Modulation (1.5.2)

FLUX skaliert positive Auslenkungen auf den verbleibenden Weg vom Pad-Wert zum Maximum, negative auf den Weg zum Minimum. Die beiden LFOs werden vor dieser Skalierung addiert. Pitch bleibt bei ± einer Oktave. Synthese-Length und Sample-Length/Attack werden weiterhin beim Anschlag übernommen; Resample bleibt gestuft. Gespeicherte Pad-Werte und der unmodulierte Klang bleiben unverändert. Bereits gespeicherte FLUX-Modulationen können anders klingen.
