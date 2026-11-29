# Build and test checklist

## Continuous integration

- Confirm the GitHub Actions run uses the devkitPro Wii U toolchain and the official Wii U SDL2 portlib.
- Confirm the configure step selects the CafeOS/Wii U cross-compiler rather than the host compiler.
- Confirm both `astralis.rpx` and `astralis.wuhb` are created and the bundle contains the `assets` content directory.
- Download the `astralis-wiiu-build` artifact from the completed Actions run.

## Emulator / hardware smoke test

- Launch into the title screen; start the intro and reach World 1.
- Check that the material atlas appears (blue cloud cloth, grass, stone and gold should not be flat solid boxes).
- Check keyboard/controller input edges: a held jump must not repeatedly jump after landing; slash should fire at its cooldown.
- Land on both moving platforms and verify the player is carried with them.
- Collect shards, both power-up types, and the secret medal; confirm counters and hints.
- Hit a cloudling and the guardian; verify the brief invulnerability window prevents repeated damage every frame.
- Defeat the guardian; confirm the victory overlay appears and restart works.
- Check audio, frame pacing, camera movement, and GamePad/TV output on the exact console environment you plan to use.

## Known limitations to address before a public release

- One curated World 1 route, not a seamless explorable hub with several islands.
- Procedural mesh animation rather than a weighted skeletal rig and authored animation clips.
- CPU triangle rasterization is a compatibility path, not a final console-optimized renderer.
- No save data, settings menu, checkpoint system, accessibility options, complete enemy roster, or full level art pass yet.
