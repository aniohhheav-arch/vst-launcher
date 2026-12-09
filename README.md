# VST Launcher

Turns VST3 plugins into standalone Windows apps.

1. Run `VST Launcher.exe` from anywhere (even straight from the zip): it installs itself in `Documents\VST Standalones`.
2. Run it. It lists every VST3 plugin in `C:\Program Files\Common Files\VST3`.
3. Tick the ones you want and press **Create standalones**. You get one `.exe` per plugin
   (e.g. `TAL-NoiseMaker.exe`) plus `standalones.ini`, which says which plugin each exe opens.

Each standalone has audio output, all MIDI keyboards switched on, an on-screen keyboard,
preset save/load and a Panic button. The plugin's sound is saved when you close it and
every minute (`%APPDATA%\VST Launcher\States`).

You can also drop a `.vst3` onto `VST Launcher.exe` to open it once.

## Stream Deck (DECKSTUDIO)

Every standalone always listens to a loopMIDI port named **DeckStudio**, even if it was set up
before that port existed. MIDI channel 16 on any input is the launcher's remote control:

| Message (channel 16) | Does |
|---|---|
| CC 29, value > 0 | next preset |
| CC 28, value > 0 | previous preset |
| Program Change n | preset n + 1 |

"Presets" are the sounds you saved with **Save preset**, in name order. Only if you haven't saved
any does it step through the plugin's own program list. The current one is shown in the toolbar. In DECKSTUDIO pick the
instrument **VST Launcher standalone** on a Preset Step key.

VST2-only plugins (`.dll`) are not supported, only VST3.

Built with JUCE 9 by GitHub Actions: the latest exe is on the `build` branch.
