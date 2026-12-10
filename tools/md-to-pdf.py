#!/usr/bin/env python3
# Copyright 2026 BeatBax FM-1 Contributors
# SPDX-License-Identifier: Apache-2.0
"""
tools/md-to-pdf.py

Render a Markdown document in `docs/` to a print-ready PDF (the user guides:
`docs/beatbax-fm-guide.md` and `docs/beatbax-fm1-tutorial.md`).

No third-party Python packages: the Markdown subset the guides use (headings,
paragraphs, fenced code, tables, lists, blockquotes, rules, images, links,
inline code/bold/italic) is converted to one styled HTML file, and a headless
Chromium-family browser (Microsoft Edge or Google Chrome) prints it to PDF.
Screenshots are embedded as data URIs, so the temporary HTML needs no file
access and the PDF is self-contained.

Usage (from the repository root):
    python tools/md-to-pdf.py docs/beatbax-fm1-tutorial.md docs/beatbax-fm1-tutorial.pdf --break-h2

`make docs-pdf` runs it for both guides. Override the browser with
`--browser PATH` or the `MD2PDF_BROWSER` environment variable.
"""

import argparse
import base64
import html
import os
import re
import shutil
import subprocess
import sys
import tempfile

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

# --------------------------------------------------------------------------
# Markdown -> HTML (the subset the guides use)
# --------------------------------------------------------------------------

CODE_SPAN_RE = re.compile(r"(`+)(.+?)\1")
IMG_RE = re.compile(r"!\[([^\]]*)\]\(([^)\s]+)(?:\s+\"([^\"]*)\")?\)")
LINK_RE = re.compile(r"\[([^\]]+)\]\(([^)\s]+)(?:\s+\"([^\"]*)\")?\)")
BOLD_RE = re.compile(r"\*\*(.+?)\*\*")
ITALIC_RE = re.compile(r"(?<![\w*])\*(?!\s)([^*]+?)(?<!\s)\*(?![\w*])")
HEADING_RE = re.compile(r"^(#{1,6})\s+(.*?)\s*#*\s*$")
FENCE_RE = re.compile(r"^\s*(```+|~~~+)\s*([\w+-]*)\s*$")
UL_RE = re.compile(r"^(\s*)([-*+])\s+(.*)$")
OL_RE = re.compile(r"^(\s*)(\d+)[.)]\s+(.*)$")
HR_RE = re.compile(r"^\s*([-*_])(?:\s*\1){2,}\s*$")
TABLE_DELIM_RE = re.compile(r"^\s*\|?(\s*:?-{2,}:?\s*\|)+\s*:?-{2,}:?\s*\|?\s*$")
BLOCKQUOTE_RE = re.compile(r"^\s*>\s?(.*)$")


def inline(text, image_resolver=None):
    """Render inline Markdown: code spans, images, links, bold, italic.

    Code spans are stashed first so `**bold with `code` inside**` still pairs,
    then the rest is escaped and the inline spans are expanded.
    """
    stashed = []

    def _stash(m):
        stashed.append("<code>%s</code>" % html.escape(m.group(2).strip(), quote=False))
        return "\x00%d\x00" % (len(stashed) - 1)

    s = html.escape(CODE_SPAN_RE.sub(_stash, text), quote=False)

    def _img(m):
        alt, src, title = m.group(1), html.unescape(m.group(2)), m.group(3)
        if image_resolver is not None:
            src = image_resolver(src)
        attrs = ' src="%s" alt="%s"' % (html.escape(src, quote=True),
                                         html.escape(alt, quote=True))
        if title:
            attrs += ' title="%s"' % html.escape(title, quote=True)
        return "<img%s>" % attrs

    def _link(m):
        label, href, title = m.group(1), m.group(2), m.group(3)
        attrs = ' href="%s"' % html.escape(href, quote=True)
        if title:
            attrs += ' title="%s"' % html.escape(title, quote=True)
        return "<a%s>%s</a>" % (attrs, label)

    s = IMG_RE.sub(_img, s)
    s = LINK_RE.sub(_link, s)
    s = BOLD_RE.sub(r"<strong>\1</strong>", s)
    s = ITALIC_RE.sub(r"<em>\1</em>", s)
    return re.sub(r"\x00(\d+)\x00", lambda m: stashed[int(m.group(1))], s)


