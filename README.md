# UNIT 3P
Six voice polyphonic synthesizer by Transistor Labs. VST3, AU and standalone.
The sound engine (`Source/Engine/Unit3PEngine.h`) is calibrated against a SPICE simulation of the original circuits.

- `Source/Sequencer.h`  step sequencer: 8 patterns, 16/32 steps, 6 notes per step, chance, gate and parameter locks
- `Source/Processor`    parameters, MIDI, host sync, project state
- `Source/Presets`      factory sounds, banks C and D, the user's library
- `Source/Editor, Lcd, SeqView, Look`  the window
- `Resources`           panel artwork, fonts with their licences, the 96 factory sounds (A-B originals, E-H by Transistor Labs)
- `Tests`               checks of sound, timing and window; writes pictures of the window

Builds never start by themselves: Actions > Build UNIT 3P > Run workflow, with the version tag. The result is a draft release that only the owner sees.

Copyright Transistor Labs. All rights reserved. Parts by others: see `Docs/Licences.txt`.
