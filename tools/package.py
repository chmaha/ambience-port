import argparse, os, shutil, zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ap = argparse.ArgumentParser()
ap.add_argument("platform", choices=["Linux", "Windows", "macOS"])
ap.add_argument("bin", help="folder holding ambience.vst3 and ambience.clap")
ap.add_argument("--version", default="0.1.0")
ap.add_argument("--out", default=os.path.join(ROOT, "dist"))
args = ap.parse_args()

name = f"Ambience-{args.version}-{args.platform}"
dest = os.path.join(args.out, name)
shutil.rmtree(dest, ignore_errors=True)
os.makedirs(dest)

def put(src, rel):
    target = os.path.join(dest, rel)
    os.makedirs(os.path.dirname(target), exist_ok=True)
    if os.path.isdir(src):
        shutil.copytree(src, target)
    else:
        shutil.copy2(src, target)

for plugin in ("ambience.vst3", "ambience.clap"):
    put(os.path.join(args.bin, plugin), plugin)
for rel, target in [("README.md", "README.md"), ("LICENSE", "LICENSE.txt"),
                    ("THIRD_PARTY_NOTICES.md", "THIRD_PARTY_NOTICES.md"),
                    ("thirdparty/DPF/LICENSE", "licenses/DPF/LICENSE"),
                    ("thirdparty/DPF/LICENSING.md", "licenses/DPF/LICENSING.md"),
                    ("thirdparty/fonts/liberation/LICENSE", "licenses/fonts/liberation/LICENSE")]:
    put(os.path.join(ROOT, rel), target)

archive = dest + ".zip"
with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as z:
    for folder, _, files in os.walk(dest):
        for f in sorted(files):
            path = os.path.join(folder, f)
            z.write(path, os.path.relpath(path, args.out))
shutil.copy2(os.path.join(ROOT, "jsfx", "Ambience.jsfx"), os.path.join(args.out, "Ambience.jsfx"))
print("wrote", archive)
