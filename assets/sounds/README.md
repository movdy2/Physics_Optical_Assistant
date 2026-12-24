# Application sound effects

The application includes six simulation effects and three UI effects, all loaded by `SoundManager`:

| Clip | App event |
| --- | --- |
| `collision.wav` | A moving photon/electron reaches the double-slit detector |
| `bounce.wav` | The user calculates a total-internal-reflection case |
| `launch.wav` | An experiment's motion changes from stopped to running |
| `gravity_on.wav` | Gravity-enabled event (reserved; no current optics experiment models gravity) |
| `gravity_off.wav` | Gravity-disabled event (reserved; no current optics experiment models gravity) |
| `reset.wav` | An experiment's parameters are reset |
| `button_click.wav` | Push-button activation when it does not change pages |
| `page_navigate.wav` | User navigation to a different app page |
| `item_move.wav` | Completed drag of a movable item, ray, or measurement marker in an optical diagram |

The clips are short, uncompressed PCM WAV files, signed 16-bit, mono, and 44.1 kHz. To customize one, replace the matching filename with another short PCM WAV in this format. Keep peaks comfortable and tails short; these are effects, not background music. Source links, source-to-clip mapping, and the CC0 license are recorded in [`SOURCES.md`](SOURCES.md) and [`LICENSE-CC0-1.0.txt`](LICENSE-CC0-1.0.txt).

The application reads from `assets/sounds` beside its executable. CMake copies this directory into the build output and installs it beside the application. If a clip is absent or cannot be loaded, that effect is disabled and a warning is logged; the rest of the app continues normally. The Settings menu contains a persistent **Sound volume** slider (default 65%) and **Mute sound effects** toggle; the `M` shortcut remains available outside text-entry controls.

The Qt event contract exposes collision, bounce, gravity-change, body-spawn, and reset events without adding Qt or audio dependencies to the numerical core. The double-slit particle simulation publishes a collision when a moving photon/electron reaches its detector; the Refraction & TIR page publishes a bounce when the user calculates a valid total-internal-reflection case. Experiment motion and reset actions publish their existing launch/reset events. No current optics experiment models gravity, so gravity-change events remain available for a future suitable producer rather than being emitted for an unrelated control.
