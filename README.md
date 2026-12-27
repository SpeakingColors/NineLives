# Nine Lives

<p align="center"><a href="https://ko-fi.com/studio87"><img src="https://raw.githubusercontent.com/SpeakingColors/.github/main/assets/kofi-banner.svg" alt="Support Studio 87 on Ko-fi" width="440"></a></p>

Mastering and audio repair in one free plugin. An assistant matches your track to a target (a genre, or your own favourite tracks), fixes noise, hum, clicks and clipping, and leaves every module open for you to shape.

![The Nine Lives window, Assistant page](docs/screenshot.png)

**[Download the latest release](https://github.com/SpeakingColors/NineLives/releases/latest)**: Windows, macOS and Linux installers, an uninstaller and the manual in one zip.

## What it does

- **Assistant:** listens to the loudest part of your track, compares it with the target and sets the modules for you. Nine big sliders shape the result; one click undoes it.
- **Targets:** 20 genre targets, plus your own: import tracks (wav, aiff, flac, ogg, mp3), average several, star, tag, search, export and import them. Hear Ref plays the reference as loud as your master.
- **Repair:** noise, hum, clicks and crackle, clipping, left/right offset, steady whines, de-ess, de-reverb and de-plosive, with a running before and after spectrogram.
- **Nine modules in any order:** Rebalance, EQ (8 bands, any band dynamic), Softer Paws (resonances), Low End, MultiPaw (4 bands), ClawShaper, Warmth (4 bands plus a focus band), Width, Maximizer (4x oversampled clipper plus 5 ms lookahead limiter). Displays you can grab, presets per module, Delta.
- **The rest you need:** presets with a browser, A/B, undo with history, Gain Match, delay matched Bypass, LUFS and true peak meters, three colour looks, a window you can resize from every side.
- Works offline, collects nothing.

![EQ page with the band window](docs/tour/editor-eq-band.png)
![Repair page](docs/tour/editor-repair.png)
![Maximizer page](docs/tour/editor-max.png)

## Good to know

- Nothing was tuned by ear yet. Genre targets are formulas (rules of thumb), not measurements.
- Rebalance uses a simple filter split until a trained stem model is in.
- Latency is 2624 samples at 44.1 kHz (your DAW evens it out). Repair takes most of it, always, so switching tools never moves the track.
- The spike cleaner and the spectral box tool are in the design mockup, not in the plugin yet.
- The macOS installer was not tried on a real Mac.

## Install

- **Windows:** run the installer. Windows may show "unknown publisher" because it is not signed: More info, then Run anyway.
- **macOS:** see [docs/macos-install.md](docs/macos-install.md). The installer is not signed or notarized.
- **Linux:** double click `linux/NineLives-Setup`. It installs the plugin, the app and the manual, also for DAWs from Flathub.
- Signing policy: [docs/code-signing-policy.md](docs/code-signing-policy.md).

## For developers

- Engine tests: `sh tests/run.sh`. Window test (Linux): build with `-DNL_BUILD_WINDOW_TEST=ON` and run `NineLivesWindowTest` under `xvfb-run`: it uses the real window with a real mouse and keyboard.
- The design is `docs/mockups/NineLives_mockup_v2.1.html`: open it in a browser, it plays demo tracks. The plugin window is the same design, drawn natively.
- The pictures and `docs/tour/params.json` come from `tools/snapshot.cpp`; the manual is built from them by `tools/make_manual.py`.
- See [ROADMAP.md](ROADMAP.md).

## Licence

AGPL-3.0-or-later. See [LICENSE](LICENSE). The cat head is not covered by it, see [LOGO.txt](LOGO.txt). Fonts: Barlow Condensed, JetBrains Mono and Anton, SIL Open Font License, in `assets/fonts`.

## Support

Nine Lives is free and open source, part of the Studio 87 plugin suite. If you like it: https://ko-fi.com/studio87
