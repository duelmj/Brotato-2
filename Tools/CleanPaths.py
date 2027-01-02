"""Takes the Windows user name out of files that go public. Unreal stores the full path of every picture it imports, and the
compiler puts the paths of the code into the game. The name is replaced by one of the same length, so nothing else in a file moves.
    python Tools/CleanPaths.py                 the art that is new or changed in Git. Art.ps1 runs this after an import
    python Tools/CleanPaths.py <file> ...      these files. Package.ps1 runs this on the finished game
"""
import getpass
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KINDS = (".uasset", ".umap", ".exe")


def changed_art():
    found = subprocess.run(["git", "status", "--porcelain", "-uall", "--", "Content"], cwd=ROOT, capture_output=True, text=True)
    return [line[3:].strip('"') for line in found.stdout.splitlines() if line[0] != "D" and line[1] != "D"]


def main():
    files = sys.argv[1:] or changed_art()
    user = os.path.basename(os.environ.get("USERPROFILE", "")) or getpass.getuser()
    cleaned = 0
    for name in files:
        path = os.path.join(ROOT, name)
        if not path.endswith(KINDS): continue
        with open(path, "rb") as f: old = f.read()
        new = old
        for code in ("latin-1", "utf-16-le"):
            raw = lambda text: re.escape(text.encode(code))
            slash = b"(?:" + raw("\\") + b"|" + raw("/") + b")"
            pattern = b"(" + raw("Users") + slash + b"{1,2})" + raw(user) + b"(?=" + slash + b")"
            new = re.sub(pattern, lambda m: m[1] + ("x" * len(user)).encode(code), new, flags=re.I)
        if new != old:
            with open(path, "wb") as f: f.write(new)
            cleaned += 1
    print(f"Took the user name out of {cleaned} of {len(files)} files")


if __name__ == "__main__": main()
