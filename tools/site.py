"""Build waveod's website (GitHub Pages) from site/, CHANGELOG.md and CHANGELOG.pt-BR.md.

    python tools/site.py                    build into out/site
    python tools/site.py --out DIR          build into DIR
    python tools/site.py --serve [PORT]     build, then serve it on http://localhost:PORT/waveod/ (8000)

One static copy per language (site/i18n/<lang>.json): English at /, Brazilian Portuguese at /pt-br/. The look is
waveod Studio's (studio/DESIGN.md); the effect menus' colours and line icons are read from the Studio's
studio/ui/src/lib/menus.ts, so the site never drifts from the app. The versions come from the changelogs (the
"Unreleased" section is left out) and their dates from the git tags. A version shows only once its GitHub release
is published with its update file (the releases are read from GitHub's API, GITHUB_TOKEN if set), and the download
page lists only the files its release has: a tag pushed before Release firmware has attached them never leads to
dead links. On GitHub Actions a failure to read the releases stops the build; elsewhere (a local preview offline)
every tagged version is taken as released. Standard library only.

Checks that stop the build: a released version missing from a translated changelog, a link inside the site that
leads nowhere, and (when the repository's local guard .git/hooks/deny_scan.py exists) a word it keeps out.
"""
import argparse
import functools
import html
import http.server
import importlib.util
import json
import os
import re
import shutil
import subprocess
import sys
import urllib.request
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SITE = ROOT / "site"
# This repository's site: the fork's Pages reads the fork's releases and links. Without GITHUB_REPOSITORY
# (a local preview), it defaults to the upstream repository.
_REPO_SLUG = os.environ.get("GITHUB_REPOSITORY", "zxmarcos/waveod")
_OWNER, _NAME = _REPO_SLUG.split("/", 1)
REPO = "https://github.com/" + _REPO_SLUG
SITE_URL = "https://%s.github.io/%s/" % (_OWNER.lower(), _NAME)
LANGS = ("en", "pt-br")          # the first is the default, at the site's root
PAGES = ("home", "features", "download", "changes")


# ---------------------------------------------------------------- sources

def load_lang(code):
    return json.loads((SITE / "i18n" / f"{code}.json").read_text(encoding="utf-8"))


def menus():
    """{menu tag: (colour, dark colour, icon path)} and {icon name: path} from the Studio's menus.ts"""
    src = (ROOT / "studio" / "ui" / "src" / "lib" / "menus.ts").read_text(encoding="utf-8")
    icons = dict(re.findall(r"^\s+(\w+): '([^']+)',", src, re.M))
    table = {}
    for tag, _key, color, dark, icon in re.findall(
            # the Dark theme's two colours; the Light theme's pair after them (if any) is not the site's
            r"\['(\w+)', '([\w.]+)', '(#[0-9A-Fa-f]{6})', '(#[0-9A-Fa-f]{6})', (?:'#[0-9A-Fa-f]{6}', '#[0-9A-Fa-f]{6}', )?'(\w+)'\]", src):
        table[tag] = (color, dark, icons[icon])
    return table, icons


def parse_changelog(path):
    """[(version, summary, [bullet, ...])], newest first, without Unreleased; texts in the changelog's Markdown"""
    out, cur, block = [], None, None
    for raw in path.read_text(encoding="utf-8").splitlines():
        if raw.startswith("## "):
            name = raw[3:].strip()
            cur = None
            if re.fullmatch(r"v\d+\.\d+\.\d+", name):
                cur = [name, [], []]
                out.append(cur)
            block = None
            continue
        if cur is None:
            continue
        if raw.startswith("- "):
            cur[2].append(raw[2:].strip())
            block = "bullet"
        elif raw.startswith("  ") and raw.strip() and block == "bullet":
            cur[2][-1] += " " + raw.strip()
        elif raw.strip() and block != "bullet":
            cur[1].append(raw.strip())
            block = "summary"
        elif not raw.strip() and block == "summary":
            block = None
    return [(v, " ".join(s), b) for v, s, b in out]


def tag_date(version):
    """the date of the tagged commit (YYYY-MM-DD), or None"""
    r = subprocess.run(["git", "log", "-1", "--format=%cs", version], cwd=ROOT, capture_output=True, text=True)
    return r.stdout.strip() or None


