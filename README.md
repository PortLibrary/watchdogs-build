# Xbox 360 ports · Unsigned IPA builder

**[Choose a game on your phone](https://ibuhs.github.io/xbox360-ipa/)** · [Create a private copy](https://github.com/ibuhs/xbox360-ipa/generate) · [Game catalog](docs/catalog.json)

Build an iOS app from a supported ReXGlue port and your own Xbox 360 disc. GitHub supplies the Mac. Each private repository holds one game's source and its own builds.

## Build on your phone

1. Open the [phone guide](https://ibuhs.github.io/xbox360-ipa/), choose the game and copy the setup prompt into Codex or Claude Code with GitHub permissions. For the manual route, create a **private** repository from this template. Keep `main` as the default branch.
2. In your copy, open **Actions → 1. Prepare game → Run workflow**. Enter the public repo name, such as `Halo4iOS`, or its full GitHub URL. Skip this step if the assistant already ran it. The workflow imports the pinned source into `port/`, records `game.json` and creates a draft release.
3. Use the guide to extract each listed file from your ISO, or supply your own matching files. The browser reads your image locally and checks SHA-256. Keep the original filenames, even for modules from subdirectories.
4. Verify the **Private** badge. In **Releases**, edit the `game-input` draft, attach the requested files and publish. Publishing from the GitHub website starts **2. Build unsigned IPA** automatically. If no run starts, run it manually on main. Check your [Actions billing](https://docs.github.com/en/billing/concepts/product-billing/github-actions) first.
5. Open the successful run and download **unsigned-ipa** from **Artifacts** within three days. Unzip once. The IPA still needs signing. Read the imported `port/README.md` for game data, device requirements and limitations.

Keep game files out of Git, prompts and public issues. Anyone with private repo access can download the release. The release remains until you remove it. The artifact expires separately. Never make a copy containing game files public.

## Agent instructions

Read [AGENTS.md](AGENTS.md). To get started, replace Halo 4 with a catalog game in this prompt.

> Use the GitHub template ibuhs/xbox360-ipa to create a new private build repository for Halo 4. Confirm it is private, run prepare.yml for Halo4iOS, then send me the release draft link, required filenames and Actions link. I will attach my own files and publish the release on GitHub. Don't start a duplicate build.

A read-only GitHub connection can explain the steps. Repository creation, workflow dispatch and viewing private runs require the corresponding GitHub permissions. You don't need to supply tokens in chat.

## Compatibility

The [catalog](docs/catalog.json) includes 75 public ibuhs ports with a single ReXGlue 0.13.1 manifest, a standard iOS CMake layout and verified input hashes. Entries are pinned to specific commits. The catalog checks layout and metadata, **not gameplay**. [Forza Horizon 2](https://ibuhs.github.io/xbox360-ipa/#Horizon2iOS) passed a full private GitHub Actions build with three XEX inputs. Its downloaded IPA contained an unsigned ARM64 executable and 20 unsigned libraries. AC3 and Halo 4 have been packaged locally. The other entries may need port-specific headers, runtime or driver changes. The shared runtime is based on AC3 and does not rebuild each port's runtime patches. Read individual port notes before spending Mac minutes.

- The builder supports multiple XEX and DLL files, nested module paths, case-sensitive names, override files and the included post-codegen fixes. The guide lists the disc used for compilation. Some games require more discs or installed data to play.
- Metal Gear Solid HD Collection has multiple manifests. Saints Row III and IV need title updates. Need for Speed Rivals uses another CMake layout. They are excluded until those paths are supported.
- Only private repositories can run the setup and build jobs. Public copies can run the no-game check. A protected main branch or restrictions on Actions write access can block the setup commit.
- If setup stays queued with no assigned job, check the Actions list and retry **1. Prepare game** with the same selection. It reuses the existing game and release. Never retry with a different port in the same copy.
- If a release has the wrong file, replace it and manually run **2. Build unsigned IPA**. A missing input or hash mismatch stops before compilation. The setup workflow will not replace a different game. Create a fresh copy for that.

## Maintainers

The template downloads the [pinned iOS runtime and licenses](https://github.com/ibuhs/ac3ios/tree/eca23a965b16f45653880ccbc67d4ef51798c2e0) and [ReXGlue Mac SDK](https://github.com/rexglue/rexglue-sdk/releases/tag/v0.13.1) and checks both archives. See the [runtime source and relinking instructions](https://github.com/ibuhs/ac3ios#runtime-source-and-relinking). Imported projects retain their upstream notices.

Run `python3 ci/test_ports.py` with Python 3.13. **Check template without game files** tests a public import and dependency checksums on Linux. To add ports, put reviewed public GitHub tarballs from ibuhs in a local directory named `inputs/repos/` as `REPO.tar.gz`. Run `python3 ci/ports.py catalog inputs/repos` with the complete set. Review changes to the source revisions, disc choices, extra modules, CMake files and scripts before committing the catalog. The builder executes imported code on a separate, read-only job. It accepts no arbitrary repository or branch overrides.
