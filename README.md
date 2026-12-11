# Voice2Lead by VR.FX

Sing, hum or scat a melody and get back a MIDI clip of a convincing tenor sax performance — notes, articulation keyswitches, velocity, CC11 dynamics and small pitch bends — ready to play through Native Instruments Session Horns Pro in FL Studio or PADLAB.

Status: milestones 1–3 plus two rounds of extras built. Round 1: 30 s 16-bit takes, MP3 import, keep-your-feel, preview, lead sheet. Round 2: scat syllables and growl → articulation, beatbox → drums, comping across kept takes. Milestone 4 look: the VR.FX logo bar, chrome/glass controls, keyboard navigation. Round 5: Triggers panel (when each articulation plays), turns and trills, max note length, and a warning when FL sends silence. Round 6: Octave (Auto fits the horn), Trumpet 2, six horn styles, Save voice take as WAV, notes-only clips name the horn for PADLAB. Ready for testing in FL Studio: see [docs/testing/](docs/testing/).

- Build it: [BUILDING.md](BUILDING.md)

- Design: [docs/superpowers/specs/2026-12-05-voice2lead-design.md](docs/superpowers/specs/2026-12-05-voice2lead-design.md)
- Original blueprint: [docs/blueprint/](docs/blueprint/)
- Coding rules for AI assistants: [AGENTS.md](AGENTS.md), from [Ponytail](https://github.com/DietrichGebert/ponytail) (MIT, © Dietrich Gebert)

Stack: C++ / JUCE / CMake, VST3 + Standalone, Windows 11, Visual Studio 2026.