def released_assets():
    """{tag: {asset name, ...}} of the published releases (not drafts), or None when GitHub cannot be read"""
    slug = REPO.split("github.com/")[1]
    req = urllib.request.Request(f"https://api.github.com/repos/{slug}/releases?per_page=100",
                                 headers={"Accept": "application/vnd.github+json", "User-Agent": "waveod-site"})
    token = os.environ.get("GITHUB_TOKEN")
    if token:
        req.add_header("Authorization", f"Bearer {token}")
    try:
        with urllib.request.urlopen(req, timeout=30) as r:
            releases = json.load(r)
    except (OSError, ValueError) as e:
        print(f"the releases could not be read: {e}", file=sys.stderr)
        return None
    return {x["tag_name"]: {a["name"] for a in x.get("assets", [])} for x in releases if not x.get("draft")}


def fmt_date(iso, lang):
    if not iso:
        return ""
    d = datetime.strptime(iso, "%Y-%m-%d")
    if lang == "pt-br":
        months = ("janeiro", "fevereiro", "março", "abril", "maio", "junho", "julho", "agosto", "setembro",
                  "outubro", "novembro", "dezembro")
        return f"{d.day} de {months[d.month - 1]} de {d.year}"
    months = ("January", "February", "March", "April", "May", "June", "July", "August", "September", "October",
              "November", "December")
    return f"{months[d.month - 1]} {d.day}, {d.year}"


# ---------------------------------------------------------------- text

def inline(text):
    """the changelogs' and the site texts' inline Markdown: `code`, **bold**, [text](link), docs/x.md paths"""
    parts = re.split(r"(`[^`]+`)", text)
    out = []
    for p in parts:
        if p.startswith("`") and p.endswith("`") and len(p) > 1:
            out.append(f"<code>{html.escape(p[1:-1])}</code>")
            continue
        s = html.escape(p, quote=False)
        s = re.sub(r"\*\*(.+?)\*\*", r"<strong>\1</strong>", s)
        s = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", lambda m: f'<a href="{repo_link(m.group(2))}">{m.group(1)}</a>', s)
        s = re.sub(r"(?<![\w/\"])(docs/[\w/.-]+\.md)",
                   lambda m: f'<a href="{REPO}/blob/main/{m.group(1)}">{m.group(1)}</a>', s)
        out.append(s)
    return "".join(out)


def repo_link(target):
    if re.match(r"[a-z]+:", target) or target.startswith("#"):
        return target
    return f"{REPO}/blob/main/{target}"


def fill(text, **values):
    for k, v in values.items():
        text = text.replace("{" + k + "}", v)
    return text


# ---------------------------------------------------------------- pieces

class Ctx:
    """one page being built: its language, where it sits, and the shared data"""

    def __init__(self, lang, t, page, data):
        self.lang, self.t, self.page, self.data = lang, t, page, data
        depth = (0 if lang == LANGS[0] else 1) + (1 if t["slugs"][page] else 0)
        self.root = "../" * depth or "./"

    def url(self, page, lang=None):
        lang = lang or self.lang
        t = self.data["langs"][lang]
        prefix = "" if lang == LANGS[0] else f"{lang}/"
        return self.root + prefix + t["slugs"][page]

    def abs_url(self, page, lang=None):
        lang = lang or self.lang
        prefix = "" if lang == LANGS[0] else f"{lang}/"
        return SITE_URL + prefix + self.data["langs"][lang]["slugs"][page]

    def asset(self, path):
        return self.root + "assets/" + path

    def img(self, name):
        return f"{self.root}images/pedal/{name}.png"           # English in every language (the user's choice)


def svg(path, size=20, stroke=2, cls=""):
    c = f' class="{cls}"' if cls else ""
    return (f'<svg{c} width="{size}" height="{size}" viewBox="0 0 24 24" fill="none" stroke="currentColor" '
            f'stroke-width="{stroke}" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">'
            f'<path d="{path}"/></svg>')


def icon(ctx, name, size=20, stroke=2):
    return svg(ctx.data["icons"][name], size, stroke)


def menu_vars(ctx, tag):
    color, dark, _ = ctx.data["menus"][tag]
    return f"--c:{color};--dark:{dark}"


def block(ctx, tag, label=None, sub=None, href=None, small=False, icon_name=None):
    """an effect block as the Studio draws it: rounded square in the menu colour, icon, name under it"""
    _color, _dark, path = ctx.data["menus"][tag]
    if icon_name:
        path = ctx.data["icons"][icon_name]
    el = "a" if href else "div"
    attr = f' href="{href}"' if href else ""
    cap = f'<span class="b-label">{html.escape(label or tag)}</span>' if label is not False else ""
    s = f'<span class="b-sub">{sub}</span>' if sub else ""
    return (f'<{el} class="block{" small" if small else ""}" style="{menu_vars(ctx, tag)}"{attr}>'
            f'<span class="face">{svg(path, 30 if not small else 22, 1.9)}</span>{cap}{s}</{el}>')


