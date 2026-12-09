"""Check the user manual (docs/manual/*.md and its Portuguese translation, docs/manual/pt-br/*.md).

- every image link points to a file that exists;
- every link to another .md file exists, and so does the heading its #anchor names;
- every on-screen text quoted in `code` is a text of the pedal's English catalog (i18n/en/fw-*.json, shared.json),
  capitals included (the screens write in sentence case: an upper-case quote is a text of the old screens),
  a placeholder (%d, %s...) matching any value; texts that are not found are listed for a look (names of effects,
  presets and units are not in the catalog and are fine);
- every Portuguese page keeps the shape of its English page: the same pictures in the same order, the same quoted
  screen texts (they stay in English), as many headings of each level and as many table rows, links to the same
  files in the same order and the same numbers in its prose (a decimal comma is a point);
- every picture in docs/manual/images is used by a page.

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
        rx = "".join("%" if p == "%%" else
                     r"[-+]?[\d.]+" if p.startswith("%") and p[-1] in "dufxX" else
                     r".*" if p.startswith("%") and p[-1] in "sc" else re.escape(p) for p in parts)
        pats.append(re.compile(rx))
        if t != t.strip():                          # " · unstable": a text that follows another
            pats.append(re.compile(re.escape(t.strip())))
        for piece in re.split(r"\s*(?:%[-+ 0#]*\d*(?:\.\d+)?[dusfxXc]|·|:|\n)\s*", t):  # parts of a text
            if len(piece) > 1:
                pats.append(re.compile(re.escape(piece.strip())))
    return pats


def anchors(md: Path) -> set[str]:
    """the anchors GitHub makes of a file's headings (lower case, punctuation dropped, spaces to hyphens)"""
    out = set()
    for line in re.sub(r"```.*?```", "", md.read_text(encoding="utf-8"), flags=re.S).splitlines():
        m = re.match(r"#{1,6}\s+(.*?)\s*$", line)
        if m:
            title = re.sub(r"[`*_]|\[([^\]]*)\]\([^)]*\)", lambda x: x.group(1) or "", m.group(1)).lower()
            out.add(re.sub(r"\s", "-", re.sub(r"[^\w\s-]", "", title)))
    return out


def shape(md: Path) -> dict:
    """what a translation must keep of a page: its pictures in order, the screen texts it quotes, how many headings
    of each level and how many table rows it has, the files it links to in order, the numbers in its prose"""
    text = re.sub(r"```.*?```", "", md.read_text(encoding="utf-8"), flags=re.S)
    prose = re.sub(r"`[^`\n]+`|\]\([^)\s]*\)", "", text)       # no quoted texts, no link targets
    return {
        "pictures": re.findall(r"!\[[^\]]*\]\(([^)\s]*)\)", text),
        "quoted texts": sorted(set(re.findall(r"`([^`\n]+)`", text))),
        "headings": [len(m) for m in re.findall(r"^(#{1,6})\s", text, flags=re.M)],
        "table rows": len(re.findall(r"^\|", text, flags=re.M)),
        "links": re.findall(r"(?<!!)\[[^\]]*\]\(([^)#\s]*)(?:#[^)\s]*)?\)", text),   # the files, in order
        "numbers": sorted(n.replace(",", ".") for n in re.findall(r"\d+(?:[.,]\d+)?", prose)),
    }


def parity() -> int:
    """the Portuguese copy against the English page of the same name; the number of differences"""
    errors = 0
    for en in sorted(MANUAL.glob("*.md")):
        pt = MANUAL / "pt-br" / en.name
        if not pt.exists():
            print(f"pt-br/{en.name}: missing")
            errors += 1
            continue
        if en.name == "README.md":                  # the copy's has the glossary too
            continue
        a, b = shape(en), shape(pt)
        for what in ("pictures", "links"):          # the copy is one folder down
            b[what] = [p.removeprefix("../") for p in b[what]]
        for what in a:
            if a[what] == b[what]:
                continue
            errors += 1
            if what in ("quoted texts", "numbers"):
                only_en, only_pt = list(a[what]), list(b[what])
                for t in b[what]:
                    if t in only_en:
                        only_en.remove(t)
                for t in a[what]:
                    if t in only_pt:
                        only_pt.remove(t)
                print(f"pt-br/{en.name}: {what} differ: {len(only_en)} only in English"
                      f" ({', '.join(only_en[:6])}...), {len(only_pt)} only in the copy ({', '.join(only_pt[:6])}...)")
            else:
                print(f"pt-br/{en.name}: {what} differ from the English page")
    return errors


def main() -> int:
    pats = catalog_patterns()
    errors, unknown = 0, {}
    for md in sorted(MANUAL.glob("*.md")) + sorted((MANUAL / "pt-br").glob("*.md")):
        text = md.read_text(encoding="utf-8")
        for target, anchor in re.findall(r"\]\(([^)#\s]*)(?:#([^)\s]*))?\)", text):
            if re.match(r"[a-z]+://", target):
                continue
            dest = md.parent / target if target else md
            if not dest.exists():
                print(f"{md.parent.name}/{md.name}: missing link target {target}")
                errors += 1
            elif anchor and dest.suffix == ".md" and anchor not in anchors(dest):
                print(f"{md.parent.name}/{md.name}: no heading for {target}#{anchor}")
                errors += 1
        prose = re.sub(r"```.*?```", "", text, flags=re.S)
        for code in re.findall(r"`([^`\n]+)`", prose):
            if not any(p.fullmatch(code.strip()) for p in pats):
                unknown.setdefault(code, set()).add(md.name if md.parent == MANUAL else f"{md.parent.name}/{md.name}")
    if unknown:
        print("\nquoted texts not in the English catalog (check they are names, values or units):")
        for code, files in sorted(unknown.items()):
            print(f"  `{code}`  ({', '.join(sorted(files))})")
    print(f"\n{errors} broken link(s)")
    print("\nthe Portuguese copy against the English pages:")
    drift = parity()
    print(f"{drift} difference(s)")
    used = {m for md in list(MANUAL.glob("*.md")) + list((MANUAL / "pt-br").glob("*.md"))
            for m in re.findall(r"images/([\w.-]+\.png)", md.read_text(encoding="utf-8"))}
    orphans = sorted(p.name for p in (MANUAL / "images").glob("*.png") if p.name not in used)
    if orphans:
        print(f"\npictures no page uses: {', '.join(orphans)}")
    return 1 if errors or drift else 0


if __name__ == "__main__":
    sys.exit(main())