def split_table_row(row):
    """Split a table row on `|`, keeping pipes inside `code spans` intact."""
    spans = []

    def _stash(m):
        spans.append(m.group(0))
        return "\x00%d\x00" % (len(spans) - 1)

    protected = CODE_SPAN_RE.sub(_stash, row)
    cells = protected.strip().split("|")
    if cells and not cells[0].strip():
        cells = cells[1:]
    if cells and not cells[-1].strip():
        cells = cells[:-1]
    return [re.sub(r"\x00(\d+)\x00", lambda m: spans[int(m.group(1))], c).strip() for c in cells]


def table_alignments(delim_row):
    align = []
    for cell in split_table_row(delim_row):
        cell = cell.strip()
        if cell.startswith(":") and cell.endswith(":"):
            align.append("center")
        elif cell.endswith(":"):
            align.append("right")
        else:
            align.append("left")
    return align


def slug(text):
    s = re.sub(r"<[^>]+>", "", text)
    s = re.sub(r"[^\w\s-]", "", s.lower())
    return re.sub(r"[\s_]+", "-", s).strip("-")


def render_blocks(lines, image_resolver=None, break_h2=False):
    """Render a list of Markdown lines to HTML blocks."""
    out = []
    i = 0
    n = len(lines)
    list_stack = []   # [(indent, tag)]

    def close_lists(to_indent=-1):
        while list_stack and list_stack[-1][0] > to_indent:
            out.append("</%s>" % list_stack.pop()[1])

    while i < n:
        line = lines[i]
        stripped = line.strip()

        # fenced code
        fence = FENCE_RE.match(line)
        if fence:
            marker, lang = fence.group(1), fence.group(2)
            close_lists()
            body = []
            i += 1
            while i < n and not lines[i].strip().startswith(marker[:3]):
                body.append(lines[i])
                i += 1
            i += 1  # closing fence
            cls = ' class="language-%s"' % html.escape(lang, quote=True) if lang else ""
            out.append("<pre><code%s>%s</code></pre>"
                       % (cls, html.escape("\n".join(body), quote=False)))
            continue

        # blank line
        if not stripped:
            close_lists()
            i += 1
            continue

        # horizontal rule
        if HR_RE.match(line):
            close_lists()
            out.append("<hr>")
            i += 1
            continue

        # heading
        h = HEADING_RE.match(line)
        if h:
            close_lists()
            level = len(h.group(1))
            text = inline(h.group(2), image_resolver)
            cls = ' class="lesson"' if (break_h2 and level == 2) else ""
            out.append('<h%d id="%s"%s>%s</h%d>' % (level, slug(text), cls, text, level))
            i += 1
            continue

        # table
        if "|" in line and i + 1 < n and TABLE_DELIM_RE.match(lines[i + 1]):
            close_lists()
            header = split_table_row(line)
            aligns = table_alignments(lines[i + 1])
            i += 2
            rows = []
            while i < n and lines[i].strip() and "|" in lines[i]:
                rows.append(split_table_row(lines[i]))
                i += 1
            out.append("<table><thead><tr>")
            for idx, cell in enumerate(header):
                style = ' style="text-align:%s"' % aligns[idx] if idx < len(aligns) else ""
                out.append("<th%s>%s</th>" % (style, inline(cell, image_resolver)))
            out.append("</tr></thead><tbody>")
            for row in rows:
                out.append("<tr>")
                for idx, cell in enumerate(row):
                    style = ' style="text-align:%s"' % aligns[idx] if idx < len(aligns) else ""
                    out.append("<td%s>%s</td>" % (style, inline(cell, image_resolver)))
                out.append("</tr>")
            out.append("</tbody></table>")
            continue

        # blockquote
        if BLOCKQUOTE_RE.match(line):
            close_lists()
            body = []
            while i < n and BLOCKQUOTE_RE.match(lines[i]):
                body.append(BLOCKQUOTE_RE.match(lines[i]).group(1))
                i += 1
            out.append("<blockquote>%s</blockquote>"
                       % render_blocks(body, image_resolver, break_h2))
            continue

        # list item
        item = UL_RE.match(line) or OL_RE.match(line)
        if item:
            indent = len(item.group(1).expandtabs(2))
            tag = "ul" if item.group(2) in "-*+" else "ol"
            text = item.group(3)
            i += 1
            # Wrapped text belongs to the same item: absorb following lines until
            # the next blank line or the next block starts.
            while i < n:
                nxt = lines[i]
                if (not nxt.strip() or HEADING_RE.match(nxt) or FENCE_RE.match(nxt)
                        or HR_RE.match(nxt) or BLOCKQUOTE_RE.match(nxt)
                        or UL_RE.match(nxt) or OL_RE.match(nxt)):
                    break
                if "|" in nxt and i + 1 < n and TABLE_DELIM_RE.match(lines[i + 1]):
                    break
                text += " " + nxt.strip()
                i += 1
            if not list_stack or indent > list_stack[-1][0]:
                list_stack.append((indent, tag))
                out.append("<%s>" % tag)
            elif indent < list_stack[-1][0]:
                close_lists(indent)
                if not list_stack or list_stack[-1][1] != tag:
                    list_stack.append((indent, tag))
                    out.append("<%s>" % tag)
            out.append("<li>%s</li>" % inline(text, image_resolver))
            continue

        # paragraph: a run of lines that starts no other block
        close_lists()
        para = [stripped]
        i += 1
        while i < n:
            nxt = lines[i]
            if (not nxt.strip() or HEADING_RE.match(nxt) or FENCE_RE.match(nxt)
                    or UL_RE.match(nxt) or OL_RE.match(nxt) or HR_RE.match(nxt)
                    or BLOCKQUOTE_RE.match(nxt)):
                break
            if "|" in nxt and i + 1 < n and TABLE_DELIM_RE.match(lines[i + 1]):
                break
            para.append(nxt.strip())
            i += 1
        out.append("<p>%s</p>" % inline(" ".join(para), image_resolver))

    close_lists()
    return "\n".join(out)


