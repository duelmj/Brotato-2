"""Joins rendered tiles into one picture:  python Art/sheet.py <name> ..."""
import glob, sys
from PIL import Image
for n in sys.argv[1:]:
    f = sorted(glob.glob(f'Saved/Art/{n}.tiles/*.png')); c = 6
    s = Image.new('RGB', (c * 320, -(-len(f) // c) * 320), (70, 66, 72))
    for i, p in enumerate(f):
        im = Image.open(p); s.paste(im, ((i % c) * 320, (i // c) * 320), im)
    s.save(f'Saved/Art/{n}.png'); print(n, len(f))
