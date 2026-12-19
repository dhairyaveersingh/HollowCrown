"""Keep UE's cook roots for runtime-loaded scenery aligned to C++ literals."""
from pathlib import Path
import argparse
import re

root = Path(__file__).resolve().parents[1]
content = root / "Content"
config = root / "Config/DefaultEditor.ini"
marker = "; Environment packages maintained by Scripts/ScenePackages.py"
code = "\n".join(file.read_text() for file in (root / 'Source/HollowCrown').glob("*.cpp"))
names = set(re.findall(r'TEXT\("(SM_[^"]+)"\)', code))
candidates = [file for subdir in ("MedievalDungeon/Meshes", "SoulCave/Environment/Meshes")
              for file in (content / subdir).rglob("*.uasset")]
assets = [file for file in candidates if file.stem in names]
if names - {file.stem for file in assets}:
    raise SystemExit(f"Missing scene meshes: {names - {file.stem for file in assets}}")
packages = {"/Game/" + file.relative_to(content).with_suffix("").as_posix() for file in assets}
packages.update(re.findall(r'"(/Game/(?:SoulCave|MedievalDungeon)/[^".]*Particles/[^".]+)\.', code))
previous = config.read_text()
manifest = previous.split(marker, 1)[0].rstrip() + "\n" + marker + "\n"
manifest += "".join(f"+Map={path}\n" for path in sorted(packages))
for package in re.findall(r'^\+Map=(/Game/[^\n]+)', manifest, re.M):
    if not any((content / package[6:]).with_suffix(ext).exists() for ext in ('.uasset', '.umap')):
        raise SystemExit(f"Missing cook root: {package}")
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--update", action="store_true", help="refresh the environment section of DefaultEditor.ini")
args = parser.parse_args()
if args.update:
    config.write_text(manifest)
elif previous != manifest:
    raise SystemExit("Scene packages changed. Run python3 Scripts/ScenePackages.py --update")
print(f"{len(assets)} of {len(candidates)} environment mesh files selected as cook roots, "
      f"plus {len(packages)-len(assets)} particles. Referenced dependencies follow automatically.")
