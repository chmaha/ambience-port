import jsfx_names
import argparse, csv, os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ap = argparse.ArgumentParser()
ap.add_argument("--programs", default=os.path.join(ROOT, "data", "programs.tsv"))
ap.add_argument("--title", default=os.path.join(ROOT, "jsfx", "src", "title_data.eel"))
ap.add_argument("--out", default=os.path.join(ROOT, "jsfx", "Ambience.jsfx"))
args = ap.parse_args()

rows = [r for r in csv.reader(open(args.programs), delimiter="\t")]
names = ",".join(r[1] for r in rows)
code = []
for pi, r in enumerate(rows):
    vals = [repr(float(v)) if "e" not in repr(float(v)) else ("%.12f" % float(v)) for v in r[2:23]]
    code.append("  " + " ".join(f"progTable[{pi * 21 + k}] = {v};" for k, v in enumerate(vals)))
table = "\n".join(code)

PARAMS = ["Dry Gain", "Wet Gain", "Time", "Low X-Over Freq", "Low Time Mult", "High X-Over Freq", "High Time Mult",
          "Room Size", "Quality/Cpu", "Width", "Pre-delay", "Lowshelf Freq", "Lowshelf Cut", "Highshelf Freq",
          "Highshelf Cut", "Seed/Variation", "Hold", "Gating Amount", "Gating Attack Time", "Gating Release Time", "Diffusion"]
defaults = rows[0][2:23]
sliders = "\n".join(f"slider{i + 1}:p{i}={float(defaults[i]):.9f}<0,1,0>-{name}" for i, name in enumerate(PARAMS))

src = open(os.path.join(ROOT, "jsfx", "src", "ambience.jsfx.in")).read()
lock_write = "lockDW < 0.5 ? ( p0 = gbase[0]; p1 = gbase[1]; ); "
src = src.replace("@@SLIDERS@@", sliders).replace("@@PROGRAM_NAMES@@", names).replace("@@PROGRAM_TABLE_CODE@@", table)
src = src.replace("@@LAST_PROGRAM@@", str(len(rows) - 1))
src = src.replace("@@READ_SLIDERS@@", "  " + " ".join(f"sliderValue[{i}] = p{i};" for i in range(21)))
src = src.replace("@@WRITE_SLIDERS@@", "  " + lock_write + " ".join(f"p{i} = gbase[{i}];" for i in range(2, 21)))
cats, pnames, pcats = [], [], []
for pi, r in enumerate(rows):
    au, nm = r[1].split("-", 1)
    if au not in cats:
        cats.append(au)
    pnames.append(nm)
    pcats.append(cats.index(au) + 1)
cstr = ['strcpy(560, "All");'] + [f'strcpy({561 + i}, "{c}");' for i, c in enumerate(cats)]
prog_strings = jsfx_names.pack(pnames, pcats) + "\n" + " ".join(cstr) + f"\nG_NCAT = {len(cats) + 1}; G_NSETS = 1;"
gui_init = open(os.path.join(ROOT, "jsfx", "src", "gui_init.eel")).read()
gui_init = gui_init.replace("@@TITLE_DATA@@", open(args.title).read().rstrip("\n"))
gui_init = gui_init.replace("@@PROGRAM_STRINGS@@", prog_strings)
gui_gfx = open(os.path.join(ROOT, "jsfx", "src", "gui_gfx.eel")).read()
src = src.replace("@@GUI_INIT@@", gui_init.rstrip("\n")).replace("@@GUI_GFX@@", gui_gfx.rstrip("\n"))
src = src.replace("@@NUM_PROGRAMS@@", str(len(rows)))
open(args.out, "w").write(src)
print("wrote", args.out)
