import argparse, csv, os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ap = argparse.ArgumentParser()
ap.add_argument("tsv", nargs="?", default=os.path.join(ROOT, "data", "programs.tsv"))
ap.add_argument("name", nargs="?", default="ambience")
ap.add_argument("--set", action="append", default=[], help="SETNAME=file.tsv (several allowed)")
ap.add_argument("--params", type=int, default=21)
args = ap.parse_args()
ER_OFF = [0.0, 0.344, 0.589, 0.2, 0.589, 1.0, 0.75, 0.0, 0.5, 1.0, 0.5, 1.0, 0.0, 1.0, 0.5,
          0.0, 0.0, 0.45802, 0.0, 0.0, 0.48572, 0.0, 0.6, 0.58805,
          0.0, 0.0, 0.0, 0.0, 0.0, 0.41141, 0.5, 0.53021, 0.0, 0.43630, 0.5, 0.53021, 0.0, 0.0, 0.5, 0.5, 0.53021, 0.0, 1.0, 0.0, 0.5, 0.0]
sets = [s.split("=", 1) for s in args.set] or [("", args.tsv)]
cats, catset, progs = [], [], []
for si, (sname, path) in enumerate(sets):
    for r in csv.reader(open(path), delimiter="\t"):
        au, nm = r[1].split("-", 1)
        key = (si, au)
        if key not in cats:
            cats.append(key)
            catset.append(si)
        vals = []
        row = [float(x) for x in r[2:2 + args.params]]
        if args.params >= 38 and len(row) < args.params:
            row = row + ER_OFF[len(row) - 23:] if len(row) >= 23 else row
        for v in row:
            t = "%.9g" % float(v)
            vals.append(t + ("f" if ("." in t or "e" in t) else ".0f"))
        progs.append('    { "%s", %d, { %s } },' % (nm.replace('"', '\\"'), cats.index(key) + 1, ", ".join(vals)))
out = ["static const char* const kBankCats[] = { \"All\", " + ", ".join('"%s"' % c[1] for c in cats) + " };",
       "static const int kBankNumCats = %d;" % (len(cats) + 1),
       "static const int kBankCatSet[] = { 0, " + ", ".join(str(s) for s in catset) + " };",
       "static const char* const kBankSetNames[] = { " + ", ".join('"%s"' % s[0] for s in sets) + " };",
       "static const int kBankNumSets = %d;" % len(sets),
       "static const BankProgram kBankPrograms[] = {"] + progs + ["};", "static const int kBankNumPrograms = %d;" % len(progs)]
os.makedirs(os.path.join(ROOT, "gui", "generated"), exist_ok=True)
path = os.path.join(ROOT, "gui", "generated", "bank_%s.inc" % args.name)
open(path, "w").write("\n".join(out) + "\n")
print("wrote", path, len(progs), "programs", len(cats), "categories", len(sets), "sets")
