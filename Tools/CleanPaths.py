"""Takes the Windows user name out of imported art, as this repository is public. Unreal stores the full path of every picture it imports.
Run by Art.ps1 after an import. Without file names it looks at the art that is new or changed in Git. The name is replaced by one of the same length, so nothing else in the file moves."""
import getpass, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
files = sys.argv[1:] or [l[3:].strip('"') for l in subprocess.run(["git", "status", "--porcelain", "-uall", "--", "Content"], cwd=ROOT, capture_output=True, text=True).stdout.splitlines() if l[0] != "D" and l[1] != "D"]
user = os.path.basename(os.environ.get("USERPROFILE", "")) or getpass.getuser(); other = ("x" * len(user))
n = 0
for f in files:
    p = os.path.join(ROOT, f)
    if not p.endswith((".uasset", ".umap")): continue
    old = new = open(p, "rb").read()
    for code in ("latin-1", "utf-16-le"):
        for slash in "/\\": new = new.replace(f"Users{slash}{user}{slash}".encode(code), f"Users{slash}{other}{slash}".encode(code))
    if new != old: open(p, "wb").write(new); n += 1
print(f"Took the user name out of {n} of {len(files)} files")