# --------------------------------------------------------------------------
# Page style
# --------------------------------------------------------------------------

CSS = """
@page { size: A4; margin: 17mm 15mm 17mm 15mm; }
* { box-sizing: border-box; }
html, body { max-width: 100%; }
body {
  font-family: "Segoe UI", "Helvetica Neue", Helvetica, Arial, "DejaVu Sans", sans-serif;
  font-size: 10.5pt; line-height: 1.45; color: #14181f; margin: 0;
  -webkit-print-color-adjust: exact; print-color-adjust: exact;
  overflow-wrap: break-word;
}
h1 {
  font-size: 21pt; line-height: 1.2; margin: 0 0 4mm; color: #0b1a2e;
  border-bottom: 2.5pt solid #2f7cd6; padding-bottom: 3mm;
}
h2 { font-size: 15pt; margin: 8mm 0 3mm; color: #1f4e8c; }
h2.lesson { break-before: page; page-break-before: always; margin-top: 0; }
h3 { font-size: 12pt; margin: 6mm 0 2mm; color: #24344d; }
h4 { font-size: 10.5pt; margin: 4mm 0 1.5mm; color: #24344d; }
p { margin: 0 0 2.5mm; }
ul, ol { margin: 0 0 3mm; padding-left: 6mm; }
li { margin: 0 0 1mm; }
code {
  font-family: "Cascadia Mono", Consolas, "DejaVu Sans Mono", "Courier New", monospace;
  font-size: 8.8pt; background: #eef2f8; border-radius: 2px; padding: 0.3mm 1mm;
}
pre {
  background: #f5f7fb; border-left: 3pt solid #2f7cd6; border-radius: 2px;
  padding: 2.5mm 3mm; margin: 0 0 3mm; white-space: pre-wrap; word-wrap: break-word;
  break-inside: avoid; page-break-inside: avoid;
}
pre code { background: none; padding: 0; font-size: 8.4pt; line-height: 1.35; }
table {
  width: 100%; max-width: 100%; border-collapse: collapse; margin: 0 0 3.5mm;
  font-size: 8.6pt; break-inside: auto;
}
th, td {
  border: 0.4pt solid #cfd8e3; padding: 1.3mm 1.8mm; vertical-align: top;
  overflow-wrap: anywhere; word-break: break-word;
}
th { background: #e9eff8; color: #16233a; text-align: left; }
tr { break-inside: avoid; page-break-inside: avoid; }
thead { display: table-header-group; }
img {
  display: block; max-width: 88mm; width: auto; height: auto;
  margin: 3mm auto 1.5mm; border: 0.5pt solid #cfd8e3; border-radius: 3px;
  break-inside: avoid; page-break-inside: avoid;
}
blockquote {
  margin: 0 0 3mm; padding: 2mm 3mm; background: #fffaf0;
  border-left: 3pt solid #e0a24e; border-radius: 2px;
}
blockquote p:last-child { margin-bottom: 0; }
hr { border: none; border-top: 0.5pt solid #cfd8e3; margin: 5mm 0; }
a { color: #1f4e8c; text-decoration: none; }
strong { color: #0b1a2e; }
"""