def head(ctx, title, description):
    t = ctx.t
    alts = "".join(f'<link rel="alternate" hreflang="{ctx.data["langs"][l]["html_lang"]}" '
                   f'href="{ctx.abs_url(ctx.page, l)}">' for l in LANGS)
    alts += f'<link rel="alternate" hreflang="x-default" href="{ctx.abs_url(ctx.page, LANGS[0])}">'
    feed = f'{ctx.url("changes")}feed.xml'
    return f"""<!DOCTYPE html>
<html lang="{t['html_lang']}">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{html.escape(title)}</title>
<meta name="description" content="{html.escape(description)}">
<meta name="theme-color" content="#0a0a09">
<link rel="canonical" href="{ctx.abs_url(ctx.page)}">
{alts}
<link rel="alternate" type="application/atom+xml" title="{html.escape(t['changes']['feed_title'])}" href="{feed}">
<meta property="og:title" content="{html.escape(title)}">
<meta property="og:description" content="{html.escape(description)}">
<meta property="og:type" content="website">
<meta property="og:url" content="{ctx.abs_url(ctx.page)}">
<meta property="og:image" content="{SITE_URL}images/pedal/preset.png">
<link rel="icon" href="{ctx.asset('favicon.png')}">
<link rel="preload" href="{ctx.asset('fonts/BarlowSemiCondensed-SemiBold.ttf')}" as="font" type="font/ttf" crossorigin>
<link rel="stylesheet" href="{ctx.asset('site.css')}">
<script src="{ctx.asset('site.js')}" defer></script>
</head>
"""


def topbar(ctx):
    t = ctx.t
    tabs = []
    for p in PAGES:
        cur = ' aria-current="page"' if p == ctx.page else ""
        tabs.append(f'<a href="{ctx.url(p)}"{cur}>{html.escape(t["nav"][p])}</a>')
    other = [l for l in LANGS if l != ctx.lang][0]
    o = ctx.data["langs"][other]
    return f"""<a class="skip" href="#main">{html.escape(t['skip'])}</a>
<header class="top">
  <a class="brand" href="{ctx.url('home')}"><img src="{ctx.asset('mark.png')}" alt="" width="52" height="20"><span class="word">waveod</span></a>
  <nav class="tabs" aria-label="waveod">{''.join(tabs)}</nav>
  <div class="top-right">
    <a class="gh" href="{REPO}" title="{html.escape(t['github'])}" aria-label="{html.escape(t['github'])}">{github_svg()}</a>
    <a class="lang" href="{ctx.url(ctx.page, other)}" hreflang="{o['html_lang']}" lang="{o['html_lang']}" title="{html.escape(t['lang_switch'])}">{icon(ctx, 'globe', 16)}<span class="code">{t['short']}</span><span class="to">{o['short']}</span></a>
  </div>
</header>
"""


def github_svg():
    return ('<svg width="18" height="18" viewBox="0 0 16 16" aria-hidden="true" fill="currentColor"><path d="M8 0C3.58 '
            '0 0 3.58 0 8c0 3.54 2.29 6.53 5.47 7.59.4.07.55-.17.55-.38 0-.19-.01-.82-.01-1.49-2.01.37-2.53-.49-2.69-.94'
            '-.09-.23-.48-.94-.82-1.13-.28-.15-.68-.52-.01-.53.63-.01 1.08.58 1.23.82.72 1.21 1.87.87 2.33.66.07-.52.28-.87'
            '.51-1.07-1.78-.2-3.64-.89-3.64-3.95 0-.87.31-1.59.82-2.15-.08-.2-.36-1.02.08-2.12 0 0 .67-.21 2.2.82.64-.18 '
            '1.32-.27 2-.27.68 0 1.36.09 2 .27 1.53-1.04 2.2-.82 2.2-.82.44 1.1.16 1.92.08 2.12.51.56.82 1.27.82 2.15 0 '
            '3.07-1.87 3.75-3.65 3.95.29.25.54.73.54 1.48 0 1.07-.01 1.93-.01 2.2 0 .21.15.46.55.38A8.013 8.013 0 0016 8c0'
            '-4.42-3.58-8-8-8z"/></svg>')


