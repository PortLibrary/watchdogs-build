"""Inspect public ReXGlue ports and prepare one private build repository."""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import shutil
import subprocess
import tarfile
import tempfile
import tomllib

CATALOG = Path("docs/catalog.json")
SELECTION = Path("game.json")
# Explicit campaign/play discs where several discs have a same-named launcher.
DISC_TWO = {"Battle3iOS", "Battle4iOS", "BattlefieldHardlineiOS", "GTAViOS", "WatchDogsiOS"}


def inspect_port(root, repo, revision):
    if not re.fullmatch(r"[A-Za-z0-9_-]+", repo) or not re.fullmatch(r"[0-9a-f]{40}", revision):
        raise ValueError("Expected an ibuhs repository name and full commit ID")
    manifests = list(root.glob("*_manifest.toml"))
    if len(manifests) != 1:
        raise ValueError("Multiple or missing project manifests")
    cfg = tomllib.loads(manifests[0].read_text())
    disc = json.loads((root / "disc-manifest.json").read_text())
    if "title_update" in disc or cfg["project"]["sdk_version"] != "0.13.1":
        raise ValueError("Requires separate title update or different SDK")
    if cfg["entrypoint"]["out_directory_path"] != "generated/default":
        raise ValueError("Nonstandard codegen output")
    app = (root / "ios-app/CMakeLists.txt").read_text()
    cpu = (root / "ios-cpu/CMakeLists.txt").read_text()
    prefix, = re.findall(r"^set\((\w+)_METAL_DRIVER ", app, re.M)
    if f"set({prefix}_GENERATED_DIR " not in cpu or not (root / "templates").is_dir():
        raise ValueError("Unsupported iOS project layout")
    number = "2" if repo in DISC_TWO else "1"
    media = disc["discs"][number]
    hashes = {k.lower(): v.lower() for k,v in media["executables"].items()}
    files = {}
    for section in [cfg["entrypoint"], *cfg.get("modules", [])]:
        path = PurePosixPath(section["file_path"]).relative_to("input")
        if not all(re.fullmatch(r"[a-zA-Z0-9_][a-zA-Z0-9._-]*", x) for x in path.parts):
            raise ValueError("Unsupported file name")
        digest = hashes.get(str(path).lower(), "")
        if not re.fullmatch(r"[a-f0-9]{64}", digest) or path.name.lower() in files:
            raise ValueError(f"Missing hash or duplicate asset for {path}")
        files[path.name.lower()] = {"path": str(path), "sha256": digest}
    return dict(repo=repo, revision=revision, title=disc["title"], disc=number,
                media=media["media_id"], files=list(files.values()))


def unpack(archive, dest):
    with tarfile.open(archive) as t:
        top = t.next().name.split("/")[0]
        for member in t.getmembers():
            path = PurePosixPath(member.name)
            if (path.is_absolute() or ".." in path.parts or path.parts[0] != top
                    or not (member.isfile() or member.isdir())):
                raise ValueError(f"Unexpected archive member {path}")
            if any(s in {".git", ".github", "local", "generated", "build", "out"} for s in path.parts[1:]):
                raise ValueError(f"Refusing to import {path}")
            if member.isfile() and path.suffix.lower() not in {
                "", ".patch", ".h", ".mm", ".py", ".cpp", ".txt", ".sh", ".toml", ".json",
                ".in", ".inja", ".cc", ".c", ".md", ".entitlements", ".orig"
            }:
                raise ValueError(f"Unexpected file type {path}")
        t.extractall(dest, filter="data")
        return dest / top, t.pax_headers["comment"]


def catalog(archives):
    entries = []
    for path in sorted(archives.glob("*.tar.gz")):
        repo = path.name.removesuffix(".tar.gz")
        with tempfile.TemporaryDirectory() as tmp:
            root, sha = unpack(path, Path(tmp))
            try:
                entries.append(inspect_port(root, repo, sha))
            except (KeyError, ValueError, FileNotFoundError) as error:
                print("Skipped", repo, error)
    if not entries:
        raise ValueError("No compatible ports")
    entries.sort(key=lambda g: g["title"].casefold())
    CATALOG.write_text(json.dumps(entries, indent=2, ensure_ascii=False) + "\n")
    print("Indexed", len(entries), "ports")


def choose(value):
    name = value.strip().rstrip("/").removesuffix(".git")
    name = name.removeprefix("https://github.com/").removeprefix("ibuhs/")
    games = json.loads(CATALOG.read_text())
    for game in games:
        if name.casefold() in (game["repo"].casefold(), game["title"].casefold()):
            return game
    raise ValueError("Choose a listed ibuhs repository from docs/catalog.json")


def prepare(value):
    game = choose(value)
    if SELECTION.exists():
        if json.loads(SELECTION.read_text()) != game:
            raise ValueError("Already configured. Create a separate private copy for another game.")
        validate()
    else:
        if Path("port").exists():
            raise ValueError("Refusing to overwrite port/")
        with tempfile.TemporaryDirectory(dir=".") as tmp:
            archive = Path(tmp) / "source.tar.gz"
            url = f"https://codeload.github.com/ibuhs/{game['repo']}/tar.gz/{game['revision']}"
            subprocess.run(["curl", "-fsSL", "--retry", "3", "--max-filesize", "5000000",
                            url, "-o", archive], check=True)
            root, sha = unpack(archive, Path(tmp))
            if inspect_port(root, game["repo"], sha) != game:
                raise ValueError("Port differs from the pinned catalog entry")
            root.rename("port")
        SELECTION.write_text(json.dumps(game, indent=2, ensure_ascii=False) + "\n")
    print(f"{game['title']} · Disc {game['disc']} · Media {game['media']}")
    print("\nAttach these exact filenames to this private release, then publish to start the build.\n")
    for f in game["files"]:
        print(f"- `{Path(f['path']).name}`")
    print("\nKeep the ISO on your device. Never upload the game to a public repository.")


def validate():
    if not SELECTION.exists():
        raise ValueError("Run Prepare game first")
    game = json.loads(SELECTION.read_text())
    if choose(game["repo"]) != game or inspect_port(Path("port"),game["repo"],game["revision"]) != game:
        raise ValueError("Game metadata does not match this port")
    return game


def stage(game, downloads, target):
    for f in game["files"]:
        asset = downloads / Path(f["path"]).name
        if not asset.is_file() or hashlib.sha256(asset.read_bytes()).hexdigest() != f["sha256"]:
            raise ValueError(f"Missing or incorrect {asset.name}. Use Disc {game['disc']}, media {game['media']}.")
    for f in game["files"]:
        dest = target / f["path"]
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(downloads / dest.name, dest)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="operation", required=True)
    sub.add_parser("catalog").add_argument("archives", type=Path)
    sub.add_parser("prepare").add_argument("game")
    sub.add_parser("assets")
    sub.add_parser("stage")
    args = parser.parse_args()
    if args.operation == "catalog":
        catalog(args.archives)
    elif args.operation == "prepare":
        prepare(args.game)
    elif args.operation == "assets":
        for f in validate()["files"]:
            print(Path(f["path"]).name)
    else:
        stage(validate(), Path("inputs/downloads"), Path("inputs/input"))
