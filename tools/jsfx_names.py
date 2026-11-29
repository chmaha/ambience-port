CHUNK = 8000
BASE = 600


def pack(names, cats):
    slots, cur, out = [], "", []
    for i, nm in enumerate(names):
        if len(cur) + len(nm) > CHUNK:
            slots.append(cur)
            cur = ""
        out.append(f"GPS[{i}] = {BASE + len(slots)}; GPO[{i}] = {len(cur)}; GPL[{i}] = {len(nm)}; GPA[{i}] = {cats[i]};")
        cur += nm
    slots.append(cur)
    code = [f'strcpy({BASE + k}, "{s}");' for k, s in enumerate(slots)]
    return "\n".join(code + [" ".join(out[i:i + 4]) for i in range(0, len(out), 4)])
