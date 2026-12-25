# WatchDogsiOS

**Watch Dogs for Xbox 360, statically recompiled to native ARM64 for iOS with direct Metal rendering.**

ReXGlue translates the game's executable. The app reads the city, films and sound from the player's own two disc images. This repository contains the build scripts, host code and patches. Keep the images, generated sources, compiled app, signing material and shader recordings private.

The game is also in [Xenith](https://github.com/ibuhs/Xenith), one app for all of these ports.

## Contents

[Status](#status) · [How it works](#how-it-works) · [What you need](#what-you-need) · [Build](#build) · [Install and run](#install-and-run) · [Controls](#controls-hud-and-settings) · [Cheats](#cheats) · [Performance](#performance) · [Technical notes](#technical-notes) · [Repository layout](#repository-layout) · [License](#license)

## Status

| Area | State |
| --- | --- |
| iPhone Duo | Played for 14 minutes from a new game, at 30 FPS |
| macOS test build | Prologue, open city by day and night, driving, gunfights, police chases, hacking, gun shop, map, saving and continuing. Most missions of Acts 1 and 2 were opened one after another and played for a few minutes each |
| Cheats | All switches and gifts work, see [Cheats](#cheats) |
| Not tested | Any mission after the opening played to its end, Acts 3 to 5 on a phone, the touch controls in a chase |
| Not available | Online play. The game says that it cannot reach the Ubisoft servers |

### Known issues

- A shader that nobody has recorded yet pauses the game for a moment the first time it is drawn.
- The first launch builds all recorded shaders, which took 77.6 s on an iPhone Duo.

## How it works

```mermaid
flowchart LR
  ISO[Two disc images] --> V[Verify and stage]
  V --> X[game.xex]
  X --> R[ReXGlue] --> C[C++] --> A[ARM64 app]
  ISO --> A
  A --> M[XeniOS Metal renderer]
```

| Component | Role |
| --- | --- |
| CPU | ReXGlue 0.13.1 translates PowerPC functions ahead of time |
| GPU | The Metal driver translates Xbox 360 shaders and records pipelines |
| System | The patched runtime handles guest memory, files and input. RemoteIO plays sound on iOS |

## What you need

Use an Apple Silicon Mac with Xcode, the iPhoneOS SDK, CMake 3.25 or later, Ninja, Python 3, the ReXGlue 0.13.1 ARM64 SDK, MoltenVK and a Release Ninja build of XeniOS. The Metal driver requires iOS 26 or later. Use your own development signing identity and provisioning profile.

### Verified disc revisions

| Title ID | Media ID | Version | Disc |
| --- | --- | --- | --- |
| 555308B7 | 1DEB466B | 0.0.0.6 | 1 of 2, the install disc |
| 555308B7 | 54A95DF1 | 0.0.0.6 | 2 of 2, the play disc |

[disc-manifest.json](disc-manifest.json) pins the executable hashes. **The game needs both discs**: Disc 2 holds the program and the spoken lines, Disc 1 holds the city, the films and the other sound.

## Build

Run from the project root. Use a private working directory under `local/`.

### 1. Translate the game code

```sh
rexglue_sdk='/path/to/extracted/rexglue-sdk'
iso='/path/to/Watch Dogs.iso'   # Disc 2
python3 stage.py "$iso"
(cd local && "$rexglue_sdk/bin/rexglue" codegen watchdogs_manifest.toml)
```

`stage.py` verifies the disc and extracts its executables. Codegen translates `game.xex`, about 165,500 functions.

### 2. Build the iOS runtime

The released ReXGlue 0.13.1 libraries target macOS, so the runtime is built from source with the [runtime patches](runtime-patches) applied. Set `moltenvk_ios` to the full path of `static/MoltenVK.xcframework/ios-arm64/libMoltenVK.a` in the MoltenVK package.

```sh
git clone --branch v0.13.1 --recurse-submodules \
  https://github.com/rexglue/rexglue-sdk.git local/rexglue-source
for patch in runtime-patches/*.patch; do
  git -C local/rexglue-source apply "$PWD/$patch" || exit 1
done
moltenvk_ios='/path/to/ios-arm64/libMoltenVK.a'
ios_sdk=$(xcrun --sdk iphoneos --show-sdk-path)
cmake -S local/rexglue-source -B local/rexglue-source/out/build/ios-arm64 -G Ninja \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=18.0 \
  -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY -DCMAKE_MACOSX_BUNDLE=OFF \
  -DCMAKE_BUILD_TYPE=Release -DREXGLUE_BUILD_TESTS=OFF -DREXGLUE_ENABLE_TRACY=OFF \
  -DIconv_IS_BUILT_IN=OFF -DIconv_LIBRARY="$ios_sdk/usr/lib/libiconv.tbd" \
  -DREXGLUE_IOS_MOLTENVK_LIBRARY="$moltenvk_ios"
cmake --build local/rexglue-source/out/build/ios-arm64 --parallel 8 --target \
  rexapp rexxam rexxbdm rexfilesystem rexapu rexhid rexui rexgpu-xenos-vulkan \
  rexapu-sdl3 rexhid-sdl3 rexui-sdl3
```

The app expects the finished `.dylib` files in `local/rexglue-source/out/ios-arm64`.

### 3. Build the Metal driver

Build XeniOS for iOS first. The driver applies the [renderer patches](metal-driver/patches) to local copies of the affected source files. When Xcode has replaced the SDK version the XeniOS build was configured with, the scripts use the installed SDK.

```sh
XENIOS_SOURCE='/path/to/XeniOS' \
XENIOS_BUILD='/path/to/XeniOS/ios-release-build' \
REXGLUE_SDK="$rexglue_sdk" \
  metal-driver/build-ios.sh
```

The result is `local/xenios-gpu/ios/librexgpu-xenos-metal.dylib`.

### 4. Build the app

```sh
cmake -S ios-app -B local/build-ios -G Ninja \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=18.0 \
  -DCMAKE_BUILD_TYPE=Release -DREXGLUE_RECOMP_OPTIMIZATION=O1 \
  -DREXGLUE_SDK="$rexglue_sdk" -DREXGLUE_IOS_SOURCE="$PWD/local/rexglue-source" \
  -DWATCHDOGS_METAL_DRIVER="$PWD/local/xenios-gpu/ios/librexgpu-xenos-metal.dylib"
cmake --build local/build-ios --parallel 8
```

Place your own recorded `555308B7.xsh` and `555308B7.metal.xpso` in `local/shader-store/` before configuring to bundle them. Without recordings the app builds each pipeline on first use. See [Shader compilation](#shader-compilation).

### Windowed macOS build for testing

Build XeniOS for macOS with Ninja and LTO disabled. Set `XENIOS_SOURCE` and `XENIOS_BUILD` to the source and Mac build directories, respectively.

```sh
REXGLUE_SDK="$rexglue_sdk" sh metal-driver/build-mac.sh
cmake -S local -B local/build-mac -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DREXGLUE_RECOMP_OPTIMIZATION=O1 \
  -Drexglue_DIR="$rexglue_sdk/lib/cmake/rexglue"
cmake --build local/build-mac --parallel 8
cp local/xenios-gpu/librexgpu-xenos-metal.dylib local/build-mac/
local/build-mac/watchdogs --app.root="$PWD/local/mac-run" --title.game_root="$iso" \
  --gpu.driver=metal --apu.mute=true --ui.fullscreen=false --hid.shared_pads=true --kernel.headless=true
```

`WATCHDOGS_INPUT=<file>` attaches a scripted gamepad that plays the commands written to that file ([input_script.cpp](mac-app/input_script.cpp)). Disc 1 has to lie next to Disc 2 as `Watch Dogs Disc 1.iso`.

## Install and run

Sign the libraries in `local/build-ios/watchdogs.app/Frameworks` first. Embed a development profile for `org.watchdogsrecomp.ios` and sign the app with matching entitlements. Install the signed app on the provisioned device. Use Finder file sharing to put both discs in the app's Documents folder, with exactly these names:

| File | Contents |
| --- | --- |
| `Watch Dogs.iso` | Disc 2, the play disc |
| `Watch Dogs Disc 1.iso` | Disc 1, the install disc |

The two images take 17.5 GB. Nothing is installed from them: the app reads Disc 1 where it is.

## Controls, HUD and settings

Use a gamepad or the touch controls. Press A at the title. The game then reports that it cannot reach the Ubisoft servers: X skips that page. In the city, Y enters cars and starts missions at their markers, X hacks, and Back opens the map. The overlay includes a movable control layout, Fit and Fill modes, frame rate, memory and thermal status.

In Settings, **Background shader compilation** takes effect after fully closing and reopening the game. It defaults to off. Turning it on can reduce pauses when new effects appear, but some draws still have to wait and effects can briefly look wrong. Both modes prebuild recorded pipelines at launch.

### Cheats

The **Cheats** button next to Settings opens a panel over the running game. Every switch is off when the game starts.

| Switch | Effect |
| --- | --- |
| Invincible | No damage, also after a reload |
| Unlimited Ammo | Shots use up neither the clip nor the spare ammunition |
| Unlimited Focus | Focus does not run out. It still ends when you end it |
| Unlimited Battery | Hacking does not drain the phone |
| Indestructible Car | The car you drive takes no damage |
| No Police | Ends a chase and prevents new ones. Turn it off if a mission needs a chase |

Buttons give $10,000, 5 skill points or 1,000 XP, and set the time of day to morning, noon, evening or night. They work while you play, not in menus, films or loading screens.

## Performance

Measured on an iPhone Duo on 19 December 2026: the first launch after installing, a 14-minute session at heat level 2, from the menus through the opening into play. Each window is 300 frames.

| Part | Windows | Mean | At 29.9 FPS or more | Longest frame | GPU busy |
| --- | --- | --- | --- | --- | --- |
| Play, the last 8 minutes | 48 | 29.96 FPS | 45 of 48, lowest 29.2 | 148 ms | 43–81% |
| Everything after the first loading screen | 70 | 29.97 FPS | 67 of 70 | 148 ms | 24–81% |

The game itself runs at 30 FPS. Graphics and game together used at most 2.26 GB, with 1.1 GB left below the limit for an app without the larger memory entitlement. Building 6,472 recorded pipelines took 77.6 s on that first launch.

## Technical notes

The [manifest](watchdogs_manifest.toml) maps the register save and restore routines (`setjmp` at `0x838B7B90`, `longjmp` at `0x838B7E60`), gives one function its size and translates `vexptefp` exactly. [game_fixes.cpp](game_fixes.cpp) holds the hooks into the game's code. All 500 jump tables in the executable were compared with their data and are right.

### The cheats

The retail program still reads four of its developers' own flags, kept in the object that is filled from `DefaultGameConfig.xml`: unlimited spare ammunition, battery and Focus, and a car that takes no damage. Others in the same object, such as `GodMode` and `IgnorePlayer`, are read by nothing. Invincibility and the police use the functions behind the game's mission scripts, the clip is put back after each shot, and the gifts change the game's own counters. All of it runs on the game's main thread. See [cheats.cpp](cheats.cpp).

### The install disc

On a console the play disc starts a small program, `default.xex`, that copies two folders of Disc 1 (7.0 GB) to the hard disk and then starts `game.xex`. The port starts `game.xex` directly. When the game looks for the two installed packages, a hook mounts the Disc 1 image as a second device and links the drives `cache_1:` and `cache_2:` to its folders. A second hook answers the game's question of how its disc is stored, which the runtime leaves open.

### Memory at exact addresses

The engine lays out its own heap: it asks for physical memory at one exact address after another and later finds a block by masking its address. The runtime rounds the end of such a request up by one page, so small-page blocks came out 4 KB too high and reached into memory nobody owned. The game then stopped with "Unknown file with ReadFile()". Two hooks on the game's allocation functions name the range so that the runtime does not round it.

### Waiting for the GPU

The Direct3D library asks whether the GPU has caught up in a loop without a pause (`sub_824BD748`). The check now yields for the first millisecond of a wait and then sleeps 0.1 ms at a time.

### Thread names

The game starts a thread and names it at once from outside. In the runtime the new thread stores its own first name at the same time, and when the two met, a string was freed twice and the app aborted. The name now waits until the new thread has started.

### Shader compilation

The app merges bundled recordings into its cache and displays **Preparing shaders** while Metal builds stored pipelines. A previously unseen shader can pause the game on first use. On macOS the store is under `~/Library/Caches/rexgpu-xenos-metal/shaders/shareable/`. Use [the merge tool](tools/merge_shader_store.py) with only this title's recordings. Keep the files private because they contain game code.

### Leaving the app

iOS refuses GPU work from an app in the background. The app therefore finishes the submitted work and holds the renderer when it loses the foreground, and goes on when it returns. On macOS the same call was made during play for 5, 0.2, 0.1 and 20 seconds, and the game went on each time.

### Runtime patches

| Patch | Purpose |
| --- | --- |
| [0001](runtime-patches/0001-darwin-vm-region.patch) | Memory region queries on Darwin |
| [0002](runtime-patches/0002-ios-runtime-build.patch) | Build the runtime libraries for iPhoneOS |
| [0003](runtime-patches/0003-ios-metal-presentation.patch) | Present through the UIKit window's Metal layer |
| [0004](runtime-patches/0004-ios-guest-memory.patch) | Guest memory backing on iOS |
| [0005](runtime-patches/0005-stream-large-disc-images.patch) | Read large disc images in chunks when a whole-file mapping fails |
| [0006](runtime-patches/0006-ios-gpu-timing.patch) | GPU timing for the HUD |
| [0007](runtime-patches/0007-sdl-display-pixel-density.patch) | Selectable output pixel density |
| [0008](runtime-patches/0008-integer-resolve-destinations.patch) | Correct integer-format render-target copies |
| [0009](runtime-patches/0009-readback-size-limit.patch) | `gpu.xenos.readback_resolve_max_kb` |
| [0010](runtime-patches/0010-idle-yield-sleep.patch) | Idle workers sleep instead of spinning |
| [0011](runtime-patches/0011-guest-memory-uploads-at-submission-start.patch) | `gpu.vulkan.upload_guest_memory_at_submission_start` |
| [0012](runtime-patches/0012-pause-gpu-while-inactive.patch) | Stop GPU work while the app is not active |
| [0013](runtime-patches/0013-resolve-to-texture.patch) | `gpu.xenos.resolve_to_texture` |
| [0014](runtime-patches/0014-no-placeholder-pipelines.patch) | No render-thread stalls for shader compilation |
| [0015](runtime-patches/0015-reset-gpu-ring-on-initialization.patch) | Reset both GPU ring positions when a ring is initialized again |
| [0016](runtime-patches/0016-memexport-readback-changed-words.patch) | Copy back only the words a shader export changed |
| [0017](runtime-patches/0017-stream-large-packages.patch) | Read large STFS packages in chunks when a whole-file mapping fails |

Patches 0008, 0009 and 0011–0016 apply to the Vulkan fallback. On Metal, the app calls `RexMetalSetPaused` when it loses foreground access.

## Repository layout

| Path | Contents |
| --- | --- |
| `cheats.cpp`, `game_fixes.cpp` | Cheats and hooks into the game's code, shared by both hosts |
| `ios-app/`, `ios-cpu/` | UIKit host, controls, audio and CPU build |
| `mac-app/` | Windowed test host and scripted SDL gamepad |
| `metal-driver/` | Renderer adapter, patches and build scripts |
| `tools/`, `templates/` | Disc verification, shader merging and registration template |
| `local/` | Ignored private build files |

## License

The runtime patches and registration template retain the [ReXGlue license](third-party/ReXGlue-LICENSE). The driver headers mirror XeniOS and Xenia interfaces and retain their [license notice](third-party/XeniOS-LICENSE). The game and its assets belong to their respective owners.
