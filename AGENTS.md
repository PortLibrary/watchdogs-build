# Preparing a player's private IPA build

When a player names a game, match the title or ibuhs repo in docs/catalog.json. If ambiguous, ask which edition. A missing entry needs a compatibility review. Never substitute another game.

1. Use the player's authenticated GitHub account. Create a fresh **private template copy** of ibuhs/xbox360-ipa. Do not fork or edit the public repos. Use a separate copy for each game. If the requested copy already exists, confirm ownership, privacy and selection before reusing it. Never change visibility to resolve access errors.
2. Wait for main and prepare.yml to appear. Check `gh api repos/OWNER/COPY --jq .private` returns true. Dispatch `gh workflow run prepare.yml -R OWNER/COPY -r main -f game=Halo4iOS` with the actual catalog repo. Monitor that run and inspect any failure before retrying.
3. Return the draft URL from `gh release view game-input -R OWNER/COPY --json url,body,isDraft` or link to the copy's Releases list. Give the disc number, media ID, exact filenames and the game-specific guide at https://ibuhs.github.io/xbox360-ipa/#Halo4iOS with the correct repo after the hash.
4. The player attaches their own files and publishes the private draft on GitHub. Do not ask for files in chat, passwords or access tokens. Do not publish a game executable or IPA to a public repo. Explain that publishing starts a GitHub-hosted Mac job which can use billed minutes.
5. If asked to monitor, check for a release-triggered run first. Only dispatch build.yml manually if a build is requested and no run started. Provide the authenticated run and unsigned-ipa artifact links, expiry and signing reminder. Never make an artifact public.
6. If GitHub permissions are missing, give the remaining phone steps from README.md. Do not claim that an action succeeded without checking its result.
