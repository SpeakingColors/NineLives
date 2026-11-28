# Nine Lives

<p align="center"><a href="https://ko-fi.com/studio87"><img src="https://raw.githubusercontent.com/SpeakingColors/.github/main/assets/kofi-banner.svg" alt="Support Studio 87 on Ko-fi" width="440"></a></p>

Mastering and audio repair in one free plugin. An assistant matches your track to a target, fixes noise, hum, clicks and clipping on its own, and lets you save your own reference tracks as targets.

![Nine Lives design mockup](docs/screenshot.png)

*This picture shows the design mockup. The picture further down is the real plugin window.*

## Status

Early development. Two things exist:

1. **The mockup** in `docs/mockups/` (open the HTML file in a browser). It runs a real audio engine in the browser and is the design the plugin is built to: Assistant, Repair and Modules pages, demo tracks.
2. **A development plugin build** (VST3 and standalone, built by GitHub Actions for Linux, Windows and macOS). It has the C++ sound engine and the Modules page for all nine modules: Rebalance (simple split for now), EQ (with dynamic bands), Softer Paws, Low End, MultiPaw, ClawShaper, Warmth (per band plus focus band), Width and the Maximizer (4x oversampled clipper plus 5 ms lookahead limiter), with loudness and true peak meters.

Not in the plugin window yet: presets, installers and the manual. The Repair page is in (nine tools, scan, undo); spectral spikes and the box tool are not. There is no release yet; development builds are on the Actions tab. Reported latency is 2624 samples at 44.1 kHz (Repair 2303, always; limiter 220, clipper oversampling 53, Warmth oversampling 48).

![Nine Lives plugin window, Rebalance page (rendered from the real plugin)](docs/plugin-window-rebalance.png)
![Nine Lives plugin window, Softer Paws page (rendered from the real plugin)](docs/plugin-window-softer-paws.png)
![Nine Lives plugin window, EQ page (rendered from the real plugin)](docs/plugin-window-eq.png)

Engine tests: `sh tests/run.sh` (band splits add up flat, the limiter never overshoots, loudness meter against a reference tone, and more). The mockup was tested in a headless browser. Nobody has listened to either by ear yet.

## What it does

- **Assistant:** listens to the loudest part of your track, compares it with a target and sets EQ, multiband compression, width and the Maximizer. Changing the target, style or sliders re-masters within seconds.
- **Targets:** built-in genre targets, plus your own: import tracks, save them to a browsable list (tags, favourites, search, export and import).
- **Repair built in:** noise, hum, clicks and crackle, clipping, left/right time offset, steady whines, short spectral spikes, de-ess, de-reverb, de-plosive and a manual spectral box tool. The assistant applies what the track needs before mastering.
- **Hands on:** drag the Rebalance bands, click an EQ dot for a small window with shape, gain, Q and the dynamic options, presets per module (starting points plus your own).
- **Modules:** Rebalance, EQ (8 bands, dynamic), Softer Paws (resonance), Low End, MultiPaw (4 bands), ClawShaper, Warmth (4 bands plus a narrow focus band), Width, Maximizer (clipper plus 5 ms lookahead limiter).
- **Demo tracks** (generated in the page, dull and quiet on purpose so there is something to fix): house, uplifting trance, hardstyle, happy hardcore, drum and bass, progressive house.

## Known limits of the mockup

- Rebalance (vocal, drums, bass) uses a simple filter split as a stand-in. The plugin needs a trained stem model.
- Repair finds beeps and pings only when they stand out; beeps hidden inside a dense loud mix are not found.
- Very loud targets (hardstyle and similar) need heavy clipping on the demo material; the assistant says how hard the clipper and limiter work and when it gets too hot.

## Planned

- C++ core with tests, JUCE editor ported from the mockup, VST3 for Linux first, then Windows and macOS.
- Offline installers with a manual and an uninstaller.

See [ROADMAP.md](ROADMAP.md).

## Licence

AGPL-3.0-or-later. See [LICENSE](LICENSE).

## Support

Nine Lives is free and open source, part of the Studio 87 plugin suite. If you like it: https://ko-fi.com/studio87

## Install notes
- **Windows:** run the installer. Windows may show "unknown publisher" because it is not signed: More info, then Run anyway.
- **macOS:** see [docs/macos-install.md](docs/macos-install.md). The installer is not signed or notarized; the easiest way is to download the .pkg with Terminal.
- **Linux:** Flatpak extension (`flatpak install --user linux/NineLives-flatpak-25.08.flatpak`) or copy `Nine Lives.vst3` to `~/.vst3`.
- Signing policy: [docs/code-signing-policy.md](docs/code-signing-policy.md).
- The manual (`tools/make_manual.py`) is built from `docs/tour`: re-run the snapshot tool and copy `params.json` and the pictures there whenever the window or parameters change.
