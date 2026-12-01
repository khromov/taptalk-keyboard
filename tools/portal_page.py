#!/usr/bin/env python3
"""The settings page the device serves: tools/portal/form.html -> the PAGE_FORM literal in main/provisioning.c.

  tools/portal_page.py           rewrite the literal from the HTML
  tools/portal_page.py --check   say whether the two agree (exit 1 if not); CI runs this

Edit form.html, never the literal. tools/preview_portal.py serves the result from a mock device, with no board.

form.html is the page as the browser gets it, written a line at a time:
  - a line that starts with //C is a comment for the C file and never reaches the browser;
  - every other line becomes one C string literal, and the lines are joined with nothing between them, so a space
    that must survive a line break is written at the start of the next line;
  - anything outside ASCII goes out as \\xHH bytes (UTF-8), and the literal is closed and reopened where the next
    character is a hex digit, which the escape would otherwise swallow.
Inside <script>, write non-ASCII as \\uXXXX: the page is served without a charset header.
"""
import re
import sys
import textwrap
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HTML = ROOT / "tools/portal/form.html"
C_FILE = ROOT / "main/provisioning.c"
NAME = "PAGE_FORM"
HEX = set("0123456789abcdefABCDEF")


def literal(line: str) -> str:
    out, after_escape = [], False
    for ch in line:
        raw = ch.encode()
        if len(raw) > 1:
            out.append("".join(f"\\x{b:02x}" for b in raw))
            after_escape = True
            continue
        if after_escape and ch in HEX:
            out.append('" "')
        after_escape = False
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "?" and out and out[-1].endswith("?"):
            out.append("\\?")  # "??x" would be a trigraph
        else:
            out.append(ch)
    return '    "' + "".join(out) + '"'


def convert(html: str) -> str:
    rows, comment = [f"static const char {NAME}[] ="], []
    for raw in html.splitlines():
        if raw.startswith("//C"):
            comment.append(raw[3:].strip())
            continue
        if comment:
            text = textwrap.wrap(" ".join(comment), width=74, break_on_hyphens=False)
            rows.append("    /* " + "\n     * ".join(text) + " */")
            comment = []
        rows.append(literal(raw))
    rows[-1] += ";"
    return "\n".join(rows) + "\n"


def main() -> int:
    check = sys.argv[1:] == ["--check"]
    if sys.argv[1:] and not check:
        sys.exit(__doc__)
    block = convert(HTML.read_text(encoding="utf-8"))
    script = HTML.read_text(encoding="utf-8").split("<script>", 1)[-1]
    if any(ord(c) > 127 for line in script.splitlines() if not line.startswith("//C") for c in line):
        sys.exit(f"{HTML.relative_to(ROOT)}: non-ASCII inside <script>; write it as \\uXXXX")
    src = C_FILE.read_text(encoding="utf-8")
    pattern = re.compile(
        rf'static const char {NAME}\[\] =\n(?:(?:\s*/\*.*?\*/)|(?:\s*"(?:[^"\\]|\\.)*"))*;\n', re.S)
    found = pattern.search(src)
    if not found:
        sys.exit(f"{NAME} not found in {C_FILE.relative_to(ROOT)}")
    if found.group(0) == block:
        print(f"{NAME} agrees with {HTML.relative_to(ROOT)}")
        return 0
    if check:
        print(f"{NAME} in {C_FILE.relative_to(ROOT)} is not what {HTML.relative_to(ROOT)} makes.\n"
              f"Run tools/portal_page.py (and edit the HTML, not the literal).", file=sys.stderr)
        return 1
    C_FILE.write_text(pattern.sub(lambda m: block, src, count=1), encoding="utf-8")
    print(f"{NAME} rewritten: {len(block.splitlines())} lines")
    return 0


if __name__ == "__main__":
    sys.exit(main())