def footer(ctx):
    t, f = ctx.t, ctx.t["footer"]
    v = ctx.data["latest"]
    return f"""<footer class="status">
  <span class="item main"><span class="dot"></span>waveod {v}</span>
  <span class="item"><a href="{REPO}/blob/main/LICENSE">{html.escape(f['license'])}</a></span>
  <span class="item"><a href="{REPO}">GitHub</a></span>
  <span class="item"><a href="{ctx.url('changes')}feed.xml">{html.escape(f['feed'])}</a></span>
  <span class="item grow">{html.escape(f['unofficial'])} <a href="{ctx.url('download')}#disclaimer">{html.escape(f['disclaimer'])}</a></span>
</footer>
</body>
</html>
"""


def screen(ctx, name, alt, cls="screen"):
    return (f'<img class="{cls}" src="{ctx.img(name)}" width="480" height="272" alt="{html.escape(alt)}" '
            f'loading="lazy" decoding="async">')


def dl_url(name, version):
    return f"{REPO}/releases/download/{version}/{name}"


# ---------------------------------------------------------------- pages

def page_home(ctx):
    t, h = ctx.t, ctx.t["home"]
    v, versions = ctx.data["latest"], ctx.data["versions"][ctx.lang]
    date = fmt_date(ctx.data["dates"].get(v), ctx.lang)

    shots = h["screens"]
    slides = "".join(
        f'<figure class="slide{" on" if i == 0 else ""}" data-i="{i}">'
        f'<img src="{ctx.img(s["img"])}" width="480" height="272" alt="{html.escape(s["caption"])}"'
        f'{"" if i == 0 else " loading=\"lazy\""} decoding="async"></figure>'
        for i, s in enumerate(shots))
    tabs = "".join(
        f'<button type="button" role="tab" aria-selected="{"true" if i == 0 else "false"}" data-i="{i}">'
        f'{html.escape(s["tab"])}</button>' for i, s in enumerate(shots))
    captions = "".join(f'<p class="cap{" on" if i == 0 else ""}" data-i="{i}">{html.escape(s["caption"])}</p>'
                       for i, s in enumerate(shots))

    chain = []
    for i, b in enumerate(h["stock_blocks"]):
        chain.append(block(ctx, b["menu"], b["menu"], f'<span class="n">{b["count"]}</span>'))
    chain_html = ('<div class="chain-row"><span class="pill">IN</span>' +
                  "".join(f'<span class="w"></span>{c}' for c in chain) +
                  '<span class="w"></span><span class="pill">OUT</span></div>')

    rows = "".join(
        f'<li class="{kind}"><span class="k">{html.escape(k)}</span><span class="v">{html.escape(val)}</span></li>'
        for k, val, kind in h["kept_rows"])

    spots = []
    for i, s in enumerate(h["spots"]):
        spots.append(f"""<article class="spot{' flip' if i % 2 else ''}" style="{menu_vars(ctx, s['menu'])}">
  <div class="spot-shot"><div class="bezel">{screen(ctx, s['img'], s['title'])}</div></div>
  <div class="spot-text">
    <p class="tag">{icon(ctx, s['icon'], 18)}<span>{html.escape(s['kicker'])}</span></p>
    <h3>{html.escape(s['title'])}</h3>
    <p>{inline(s['text'])}</p>
  </div>
</article>""")

    more = "".join(
        f'<li style="{menu_vars(ctx, m["menu"])}"><span class="mi">{icon(ctx, m["icon"], 22, 1.9)}</span>'
        f'<span><strong>{html.escape(m["title"])}</strong><span>{inline(m["text"])}</span></span></li>'
        for m in h["more"])

    points = "".join(f"<li>{inline(p)}</li>" for p in h["studio_points"])

    lv, lsum, lbul = versions[0]

    steps = "".join(
        f'<li><span class="num">{i}</span><span><strong>{html.escape(s["title"])}</strong>'
        f'<span>{inline(fill(s["text"], version=v))}</span></span></li>'
        for i, s in enumerate(t["download"]["install_steps"], 1))

    return head(ctx, h["title"], t["description"]) + "<body class=\"home\">\n" + topbar(ctx) + f"""
<main id="main">
<section class="hero">
  <div class="hero-text">
    <a class="chip" href="{ctx.url('changes')}#{v}"><span class="dot"></span><span class="mono">{v}</span><span class="sep"></span>{html.escape(date)}</a>
    <h1>{html.escape(h['h1'])}</h1>
    <p class="lead">{inline(h['lead'])}</p>
    <div class="actions">
      <a class="btn primary" href="{ctx.url('download')}">{icon(ctx, 'download', 18)}<span>{html.escape(fill(h['cta'], version=v))}</span></a>
      <a class="btn" href="{ctx.url('changes')}">{html.escape(h['cta2'])}</a>
    </div>
    <p class="note">{inline(h['note'])}</p>
  </div>
  <div class="hero-pedal" data-carousel>
    <div class="bezel big">
      <div class="slides">{slides}</div>
    </div>
    <div class="tabs-row" role="tablist" aria-label="{html.escape(h['screens_label'])}">{tabs}</div>
    <div class="caps" aria-live="polite">{captions}</div>
  </div>
</section>

<section class="stock band">
  <div class="wrap">
    <h2>{html.escape(h['stock_title'])}</h2>
    <p class="sub">{inline(h['stock_text'])}</p>
  </div>
  <div class="chain" role="img" aria-label="{html.escape(h['stock_title'])}">{chain_html}</div>
  <p class="wrap fine">{inline(h['stock_note'])}</p>
</section>

<section class="kept wrap">
  <div class="kept-text">
    <h2>{html.escape(h['kept_title'])}</h2>
    <p class="sub">{inline(h['kept_text'])}</p>
  </div>
  <div class="panel sys">
    <p class="panel-head">{html.escape(h['kept_head'])}</p>
    <ul>{rows}</ul>
  </div>
</section>

<section class="spots wrap">{''.join(spots)}</section>

<section class="more wrap">
  <h2>{html.escape(h['more_title'])}</h2>
  <ul class="more-list">{more}</ul>
  <p class="more-link"><a class="btn" href="{ctx.url('features')}">{html.escape(t['nav']['features'])}{icon(ctx, 'next', 16)}</a></p>
</section>

<section class="studio band">
  <div class="wrap studio-in">
    <div class="studio-text">
      <p class="tag accent">{icon(ctx, 'screen', 18)}<span>{html.escape(h['studio_kicker'])}</span></p>
      <h2>{html.escape(h['studio_title'])}</h2>
      <p class="sub">{inline(h['studio_text'])}</p>
      <ul class="ticks">{points}</ul>
    </div>
    <div class="window">

      <img src="{ctx.root}images/studio/studio_grid.png" width="1440" height="960" alt="{html.escape(h['studio_img_alt'])}" loading="lazy" decoding="async">
    </div>
  </div>
</section>

<section class="latest wrap">
  <div class="panel rel">
    <p class="panel-head"><span>{html.escape(h['latest_kicker'])}</span><span class="mono">{lv} · {html.escape(date)}</span></p>
    <p class="rel-sum">{inline(lsum)}</p>
    <a class="more-a" href="{ctx.url('changes')}#{lv}">{html.escape(fill(h['latest_more'], n=str(len(lbul))))}{icon(ctx, 'next', 16)}</a>
  </div>
  <div class="install">
    <h2>{html.escape(h['install_title'])}</h2>
    <ol class="steps">{steps}</ol>
    <div class="actions">
      <a class="btn primary" href="{ctx.url('download')}">{icon(ctx, 'download', 18)}<span>{html.escape(fill(h['cta'], version=v))}</span></a>
      <a class="btn" href="{ctx.url('download')}#install">{html.escape(h['install_more'])}</a>
    </div>
  </div>
</section>
</main>
""" + footer(ctx)


