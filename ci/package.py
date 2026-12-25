"""Stage an unsigned device bundle without changing the compiler output."""
import plistlib
import shutil
import subprocess
import tempfile
import zipfile
from pathlib import Path

source, = Path("build").glob("*.app")
with (source / "Info.plist").open("rb") as file:
    info = plistlib.load(file)
name = info["CFBundleExecutable"]
if Path(name).name != name or not name or info["CFBundlePackageType"] != "APPL":
    raise ValueError("Invalid app metadata")

out = Path("dist")
out.mkdir(exist_ok=True)
with tempfile.TemporaryDirectory(dir=out) as staging:
    root = Path(staging)
    app = root / "Payload" / source.name
    excluded = ["_CodeSignature", "embedded.mobileprovision", ".DS_Store", "shader-store"]
    if "CFBundleIcons" not in info:
        # Incremental builds may leave artwork from a previous local configuration.
        excluded.extend(["AppIcon*.png", "Assets.car"])
    shutil.copytree(source, app, ignore=shutil.ignore_patterns(*excluded))
    if not (app / "Frameworks/librexgpu-xenos-metal.dylib").is_file():
        raise ValueError("Missing Metal driver")
    for binary in [app / name, *app.rglob("*.dylib")]:
        subprocess.run(["lipo", binary, "-verify_arch", "arm64"], check=True)
        if b"LC_CODE_SIGNATURE" in subprocess.check_output(["otool", "-l", binary]):
            subprocess.run(["codesign", "--remove-signature", binary], check=True)
            if b"LC_CODE_SIGNATURE" in subprocess.check_output(["otool", "-l", binary]):
                raise ValueError(f"Signature remains on {binary}")
        binary.chmod(0o755)
    path = root / f"{name}-unsigned.ipa"
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as archive:
        for file in sorted(app.rglob("*")):
            if file.is_file():
                archive.write(file, file.relative_to(root))
    with zipfile.ZipFile(path) as archive:
        if archive.testzip() or not archive.getinfo(f"Payload/{source.name}/{name}").external_attr >> 16 & 0o111:
            raise ValueError("Invalid IPA or missing executable permission")
    print(path.replace(out / path.name))
