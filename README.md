# Astralis: Shattered Skies

An original sky-island action-platformer prototype for PC and Wii U homebrew. The visual direction is cloud-blue, white, deep navy and soft gold, with a custom hero, cloudling creatures, sky shards, floating islands and a ruby-set cloud-gold sword.

## What is in this upgrade

- A procedurally built, stylised humanoid hero instead of the original placeholder rectangle, with layered clothes, face, hair, gold trim, scarf trail and the ruby-hilt sword.
- Textured floating-island tops, stone sides, cloud undersides, atmospheric cloud banks and distant sky-island silhouettes.
- A small 3x2 material atlas plus individual PNG/BMP source textures for mist, stone, grass, cloth, gold and prism materials.
- Cloudling patrols, a cloud guardian boss, shard collectibles, Gale Spark and Cirrus Veil power-ups, sword attacks and a victory overlay.
- Persistent input edge history, moving-platform carry and a short damage cooldown to make controls and collisions less frustrating.
- Wii U CMake packaging and a GitHub Actions workflow that uploads `.wuhb` and `.rpx` build artifacts.

## Controls

| Action | Keyboard | SDL game controller |
|---|---|---|
| Move | WASD / arrow keys | Left stick / D-pad |
| Jump | Space / Enter | A |
| Dash | Left Shift / Z | B |
| Sword slash | C / F | X |
| Ground slam | E | L/R shoulder |
| Camera | J / L | Right stick |
| Pip hint | Q / H | Y |
| Quit | Escape | Start + Back |

Hold jump while falling after collecting Cirrus Veil to glide. Gale Spark grants an extra mid-air dash. Find eight sky shards to wake the shrine guardian.

## Build from GitHub Actions

1. Create or open your own GitHub repository.
2. Upload the **contents** of this folder to the repository root (the `.github` folder must be included).
3. Push to `main` or `master`, or open **Actions** and run **Build Astralis for Wii U** manually.
4. Open the completed workflow run and download the `astralis-wiiu-build` artifact.
5. For Aroma, copy `astralis.wuhb` to `sd:/wiiu/apps/astralis/astralis.wuhb` and launch it through your homebrew menu.

The workflow uses the official devkitPro Wii U toolchain container, which includes the Wii U development toolchain and portlibs (including the SDL2 Wii U library). The CMake file packages the `assets` directory into the WUHB; the game loads the atlas from `/vol/content/textures/sky_atlas.bmp` on Wii U.

## Local desktop build

Install SDL2 development headers and CMake, then run:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

Run `build/astralis` from the build directory so its copied `assets/` folder is alongside the executable.

## Important production-status note

This is an upgraded, playable **prototype foundation**, not a finished AAA/retail production. The current game is still a single curated World 1 route; it is not yet a seamless multi-island open world. The character and environment are procedural meshes with a material atlas, not a full skeletal character rig or a modern shader/animation pipeline. The Wii U workflow is prepared, but this environment does not contain the Wii U compiler or physical hardware, so the `.rpx`/`.wuhb` build and real-console performance have not been verified here. Run the workflow, then test the resulting bundle in Cemu and on your own Wii U before calling it a release build.

The custom CPU rasterizer is intentionally used instead of relying on `SDL_RenderGeometry`, which is a newer SDL2 API than the legacy Wii U SDL2 ports expose. The renderer uses a low-resolution depth-buffered frame and uploads it as one SDL streaming texture each frame; final performance must be measured on the target hardware.

## Folder map

- `src/main.cpp` — game source
- `assets/textures/sky_atlas.bmp` — runtime 3x2 atlas
- `assets/textures/*.png` — editable texture source images
- `assets/meta/` — icon and WUHB splash images
- `.github/workflows/main.yml` — GitHub Actions Wii U build
- `CMakeLists.txt` — desktop/Wii U CMake configuration