def page_features(ctx):
    t, f = ctx.t, ctx.t["features"]
    groups = []
    for g in f["groups"]:
        items = "".join(
            f'<li style="{menu_vars(ctx, it["menu"])}"><span class="mi">{icon(ctx, it["icon"], 22, 1.9)}</span>'
            f'<span><strong>{html.escape(it["title"])}</strong><span>{inline(it["text"])}</span></span></li>'
            for it in g["items"])
        groups.append(f'<section class="fgroup"><h2>{html.escape(g["title"])}</h2><ul class="more-list wide">{items}</ul></section>')
    pedal = "".join(
        f'<figure><div class="bezel">{screen(ctx, s["img"], s["caption"])}</div><figcaption>{html.escape(s["caption"])}</figcaption></figure>'
        for s in f["pedal_shots"])
    studio = "".join(
        f'<div class="window">'
        f'<img src="{ctx.root}images/studio/{s["img"]}.png" width="1440" height="960" alt="{html.escape(s["alt"])}" loading="lazy" decoding="async"></div>'
        for s in f["studio_shots"])
    return head(ctx, f'{f["title"]} · waveod', t["description"]) + "<body>\n" + topbar(ctx) + f"""
<main id="main" class="wrap page">
<header class="page-head">
  <h1>{html.escape(f['h1'])}</h1>
  <p class="lead">{inline(f['lead'])}</p>
</header>
{groups[0]}
<section class="gallery"><h2>{html.escape(f['pedal_title'])}</h2><div class="shots">{pedal}</div></section>
{''.join(groups[1:3])}
{groups[3]}
<section class="gallery studio-shots">{studio}</section>
{''.join(groups[4:])}
</main>
""" + footer(ctx)


