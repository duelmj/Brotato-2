"""Breaks long lines in the menu code, where clang-format makes Slate's nested brackets unreadable. Tools/Format.ps1 runs it.
    python Tools/wrap_menus.py <file> [file ...]
A line that is too wide is split at the block it contains, so each block gets lines of its own:
    + SVerticalBox::Slot().AutoHeight()
    [
        Label(...)
    ]
and if that is not enough, after a comma, before an operator or before the next call of a chain, as far out as possible.
"""
import re
import sys

WIDTH, TAB = 150, 4


def wide(line):
    return len(line.expandtabs(TAB))


def scan(text):
    """Yields every character outside strings, as (index, character, depth of brackets around it)."""
    depth, i, quote = 0, 0, ""
    while i < len(text):
        c = text[i]
        if quote:
            if c == "\\": i += 1
            elif c == quote: quote = ""
        elif c in "\"'": quote = c
        else:
            if c in ")]}": depth -= 1
            yield i, c, depth
            if c in "([{": depth += 1
        i += 1


def block(text):
    """The first block of content, written as [ ... ] with spaces inside. Only when it closes on this line."""
    open_at, level = None, 0
    for i, c, depth in scan(text):
        if open_at is None:
            if c == "[" and text[i + 1:i + 2] == " ": open_at, level = i, depth
        elif c == "]" and depth == level: return open_at, i
    return None


def balanced(text):
    return sum((c in "([{") - (c in ")]}") for _, c, _ in scan(text)) == 0


def wrap(line):
    indent = line[:len(line) - len(line.lstrip("\t"))]
    text = line[len(indent):]
    if wide(line) <= WIDTH or text.startswith(("//", "/*", "*", "#", "/**")): return [line]
    found = block(text)
    if found:
        a, b = found
        before, inside, after = text[:a].rstrip(), text[a + 1:b].strip(), text[b + 1:]
        out = wrap(indent + before) if before else []
        return out + [indent + "["] + wrap(indent + "\t" + inside) + wrap(indent + "]" + after)
    # A block that only opens here keeps its bracket for the next line.
    if text.endswith("["): return wrap(indent + text[:-1].rstrip()) + [indent + "["]
    return fill(indent, text)


def fill(indent, text):
    """Breaks at the outermost spot before the edge."""
    limit = WIDTH - wide(indent)
    spots = []
    for i, c, depth in scan(text):
        if i > limit: break
        if c == "," and text[i + 1:i + 2] == " ": spots.append((depth, -i, i + 1))
        elif c in "?:" and text[i - 1:i + 2] == f" {c} ": spots.append((depth, -i, i - 1))
        elif c in "&|" and text[i - 1:i + 3] in (" && ", " || "): spots.append((depth, -i, i - 1))
        elif c == "+" and text[i - 1:i + 2] == " + ": spots.append((depth, -i, i - 1))
        elif c == "." and text[i - 1:i] == ")" and text[i + 1:i + 2].isupper(): spots.append((depth, -i, i))
        elif c == ";" and text[i + 1:i + 2] == " ": spots.append((depth, -i, i + 1))
    spots = [s for s in spots if s[2] > limit * 0.35]
    comment = text.find(" // ")
    if not spots or comment >= 0: return [indent + text]
    _, _, at = min(spots)
    rest = text[at:].strip()
    first = indent + text[:at].rstrip()
    more = indent + "\t" + rest
    if wide(more) <= WIDTH: return [first, more]
    return [first] + fill(indent + "\t", rest)


def main():
    for path in sys.argv[1:]:
        raw = open(path, encoding="utf-8", newline="").read()
        lines = raw.replace("\r\n", "\n").split("\n")
        out = []
        for line in lines: out += wrap(line)
        new = "\r\n".join(out)
        # Only spaces and line breaks may differ.
        squeeze = lambda s: re.sub(r"\s+", "", s)
        if squeeze(new) != squeeze(raw): sys.exit(f"{path}: wrapping would change the code, so it was left alone")
        if new != raw: open(path, "w", encoding="utf-8", newline="").write(new)


if __name__ == "__main__": main()
