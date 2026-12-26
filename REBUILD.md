# The Big Beat · VIBE FM · 1.0.0-beta.1

Use Zig 0.13.0, Python 3, a POSIX shell and the VIBE FM SDK at bf4b58f8d85a8ead9baae9d456412a438deaa630. Extract the complete ZIP. Run this in the folder containing this file, choosing a new output directory outside the source folder. Set ZIG to the compiler executable if it is not on PATH.

    python3 rebuild.py /path/to/vibe-fm-sdk ../verification

The helper adds -g0 to a local copy of the SDK compiler command and normalizes the intermediate package with vibe/hub_pack.py. Use verification/big-beat.zip. The SDK installation stays untouched. The helper compares all four delivered files, the offline manual and First Bar against the release checksums, then verifies the compressed archive. A different compression library can change the archive without changing its contents.

Open The-Big-Beat-Guide.html for the full illustrated manual and vibe/BB-VIBE-First-Bar.html for a first session. Both work offline.

The four display tables are included. To regenerate them on the originating Mac, see the optional tools in typography/.