def page_download(ctx):
    t, d = ctx.t, ctx.t["download"]
    v = ctx.data["latest"]
    date = fmt_date(ctx.data["dates"].get(v), ctx.lang)
    have = (ctx.data["assets"] or {}).get(v)       # None: not read, every file listed
    files = []
    for f in d["files"]:
        name = fill(f["name"], version=v)
        if have is not None and name not in have:
            continue
        cls = ' class="main"' if f.get("main") else ""
        files.append(f'<li{cls}><a href="{dl_url(name, v)}">{icon(ctx, "download", 18)}<span class="mono">{html.escape(name)}</span></a>'
                     f'<span class="what">{inline(fill(f["what"], version=v))}</span></li>')
    steps = "".join(
        f'<li><span class="num">{i}</span><span><strong>{html.escape(s["title"])}</strong>'
        f'<span>{inline(fill(s["text"], version=v))}</span></span></li>'
        for i, s in enumerate(d["install_steps"], 1))
    stock = d["stock_fw"]
    back = "".join(f"<p>{inline(p)}</p>" for p in d["back_text"])
    back = back.replace(html.escape(stock, quote=False),
                        f'<a class="mono" href="{REPO}/raw/main/blobs/{stock}">{stock}</a>', 1)
    disc = "".join(f"<p>{inline(p)}</p>" for p in d["disclaimer"])
    return head(ctx, f'{d["title"]} · waveod', t["description"]) + "<body>\n" + topbar(ctx) + f"""
<main id="main" class="wrap page">
<header class="page-head">
  <h1>{html.escape(fill(d['h1'], version=v))}</h1>
  <p class="lead">{inline(fill(d['lead'], date=date))}</p>
</header>
<section class="panel files">
  <p class="panel-head"><span>{html.escape(d['files_title'])}</span><a class="mono" href="{REPO}/releases">{html.escape(d['older'])}</a></p>
  <ul>{''.join(files)}</ul>
</section>
<div class="two">
  <section id="install">
    <h2>{html.escape(d['install_title'])}</h2>
    <ol class="steps">{steps}</ol>
  </section>
  <section>
    <h2>{html.escape(d['back_title'])}</h2>
    <div class="prose">{back}</div>
    <h2>{html.escape(d['manual_title'])}</h2>
    <div class="prose"><p>{inline(d['manual_text'])}</p>
    <p><a class="btn" href="{REPO}/blob/main/{d['manual_doc']}">{html.escape(d['manual_link'])}{icon(ctx, 'next', 16)}</a></p></div>
  </section>
</div>
<section id="disclaimer" class="panel disclaimer">
  <p class="panel-head"><span>{html.escape(d['disclaimer_title'])}</span></p>
  <div class="prose">{disc}</div>
</section>
</main>
""" + footer(ctx)


def page_changes(ctx):
    t, c = ctx.t, ctx.t["changes"]
    versions = ctx.data["versions"][ctx.lang]
    side, body = [], []
    for i, (v, summary, bullets) in enumerate(versions):
        date = fmt_date(ctx.data["dates"].get(v), ctx.lang)
        badge = f'<span class="badge">{html.escape(c["latest"])}</span>' if i == 0 else ""
        side.append(f'<li><a href="#{v}"><span class="mono">{v}</span>{badge}</a></li>')
        items = "".join(f"<li>{inline(b)}</li>" for b in bullets)
        body.append(f"""<article class="version" id="{v}">
  <header><h2 class="mono">{v}</h2>{badge}<span class="date">{html.escape(fill(c['released'], date=date))}</span>
  <a class="gh-rel" href="{REPO}/releases/tag/{v}">{html.escape(c['on_github'])}{icon(ctx, 'next', 14)}</a></header>
  <p class="rel-sum">{inline(summary)}</p>
  <ul class="rel-list">{items}</ul>
</article>""")
    return head(ctx, f'{c["title"]} · waveod', t["description"]) + "<body>\n" + topbar(ctx) + f"""
<main id="main" class="wrap page changes">
<header class="page-head">
  <h1>{html.escape(c['h1'])}</h1>
  <p class="lead">{inline(c['lead'])}</p>
</header>
<div class="log">
  <nav class="browser" aria-label="{html.escape(c['versions'])}"><p class="panel-head">{html.escape(c['versions'])}</p><ul>{''.join(side)}</ul></nav>
  <div class="entries">{''.join(body)}</div>
</div>
</main>
""" + footer(ctx)


