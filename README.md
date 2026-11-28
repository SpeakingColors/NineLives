# Nine Lives

<p align="center"><a href="https://ko-fi.com/studio87"><img src="https://raw.githubusercontent.com/SpeakingColors/.github/main/assets/kofi-banner.svg" alt="Support Studio 87 on Ko-fi" width="440"></a></p>

Mastering and audio repair in one free plugin. An assistant matches your track to a target, fixes noise, hum, clicks and clipping on its own, and lets you save your own reference tracks as targets.

![Nine Lives design mockup](docs/screenshot.png)

*The picture shows the design mockup, not a compiled plugin window.*

## Status

Design stage. The interactive mockup is in `docs/mockups/` (open the HTML file in a browser). It runs a real audio engine in the browser, so the modules and the assistant can be tried with the built-in demo tracks or your own file. There is no plugin build to download yet; the plugin will be built to look and behave like the mockup.

Tested in a headless browser: loudness lands within about 0.1 LUFS of the target on most demos, repair removes the planted problems, no overlaps in the layout audit. Nobody has listened to it by ear yet.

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
