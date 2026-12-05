# VST Launcher

Turns VST3 plugins into standalone Windows apps.

1. Put `VST Launcher.exe` in a folder, e.g. `Documents\VST Standalones`.
2. Run it. It lists every VST3 plugin in `C:\Program Files\Common Files\VST3`.
3. Tick the ones you want and press **Create standalones**. You get one `.exe` per plugin
   (e.g. `TAL-NoiseMaker.exe`) plus `standalones.ini`, which says which plugin each exe opens.

Each standalone has audio output, all MIDI keyboards switched on, an on-screen keyboard,
preset save/load and a Panic button. The plugin's sound is saved when you close it and
every minute (`%APPDATA%\VST Launcher\States`).

You can also drop a `.vst3` onto `VST Launcher.exe` to open it once.

VST2-only plugins (`.dll`) are not supported, only VST3.

Built with JUCE 9 by GitHub Actions: the latest exe is on the `build` branch.