def feed(ctx):
    """an Atom feed of the versions in this language"""
    c = ctx.t["changes"]
    entries = []
    for v, summary, bullets in ctx.data["versions"][ctx.lang]:
        iso = ctx.data["dates"].get(v) or "2026-01-01"
        content = f"<p>{inline(summary)}</p><ul>{''.join(f'<li>{inline(b)}</li>' for b in bullets)}</ul>"
        url = ctx.abs_url("changes") + "#" + v
        entries.append(f"""<entry><title>waveod {v}</title><id>{url}</id><link href="{url}"/>
<updated>{iso}T00:00:00Z</updated><summary>{html.escape(summary)}</summary>
<content type="html">{html.escape(content)}</content></entry>""")
    newest = ctx.data["dates"].get(ctx.data["latest"]) or "2026-01-01"
    return f"""<?xml version="1.0" encoding="utf-8"?>
<feed xmlns="http://www.w3.org/2005/Atom" xml:lang="{ctx.t['html_lang']}">
<title>{html.escape(c['feed_title'])}</title><id>{ctx.abs_url('changes')}</id>
<link href="{ctx.abs_url('changes')}"/><link rel="self" href="{ctx.abs_url('changes')}feed.xml"/>
<updated>{newest}T00:00:00Z</updated><author><name>waveod</name></author>
{''.join(entries)}
</feed>
"""


# ---------------------------------------------------------------- build

def build(out):
    langs = {l: load_lang(l) for l in LANGS}
    table, icons = menus()
    versions = {l: parse_changelog(ROOT / langs[l]["changelog"]) for l in LANGS}
    dates = {v: tag_date(v) for v, _, _ in versions[LANGS[0]]}
    untagged = [v for v, d in dates.items() if not d]
    if untagged:
        print(f"not tagged yet, left out: {', '.join(untagged)}")
    versions[LANGS[0]] = [x for x in versions[LANGS[0]] if dates[x[0]]]
    assets = released_assets()
    if assets is None:
        if os.environ.get("GITHUB_ACTIONS"):
            sys.exit("the releases could not be read: the website is not built without them")
        print("every tagged version taken as released (a local preview)")
    else:
        waiting = [v for v, _, _ in versions[LANGS[0]] if f"waveod-{v}.bin" not in assets.get(v, ())]
        if waiting:
            print(f"no published release with its update file yet, left out: {', '.join(waiting)}")
        versions[LANGS[0]] = [x for x in versions[LANGS[0]] if x[0] not in waiting]
    names = [v for v, _, _ in versions[LANGS[0]]]
    for l in LANGS[1:]:
        missing = [v for v in names if v not in [x for x, _, _ in versions[l]]]
        if missing:
            sys.exit(f"{langs[l]['changelog']}: no translation of {', '.join(missing)}")
        order = {v: i for i, v in enumerate(names)}
        versions[l] = sorted([x for x in versions[l] if x[0] in order], key=lambda x: order[x[0]])
    data = {"langs": langs, "menus": table, "icons": icons, "versions": versions, "latest": names[0],
            "dates": dates, "assets": assets}

    if out.exists():
        shutil.rmtree(out)
    (out / "assets" / "fonts").mkdir(parents=True)
    for f in ("site.css", "site.js"):
        shutil.copy(SITE / "assets" / f, out / "assets" / f)
    fonts = ROOT / "studio" / "ui" / "src" / "assets" / "fonts"
    for f in ("BarlowSemiCondensed-Medium.ttf", "BarlowSemiCondensed-SemiBold.ttf", "BarlowSemiCondensed-Bold.ttf",
              "OFL-Barlow.txt"):
        shutil.copy(fonts / f, out / "assets" / "fonts" / f)
    shutil.copy(ROOT / "studio" / "ui" / "src" / "assets" / "mark.png", out / "assets" / "mark.png")
    shutil.copy(SITE / "assets" / "favicon.png", out / "assets" / "favicon.png")
    shutil.copytree(SITE / "images" / "pedal", out / "images" / "pedal")
    (out / "images" / "studio").mkdir(parents=True)
    for p in (ROOT / "docs" / "images").glob("studio_*.png"):
        shutil.copy(p, out / "images" / "studio" / p.name)
    (out / ".nojekyll").write_text("")

    render = {"home": page_home, "features": page_features, "download": page_download, "changes": page_changes}
    urls = []
    for l in LANGS:
        for p in PAGES:
            ctx = Ctx(l, langs[l], p, data)
            d = out / ("" if l == LANGS[0] else l) / langs[l]["slugs"][p]
            d.mkdir(parents=True, exist_ok=True)
            (d / "index.html").write_text(render[p](ctx), encoding="utf-8")
            urls.append(ctx.abs_url(p))
            if p == "changes":
                (d / "feed.xml").write_text(feed(ctx), encoding="utf-8")
    ctx = Ctx(LANGS[0], langs[LANGS[0]], "home", data)
    (out / "404.html").write_text(page_404(data), encoding="utf-8")
    (out / "sitemap.xml").write_text(
        '<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n' +
        "".join(f"<url><loc>{u}</loc></url>\n" for u in urls) + "</urlset>\n", encoding="utf-8")
    (out / "robots.txt").write_text(f"User-agent: *\nAllow: /\nSitemap: {SITE_URL}sitemap.xml\n")
    return check(out)


