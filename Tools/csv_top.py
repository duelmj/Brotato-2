"""Shows where frame time goes, from the engine's own profile:  python Tools/csv_top.py"""
import csv, glob, os
csv.field_size_limit(10**9)
path = max(glob.glob(os.path.expandvars('$LOCALAPPDATA/UnrealEngine/5.9/Saved/Profiling/CSV/*.csv')), key=os.path.getmtime)
rows = list(csv.reader(open(path)))
head = rows[0]
data = [r for r in rows[1:] if len(r) == len(head) and r != head]
data = data[len(data) // 2:]
if len(data) < 100: print(f'Only {len(data)} frames were saved, so do not trust what follows. The BOT ROUND line is right.')
def avg(i):
    try: return sum(float(r[i]) for r in data) / len(data)
    except ValueError: return 0
found = sorted(((avg(i), h) for i, h in enumerate(head)), reverse=True)
for key in ('Exclusive/RenderThread', 'Exclusive/GameThread', 'RHI/', 'GPU/', 'Time'):
    print('--', key, '|', ', '.join(f'{h.split("/")[-1]} {v:.2f}' for v, h in [x for x in found if key in x[1]][:14]))
