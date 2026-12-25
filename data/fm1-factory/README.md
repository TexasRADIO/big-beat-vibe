# The FM-1's own factory DX7 bank

`fm1-v15-factory.vmem`: the 128-voice DX7 bank (VMEM, 128 bytes a voice) that ships on the M-VAVE FM-1. It is
decoded byte for byte from `app/fm_factory.inc` of M-VAVE's open firmware repository (github.com/m-vave/fm1_open),
which extracts it, with no parameter or order changes, from M-VAVE's V15 recovery image FM-1_015.fwsc and
licenses it under Apache-2.0 (see that repository's THIRD_PARTY.md).

VMEM SHA-256: `ecad0b8620f9d784d46c8da1e3c5de02c40214649ed8dec218026431046aad25` (the hash M-VAVE's
`tools/Generate-Factory-DX7.mjs` pins).

Big Beat plays 24 of its last 32 voices (96 to 127, the percussion and effects group) as engines, unchanged,
through the FM6 drum adapter: `tools/gen_fm6_drums.py` (FM1_FACTORY). Joe, 29 November 2026: "have we made full
usage of the DX7 percussion sounds that would have come on the unit?" Joe has said M-VAVE's rights are no concern
for Big Beat; the bank's own licence is Apache-2.0 in any case.
