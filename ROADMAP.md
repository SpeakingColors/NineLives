# Roadmap

1. Mockup (done, v1.4): modules, assistant, repair, targets, six demo tracks.
2. C++ core with tests. Done: EQ with dynamic bands, Low End, MultiPaw, Warmth, Width, Maximizer, loudness and true peak. Also done (step 1): Rebalance (stand-in split), Softer Paws (24 fixed bands, attack and release), ClawShaper, 4x oversampled clipper, 2x oversampled Warmth. Done (step 2): Low End punch, genre targets, track analysis (60 bands, side per region, LUFS, true peak), the assistant rules in `include/nl/Assistant.h` (EQ least-squares fit with a second look, MultiPaw, ClawShaper, width, Softer Paws aim, Warmth per band, Maximizer search checked through the real engine). To do: repair engine.
3. Stem model for Rebalance: choose a model and check its licence and speed first.
4. Assistant v2: optimise the settings against the target instead of the current rule of thumb.
5. JUCE editor ported from the approved mockup; the mockup stays the reference. Done: frame, Modules page for all nine modules (Rebalance columns, Softer Paws bars, ClawShaper), meters. Done (step 3, part 1): Assistant page (20 genre targets, style, 9 macro sliders, loudness shortcuts and lock, include chips, Learn my track with undo, live re-match after a control moves, what-changed cards); the plugin keeps the last 40 s of input for Learn. To do: Repair page, remaining module displays, band window, presets, cat logo, looks.
6. Installers, manual and uninstaller for Linux, Windows and macOS.
