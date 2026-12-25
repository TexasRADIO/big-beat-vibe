# Where the code and sounds come from

The Big Beat is free software under the GNU General Public License, version 3 only (`LICENSE`).

| What | Origin | Licence |
| --- | --- | --- |
| The instrument, the voices, the effects, the VIBE FM layout (`core/`, `voice/`, `vibe/`) | Texas Radio | GPL-3.0-only |
| 808 circuit models and the fast maths (`vendor/x0x/drum808*`, `fastmath.h`) | X0X, a fork of Felucca (Hügelton Instruments); the 808 after 8W8 (athousanddetails), the TR-808 service notes and Werner / Abel / Smith. See `vendor/x0x/UPSTREAM_LICENSING.md` | GPL-3.0-only |
| The six-operator FM renderer (`voice/fm6_core.inc`) | msfa: Google Inc. 2012, Pascal Gauthier 2016-2025; C port for Felucca by Leo Kuroshita, 2026 | Apache-2.0 (`LICENSES/Apache-2.0-msfa.txt`) |
| 24 FM percussion voices (the last of `voice/generated/bb_fm6_drums.h`) | the M-VAVE FM-1's factory bank, from M-VAVE's open firmware repository. See `data/fm1-factory/README.md` | Apache-2.0 |
| The lettering (`ui/bb_name.inc`, `ui/bb_bpm.inc`) and the artwork | Will, for Texas Radio | with the project, all rights with Texas Radio |
| The VIBE FM SDK it is built with (not in this repository) | Sven Trogus | Apache-2.0 |

No recordings are in this repository or in the firmware. Every sound is made in code; a sound becomes a recording
only when the player samples the audio input.