def page_404(data):
    """GitHub Pages serves it at any depth: absolute links to the site's root"""
    en, pt = data["langs"]["en"], data["langs"]["pt-br"]
    return f"""<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>waveod</title><link rel="stylesheet" href="/waveod/assets/site.css"></head>
<body><main class="wrap page lost"><h1 class="mono">404</h1>
<p class="lead"><a href="/waveod/">{html.escape(en['nav']['home'])}</a> · <a href="/waveod/pt-br/" lang="pt-BR">{html.escape(pt['nav']['home'])}</a></p>
</main></body></html>
"""


def check(out):
    """links inside the site that lead nowhere, and the repository's deny list; True when clean"""
    bad = []
    for page in out.rglob("*.html"):
        if page.name == "404.html":
            continue
        text = page.read_text(encoding="utf-8")
        for ref in re.findall(r'(?:href|src)="([^"]+)"', text):
            if re.match(r"[a-z]+:", ref) or ref.startswith(("#", "/")):
                continue
            target = (page.parent / ref.split("#")[0]).resolve()
            if target.is_dir():
                target = target / "index.html"
            if not target.exists():
                bad.append(f"{page.relative_to(out)}: {ref}")
    guard = ROOT / ".git" / "hooks" / "deny_scan.py"
    if guard.exists():
        spec = importlib.util.spec_from_file_location("deny_scan", guard)
        mod = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mod)
        for f in out.rglob("*"):
            if f.suffix in (".html", ".xml", ".css", ".js", ".txt") and f.parent.name != "fonts":   # not the OFL texts
                mod.scan_text(str(f.relative_to(out)), f.read_text(encoding="utf-8", errors="replace"), bad)
    for b in bad:
        print(b, file=sys.stderr)
    return not bad


def serve(out, port):
    """GitHub Pages puts a project site under /waveod/: the same here, so the 404 page's links work too"""
    parent = out.parent / "_serve"
    if parent.exists():
        shutil.rmtree(parent)
    parent.mkdir()
    shutil.copytree(out, parent / "waveod")
    handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=str(parent))
    print(f"http://localhost:{port}/waveod/")
    http.server.ThreadingHTTPServer(("127.0.0.1", port), handler).serve_forever()


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--out", type=Path, default=ROOT / "out" / "site")
    ap.add_argument("--serve", nargs="?", type=int, const=8000, metavar="PORT")
    a = ap.parse_args()
    ok = build(a.out)
    print(f"{a.out} {'ok' if ok else 'FAILED'} ({datetime.now(timezone.utc):%H:%M:%S} UTC)")
    if not ok:
        return 1
    if a.serve:
        serve(a.out, a.serve)
    return 0


if __name__ == "__main__":
    sys.exit(main())
