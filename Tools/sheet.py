"""Joins test screenshots into one picture:  python Tools/sheet.py out.png name name ..."""
import sys
from PIL import Image
names = sys.argv[2:]
ims = [Image.open(f'Saved/Bot/{n}.png').convert('RGB').resize((960, 540), Image.LANCZOS) for n in names]
s = Image.new('RGB', (1920, 540 * ((len(ims) + 1) // 2)))
for i, im in enumerate(ims): s.paste(im, (960 * (i % 2), 540 * (i // 2)))
s.save(sys.argv[1])
