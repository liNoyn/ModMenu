"""Packages dist/ModMenu for a release.

Writes to artifacts/:
  ModMenu-<v>-windows-x64.zip  ModMenu/ folder, extract into mods/
  ModMenu-<v>-mcmod.zip        files at the root, for lip (lip.toml)
  ModMenu-<v>-source.zip       git archive of HEAD
  ModMenu-<v>-SHA256SUMS.txt

Zip entries always use forward slashes, which Compress-Archive on Windows
PowerShell 5.1 does not.
"""
import hashlib, json, pathlib, re, subprocess, sys, zipfile

root = pathlib.Path(__file__).resolve().parent.parent
dist = root / "dist" / "ModMenu"
out = root / "artifacts"


def fail(message):
    print(message, file=sys.stderr)
    sys.exit(1)


manifest = json.loads((dist / "manifest.json").read_text(encoding="utf-8-sig"))
version = re.search(r'local menu_version = "([^"]+)"', (root / "xmake.lua").read_text(encoding="utf-8")).group(1)
if manifest.get("version") != version:
    fail(f"Build version mismatch: manifest {manifest.get('version')}, xmake.lua {version}")
if manifest.get("name") != "ModMenu" or manifest.get("entry") != "ModMenu.dll":
    fail("Unexpected manifest identity")
lip = (root / "lip.toml").read_text(encoding="utf-8")
if f'version = "{version}"' not in lip:
    fail("lip.toml version differs from xmake.lua")
for name in ["ModMenu.dll", "manifest.json", "assets/icon.png", "adapters/LeviLamina.json", "ModMenuApi.h",
             "README.md", "README.ja.md", "README.zh-CN.md", "LICENSE", "COPYING", "THIRD_PARTY_NOTICES.txt"]:
    if not (dist / name).is_file():
        fail(f"Missing file: {name}")

files = sorted(p for p in dist.rglob("*") if p.is_file()
               and p.relative_to(dist).parts[0] not in ("config", "cache", "logs"))
out.mkdir(exist_ok=True)


def write(path, prefix):
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for f in files:
            z.write(f, prefix + f.relative_to(dist).as_posix())


written = [out / f"ModMenu-{version}-windows-x64.zip", out / f"ModMenu-{version}-mcmod.zip", out / f"ModMenu-{version}-source.zip"]
write(written[0], "ModMenu/")
write(written[1], "")
subprocess.run(["git", "archive", "--format=zip", f"--prefix=ModMenu-{version}/", "-o", str(written[2]), "HEAD"], cwd=root, check=True)
for path in written:
    with zipfile.ZipFile(path) as z:
        if any("\\" in n for n in z.namelist()):
            fail(f"Backslash path in {path.name}")
sums = "".join(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n" for p in written)
(out / f"ModMenu-{version}-SHA256SUMS.txt").write_text(sums, encoding="ascii", newline="\n")
for p in written:
    print(p.relative_to(root).as_posix())
