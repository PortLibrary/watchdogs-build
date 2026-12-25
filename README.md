# Watch Dogs for iPhone and iPad · Build your own IPA

Build **Watch Dogs** (Xbox 360) as a native iOS app from your own discs. GitHub supplies the Mac, so you can start the build from a phone. No emulator and no JIT.

**[Open the phone build guide](https://ibuhs.github.io/xbox360-ipa/#WatchDogsiOS)** · [Create a private copy](https://github.com/ibuhs/xbox360-ipa/generate) · [Watch Dogs on PortLibrary](https://portlibrary.com/port/watch-dogs-ios/)

The port is the work of [ibuhs](https://github.com/ibuhs/WatchDogsiOS). This repository is the [xbox360-ipa](https://github.com/ibuhs/xbox360-ipa) builder with Watch Dogs already selected. The game files have to come from discs you own.

## What you need

- A free GitHub account
- Both Xbox 360 discs of Watch Dogs as full, unpacked ISO images, about 17.5 GB together
- An iPhone or iPad on iOS or iPadOS 26 or later, which the Metal renderer needs
- Your own signing or sideloading tool

| Disc | Media ID | Version | Used for |
| --- | --- | --- | --- |
| Disc 1, install | `1DEB466B` | 0.0.0.6 | Playing: the city, the films and most of the sound |
| Disc 2, play | `54A95DF1` | 0.0.0.6 | Building (`game.xex`) and playing |

Other revisions are refused, because the guide checks the file's SHA-256.

## Build

1. **Create a private copy.** Make a new repository from the [builder template](https://github.com/ibuhs/xbox360-ipa/generate) and choose **Private**. The build does not run in a public repository.
2. **Prepare the game.** In your copy, open **Actions → 1. Prepare game → Run workflow** and enter `WatchDogsiOS`. This imports the port and creates a draft release.
3. **Get `game.xex`.** Open the [phone build guide](https://ibuhs.github.io/xbox360-ipa/#WatchDogsiOS), tap **Choose ISO from Files** and pick **Disc 2**. The page reads the image on your device and does not upload it. Keep the file name.
4. **Start the build.** In your copy, open **Releases** and edit the `game-input` draft. Attach `game.xex` in the **Attach binaries** box, then choose **Publish release**. The build starts by itself.
5. **Download your IPA.** Open **Actions → 2. Build unsigned IPA**, select the finished run and download **unsigned-ipa** under **Artifacts** within three days. Unzip it once.

Our own run took just under five minutes. macOS runners use up the included Actions allowance faster than Linux ones, so check your [Actions billing](https://docs.github.com/en/billing/concepts/product-billing/github-actions) first.

## Install and play

1. Sign the IPA and install it.
2. Copy both images into the app's Documents folder, with exactly these names:

   | File | Disc |
   | --- | --- |
   | `Watch Dogs.iso` | Disc 2 |
   | `Watch Dogs Disc 1.iso` | Disc 1 |

3. Open the app and press **A** at the title. The game then says that it cannot reach the Ubisoft servers. Press **X** to skip that page.

Use a gamepad or the touch controls. The first launch can take over a minute while shaders are prepared.

## Status

These are the results ibuhs reports for the port. A build made on GitHub may behave differently.

| Area | State |
| --- | --- |
| iPhone Duo | Played for 14 minutes from a new game at about 30 FPS, the game's own limit |
| Mac test build | Most missions of Acts 1 and 2 opened and played for a few minutes each |
| Not tested | Acts 3 to 5 on a phone, and any mission after the opening played to its end |
| Not available | Online play |

An effect that appears for the first time can pause the game for a moment. The [port's own README](port/README.md) covers controls, cheats, performance and technical details.

## If something goes wrong

| Problem | What to do |
| --- | --- |
| "Missing game.xex" in the guide | You picked Disc 1. Choose Disc 2 |
| "Different game revision" | Compare the media ID of your disc with the table above |
| No build after publishing | Check that your copy is private, then run **2. Build unsigned IPA** on `main` |
| The build stops at the file check | Attach `game.xex` to the `game-input` release with its original name, then run the build again |

## Keep game files private

`game.xex` and the finished IPA contain the game's code. Keep them in your private copy, and never attach them to a public repository, an issue or a chat.

## Credits

- Port and builder: [ibuhs](https://github.com/ibuhs)
- Recompilation: [ReXGlue](https://github.com/rexglue/rexglue-sdk)
- Metal renderer: based on XeniOS and Xenia

The imported files keep their original notices. Watch Dogs and its assets belong to Ubisoft. This project is not affiliated with Ubisoft, Microsoft or Apple.
