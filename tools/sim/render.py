"""
Turns simulator output (PPM frames) into PNG screenshots and animated GIFs.

    python tools/sim/render.py build/sim_out docs/designs/sim

Single frames  name.ppm         -> name.png (2x, sharp pixels)
Sequences      name_0000.ppm... -> name.gif
"""
import os
import re
import sys
from collections import defaultdict
from PIL import Image

src, dst = sys.argv[1], sys.argv[2]
scale = int(sys.argv[3]) if len(sys.argv) > 3 else 2
os.makedirs(dst, exist_ok=True)
seqs = defaultdict(list)
for f in sorted(os.listdir(src)):
    if not f.endswith(".ppm"):
        continue
    m = re.match(r"(.+)_(\d{4})\.ppm$", f)
    if m:
        seqs[m.group(1)].append(os.path.join(src, f))
        continue
    im = Image.open(os.path.join(src, f))
    im.resize((im.width * scale, im.height * scale), Image.NEAREST).save(os.path.join(dst, f[:-4] + ".png"))
for name, files in seqs.items():
    frames = [Image.open(p).convert("RGB").resize((320 * scale, 240 * scale), Image.NEAREST) for p in files]
    frames[0].save(os.path.join(dst, name + ".gif"), save_all=True, append_images=frames[1:], duration=66, loop=0,
                   optimize=False)
print("done:", len(os.listdir(dst)), "files")