HTML_TEMPLATE = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>{title}</title>
<style>{css}</style>
</head>
<body>
{body}
</body>
</html>
"""

# --------------------------------------------------------------------------
# Images and the browser
# --------------------------------------------------------------------------

def image_resolver_for(markdown_path):
    """Return a resolver that inlines local images as base64 data URIs."""
    base_dir = os.path.dirname(os.path.abspath(markdown_path))

    def resolve(src):
        if re.match(r"^[a-z]+:", src, re.IGNORECASE):
            return src  # http:, https:, data: ... left alone
        path = os.path.normpath(os.path.join(base_dir, src))
        if not os.path.isfile(path):
            print("warning: image not found: %s" % src, file=sys.stderr)
            return src
        ext = os.path.splitext(path)[1].lower().lstrip(".") or "png"
        mime = {"jpg": "jpeg", "svg": "svg+xml"}.get(ext, ext)
        with open(path, "rb") as fh:
            data = base64.b64encode(fh.read()).decode("ascii")
        return "data:image/%s;base64,%s" % (mime, data)

    return resolve


WINDOWS_BROWSERS = [
    r"%ProgramFiles%\Microsoft\Edge\Application\msedge.exe",
    r"%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe",
    r"%ProgramFiles%\Google\Chrome\Application\chrome.exe",
    r"%ProgramFiles(x86)%\Google\Chrome\Application\chrome.exe",
    r"%LocalAppData%\Google\Chrome\Application\chrome.exe",
    r"%LocalAppData%\Chromium\Application\chrome.exe",
]

UNIX_BROWSERS = [
    "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
    "/Applications/Microsoft Edge.app/Contents/MacOS/Microsoft Edge",
    "/Applications/Chromium.app/Contents/MacOS/Chromium",
]

PATH_BROWSERS = [
    "msedge", "microsoft-edge", "microsoft-edge-stable",
    "google-chrome", "google-chrome-stable", "chrome", "chromium", "chromium-browser",
]


def find_browser(explicit=None):
    """Locate a Chromium-family browser: explicit path, env var, install dirs, PATH."""
    for candidate in (explicit, os.environ.get("MD2PDF_BROWSER")):
        if candidate:
            if os.path.isfile(candidate):
                return candidate
            print("error: browser not found: %s" % candidate, file=sys.stderr)
            return None

    candidates = []
    if os.name == "nt":
        for pattern in WINDOWS_BROWSERS:
            expanded = os.path.expandvars(pattern)
            if "%" not in expanded:
                candidates.append(expanded)
    else:
        candidates.extend(UNIX_BROWSERS)
    for name in PATH_BROWSERS:
        found = shutil.which(name)
        if found:
            candidates.append(found)
        if os.name == "nt":
            found = shutil.which(name + ".exe")
            if found:
                candidates.append(found)

    for path in candidates:
        if os.path.isfile(path):
            return path
    return None


def print_to_pdf(browser, html_path, pdf_path):
    """Print the HTML file to PDF; retry with the legacy headless switch once."""
    html_uri = "file:///" + os.path.abspath(html_path).replace("\\", "/")
    common = ["--disable-gpu", "--no-pdf-header-footer", "--print-to-pdf-no-header",
              "--virtual-time-budget=10000",
              "--print-to-pdf=" + os.path.abspath(pdf_path), html_uri]
    attempts = [
        [browser, "--headless=new"] + common,
        [browser, "--headless"] + common,
    ]
    last_error = ""
    for cmd in attempts:
        if os.path.exists(pdf_path):
            os.remove(pdf_path)
        try:
            res = subprocess.run(cmd, capture_output=True, text=True,
                                 encoding="utf-8", errors="replace", timeout=180)
        except (OSError, subprocess.TimeoutExpired) as exc:
            last_error = str(exc)
            continue
        if os.path.exists(pdf_path) and os.path.getsize(pdf_path) > 0:
            return True
        last_error = (res.stderr or res.stdout or "").strip() or "no PDF written"
    print("error: could not print %s to PDF: %s" % (html_path, last_error), file=sys.stderr)
    return False


# --------------------------------------------------------------------------
# Main
# --------------------------------------------------------------------------

def convert(markdown_path, pdf_path, browser, break_h2=False, keep_html=False):
    """Render `markdown_path` to `pdf_path`. Returns True on success."""
    with open(markdown_path, "r", encoding="utf-8") as fh:
        text = fh.read()

    title = os.path.splitext(os.path.basename(markdown_path))[0]
    for line in text.splitlines():
        m = HEADING_RE.match(line)
        if m and len(m.group(1)) == 1:
            title = re.sub(r"<[^>]+>", "", inline(m.group(2)))
            break

    body = render_blocks(text.splitlines(), image_resolver_for(markdown_path), break_h2)
    doc = HTML_TEMPLATE.format(title=html.escape(title), css=CSS, body=body)

    out_dir = os.path.dirname(os.path.abspath(pdf_path)) or "."
    os.makedirs(out_dir, exist_ok=True)

    if keep_html:
        html_path = os.path.splitext(os.path.abspath(pdf_path))[0] + ".html"
        with open(html_path, "w", encoding="utf-8") as fh:
            fh.write(doc)
        return print_to_pdf(browser, html_path, pdf_path)

    with tempfile.TemporaryDirectory(prefix="md2pdf-") as tmp:
        html_path = os.path.join(tmp, "doc.html")
        with open(html_path, "w", encoding="utf-8") as fh:
            fh.write(doc)
        return print_to_pdf(browser, html_path, pdf_path)


def main(argv):
    parser = argparse.ArgumentParser(
        description="Render a Markdown file to PDF with a headless Edge/Chrome.")
    parser.add_argument("markdown", help="input .md file")
    parser.add_argument("pdf", help="output .pdf file")
    parser.add_argument("--browser", help="path to msedge/chrome/chromium")
    parser.add_argument("--break-h2", action="store_true",
                        help="start a new page at every level-2 heading (one lesson per page)")
    parser.add_argument("--keep-html", action="store_true",
                        help="keep the intermediate HTML next to the PDF (debugging)")
    args = parser.parse_args(argv)

    if not os.path.isfile(args.markdown):
        print("error: no such file: %s" % args.markdown, file=sys.stderr)
        return 2
    browser = find_browser(args.browser)
    if not browser:
        print("error: no Chromium-family browser found (Microsoft Edge or Google Chrome).\n"
              "       Set --browser PATH or MD2PDF_BROWSER to the executable.",
              file=sys.stderr)
        return 2

    print("md-to-pdf: %s -> %s (%s)" % (args.markdown, args.pdf, os.path.basename(browser)))
    if not convert(args.markdown, args.pdf, browser, args.break_h2, args.keep_html):
        return 1
    print("md-to-pdf: wrote %s (%d bytes)" % (args.pdf, os.path.getsize(args.pdf)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

