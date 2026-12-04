"""Check the user manual (docs/manual/*.md and its Portuguese translation, docs/manual/pt-br/*.md).

- every image link points to a file that exists;
- every link to another .md file exists;
- every on-screen text quoted in `code` is a text of the pedal's English catalog (i18n/en/fw-*.json, shared.json),
  a placeholder (%d, %s...) matching any value; texts that are not found are listed for a look (names of effects,
  presets and units are not in the catalog and are fine).

    python tools/manual_check.py
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MANUAL = ROOT / "docs" / "manual"
I18N = ROOT / "i18n" / "en"


def catalog_patterns() -> list[re.Pattern]:
    texts = []
    for f in sorted(I18N.glob("fw-*.json")) + [I18N / "shared.json"]:
        texts += json.loads(f.read_text(encoding="utf-8")).values()
    pats = []
    for t in texts:
        parts = re.split(r"(%[-+ 0#]*\d*(?:\.\d+)?[dusfxXc%])", t)
        rx = "".join(r"[-+]?[\d.]+" if p.startswith("%") and p[-1] in "dufxX" else
                     r".+" if p.startswith("%") and p[-1] in "sc" else re.escape(p) for p in parts)
        pats.append(re.compile(rx, re.IGNORECASE))
        for piece in re.split(r"\s*(?:%[-+ 0#]*\d*(?:\.\d+)?[dusfxXc]|·|:|\n)\s*", t):  # parts of a text
            if len(piece) > 1:
                pats.append(re.compile(re.escape(piece.strip()), re.IGNORECASE))
    return pats


def main() -> int:
    pats = catalog_patterns()
    errors, unknown = 0, {}
    for md in sorted(MANUAL.glob("*.md")) + sorted((MANUAL / "pt-br").glob("*.md")):
        text = md.read_text(encoding="utf-8")
        for target in re.findall(r"\]\(([^)#\s]+)(?:#[^)]*)?\)", text):
            if re.match(r"[a-z]+://", target):
                continue
            if not (md.parent / target).exists():
                print(f"{md.name}: missing link target {target}")
                errors += 1
        prose = re.sub(r"```.*?```", "", text, flags=re.S)
        for code in re.findall(r"`([^`\n]+)`", prose):
            if not any(p.fullmatch(code.strip()) for p in pats):
                unknown.setdefault(code, set()).add(md.name)
    if unknown:
        print("\nquoted texts not in the English catalog (check they are names, values or units):")
        for code, files in sorted(unknown.items()):
            print(f"  `{code}`  ({', '.join(sorted(files))})")
    print(f"\n{errors} broken link(s)")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
