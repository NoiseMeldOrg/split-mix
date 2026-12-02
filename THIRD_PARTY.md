# Parts made by others

Split Mix is planned around these parts. None is in the repo yet. Phase 1 pins each version, confirms its license at that version, and updates this table. The About box and every installer carry this list.

| Part | Used for | License | Notes |
|---|---|---|---|
| JUCE 9 | The plugin framework: formats, loading other plugins, the screen | AGPLv3 | JUCE is also sold under a paid license. Split Mix uses the open source one. |
| Neural Amp Modeler Core | The built-in amp engine | MIT | By Steven Atkinson. Keep the license notice. |
| Eigen | Math for the amp engine | MPL 2.0 | Comes with Neural Amp Modeler Core. |
| VST3 SDK | The VST3 format | MIT | Comes with JUCE. Confirm the license of the copy JUCE ships. |
| CLAP and clap-juce-extensions | The CLAP format | MIT | JUCE cannot make CLAP plugins by itself yet. |
| LV2 | The LV2 format, on Linux | ISC | Comes with JUCE. Confirm the license of the copy JUCE ships. |
| pluginval | Checking the plugin in the automatic builds | GPLv3 | A test tool. It is not shipped. |
| Outfit (font) | Text on the screen | SIL Open Font License | |
| Unbounded (font) | The Split Mix name | SIL Open Font License | |

## Sounds

Amp captures and room recordings are not code, and each has its own license. They are listed in `design/content-permissions.md`, not here.
