# Molette DJ

A free DJ plugin by the darkwave band **[White Ritual](https://www.whiteritual.fr/)**.

Two decks with click wheels for standalone MPCs. Load two tracks from your drive, press SYNC, mix. No phone, no computer.

![Decks](docs/decks.png)

## What it does
- Two decks playing MP3, FLAC, WAV, AIFF and Ogg Vorbis from the SD card, a USB drive or the internal drive
- Finds the tempo, the beat, the bar and the key of each track, and remembers them
- Sync, key lock, key shift, tempo range up to ±50 %
- Loops, rolls, 8 hot cues per deck, slip, quantize
- 3-band EQ, filter, gain, crossfader and limiter
- 8 effects per deck to hold on the pads, stronger when you press harder
- "Good matches": the tracks that mix well with the one playing
- Headphone cue: left ear for the cue, right for the master (see below)

| | |
|---|---|
| ![Tracks](docs/tracks.png) | ![Mixer](docs/mixer.png) |
| ![Pads](docs/pads.png) | ![About](docs/about.png) |

## Install
On MPC OS 3.10.1 and later: unzip `Molette-DJ-<version>-mpc-sdk.zip` from the [releases](../../releases) into a folder named `VST2 Plugins` at the top of your drive, then restart the MPC. Load Molette DJ as an instrument on a new track.

MPC OS 3.x only. Not supported: M4A/AAC, Opus, protected files.

## Good to know
- **Tested on:** MPC Live II with MPC OS 3.11. If something crackles or crashes on yours, please [open an issue](../../issues) with your model and MPC OS version.
- **Two tracks are already on the decks** the first time you open it. Press play on A, SYNC on B, then play on B.
- **A new track** is analysed the first time you load it. It plays while that happens.
- **Tempo:** each track is read as one constant tempo. Live recordings that drift won't stay in sync. If the first beat is wrong, use Grid and Downbeat on the Settings page.
- **Headphones:** a plugin has one stereo output. To cue in your headphones, choose Settings > Output > Cue L, master R and use a splitter cable. The master is then mono.
- **Length:** 12 minutes per track at most.
- **Pads:** set them to chromatic notes from C1 (note 36). Bank A: decks. B: hot cues. C: rolls. D: effects.

## What it writes
- A `Molette DJ` folder at the top of the drive: track index, analyses, cue points.
- Colour messages to the device's internal MIDI port, to light the pads. Akai does not document this. Settings > Pad lights turns it off.

`Content/analyses` holds the tempo, key and waveform of the two included tracks; it is not a sample or a ROM. No network, no root, nothing in the MPC's own settings.

## Build
The source is in `plugins/MoletteDJ`. Copy it into Akai's MPC Plugin Builder SDK 1.2, then:

```
python3 plugins/MoletteDJ/ecran.py en
python3 tools/build.py plugins/MoletteDJ
```

For the French version, use `ecran.py fr`, copy `skins_fr` over `Plugin Skins` and write `fr` in `Content/langue.txt`.

## Who made this
**[White Ritual](https://www.whiteritual.fr/)**, a darkwave band from Strasbourg, France. Written by Ricardo Gomes (zNo), who founded the band.

Two of our own songs, "Blue Shadow" and "In & Out", are inside so you can mix right away. You can delete them.

- Website: https://www.whiteritual.fr/
- All our tools: https://www.whiteritual.fr/software/
- Our synth for the MPC: [NOCT-SYNTH](https://github.com/Supraheadstudio/noct-synth)
- Follow us: https://www.whiteritual.fr/links/
- Buy us a coffee, if you like: https://buymeacoffee.com/whiteritual
- Our music player for the MPC: [Molette](https://github.com/Supraheadstudio/molette)

If you reuse this code, please credit White Ritual and link to https://www.whiteritual.fr/. The MIT licence asks you to keep the copyright notice.

## Licence
Code: MIT. The list of features was inspired by [Mixxx](https://mixxx.org); no Mixxx code is used. Third-party parts, with thanks to GreasyCratez, Emilie Gillet (Mutable Instruments), David Reid and Sean Barrett: [LICENCES-TIERS.txt](LICENCES-TIERS.txt).
The songs, their cover, the band photo and the logo are not under the MIT licence: [LICENSE-AUDIO.txt](LICENSE-AUDIO.txt).

Not affiliated with Akai Professional or inMusic.
