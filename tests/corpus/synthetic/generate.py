#!/usr/bin/env python3
"""Generate the small synthetic EPUB corpus used by the text tests.

The generated files are committed so the C++ tests do not need Python.
Run this script from the repository root to regenerate them:

    python3 tests/corpus/synthetic/generate.py
"""

from __future__ import annotations

import base64
import pathlib
import zipfile

ROOT = pathlib.Path(__file__).resolve().parent
FIXED_TIME = (1980, 1, 1, 0, 0, 0)

CONTAINER = """<?xml version="1.0"?>
<container xmlns="urn:oasis:names:tc:opendocument:xmlns:container" version="1.0">
  <rootfiles>
    <rootfile full-path="content.opf" media-type="application/oebps-package+xml"/>
  </rootfiles>
</container>
"""

OPF = """<?xml version="1.0" encoding="utf-8"?>
<package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="id">
  <metadata xmlns:dc="http://purl.org/dc/elements/1.1/">
    <dc:title>{title}</dc:title>
    <dc:language>en</dc:language>
    <dc:identifier id="id">{identifier}</dc:identifier>
{metadata_extra}
  </metadata>
  <manifest>
{manifest}
  </manifest>
  <spine>
{spine}
  </spine>
</package>
"""

PNG = base64.b64decode(
    "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8BQDwAFgwJ/lK3f"
    "AAAAAElFTkSuQmCC"
)


def write_epub(
    name: str,
    title: str,
    identifier: str,
    files: dict[str, bytes],
    spine: list[str],
    metadata_extra: str = "",
) -> None:
    items = []
    for path in files:
        if path.endswith(".xhtml"):
            media_type = "application/xhtml+xml"
            item_id = pathlib.Path(path).stem
            items.append(f'    <item id="{item_id}" href="{path}" media-type="{media_type}"/>')
        elif path.endswith(".png"):
            items.append(f'    <item id="{pathlib.Path(path).stem}" href="{path}" media-type="image/png"/>')
        elif path.endswith(".css"):
            items.append(f'    <item id="{pathlib.Path(path).stem}" href="{path}" media-type="text/css"/>')
    itemrefs = "\n".join(f'    <itemref idref="{pathlib.Path(path).stem}"/>' for path in spine)
    opf = OPF.format(
        title=title,
        identifier=identifier,
        metadata_extra=metadata_extra,
        manifest="\n".join(items),
        spine=itemrefs,
    ).encode("utf-8")

    with zipfile.ZipFile(ROOT / name, "w", zipfile.ZIP_DEFLATED) as archive:
        def add(path: str, data: bytes) -> None:
            info = zipfile.ZipInfo(path, FIXED_TIME)
            info.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(info, data)

        add("mimetype", b"application/epub+zip")
        add("META-INF/container.xml", CONTAINER.encode("utf-8"))
        add("content.opf", opf)
        for path, data in files.items():
            add(path, data)


def make_semantics() -> None:
    ch1 = """<?xml version="1.0" encoding="utf-8"?>
<html xmlns="http://www.w3.org/1999/xhtml" xmlns:epub="http://www.idpf.org/2007/ops">
<head><title>Semantics</title></head>
<body>
<h1>Semantics</h1>
<p>See <a epub:type="noteref" href="notes.xhtml#fn1">1</a> and
<a epub:type="noteref" href="#fn2">2</a>.</p>
<aside epub:type="footnote" id="fn2"><p>Local note.</p></aside>
<dl><dt>Term</dt><dd>Definition</dd></dl>
<table><caption>Complex</caption>
<tr><th rowspan="2">A</th><th>B</th></tr>
<tr><td>C</td></tr>
</table>
<figure><img src="images/pic.png" alt="Pic"/><figcaption>Figure caption.</figcaption></figure>
<p><ruby>漢<rt>kan</rt></ruby> and H<sub>2</sub>O and x<sup>2</sup>.</p>
</body></html>
""".encode("utf-8")
    ch2 = """<?xml version="1.0" encoding="utf-8"?>
<html xmlns="http://www.w3.org/1999/xhtml">
<head><title>Math and SVG</title></head>
<body>
<p>Inline <math><mi>x</mi><mo>+</mo><mn>1</mn></math>.</p>
<svg xmlns="http://www.w3.org/2000/svg"><text x="0" y="10">Vector label</text></svg>
</body></html>
""".encode("utf-8")
    notes = """<?xml version="1.0" encoding="utf-8"?>
<html xmlns="http://www.w3.org/1999/xhtml" xmlns:epub="http://www.idpf.org/2007/ops">
<head><title>Notes</title></head>
<body><aside epub:type="footnote" id="fn1"><p>Remote note.</p></aside></body>
</html>
""".encode("utf-8")
    write_epub(
        "semantics.epub",
        "Semantics",
        "synthetic-semantics",
        {"ch1.xhtml": ch1, "ch2.xhtml": ch2, "notes.xhtml": notes, "images/pic.png": PNG},
        ["ch1.xhtml", "ch2.xhtml", "notes.xhtml"],
    )


def make_encoding() -> None:
    ch1 = """<?xml version="1.0" encoding="windows-1252"?>
<html xmlns="http://www.w3.org/1999/xhtml">
<head><meta charset="windows-1252"/><title>Encoding</title></head>
<body><p>caf\xe9 \u2014 na\xefve</p></body></html>
""".encode("cp1252")
    write_epub("encoding.epub", "Encoding", "synthetic-encoding", {"ch1.xhtml": ch1}, ["ch1.xhtml"])


def make_malformed() -> None:
    ch1 = b"""<html><body><p>Before <b>bold<p>After</body></html>"""
    write_epub("malformed.epub", "Malformed", "synthetic-malformed", {"ch1.xhtml": ch1}, ["ch1.xhtml"])


def make_styles() -> None:
    """CSS fidelity: order, media queries, imports, shorthands and var()."""
    base = """@import url("print.css") print;
:root { --weight: var(--base-weight); --base-weight: 700; }
p.caps { text-transform: capitalize; }
.var-use { font-weight: var(--weight); }
.var-fallback { font-weight: var(--missing, 300); }
.hidden { visibility: hidden; }
.reveal { visibility: visible; }
.strike { text-decoration: line-through; }
.super { vertical-align: super; }
.sub { vertical-align: sub; }
@supports not (display: grid) { .fallback { font-weight: 700; } }
""".encode("utf-8")
    theme = """@import url("base.css");
@media print { .screen-only { font-weight: 700; } }
@media not print { .screen-only { font-style: italic; } }
ul.plain { list-style: none; }
p.shorthand { font: italic bold 16px serif; }
p.preline { white-space: pre-line; }
""".encode("utf-8")
    print_only = ".screen-only { text-transform: uppercase; }\n".encode("utf-8")
    ch1 = """<?xml version="1.0" encoding="utf-8"?>
<html xmlns="http://www.w3.org/1999/xhtml">
<head><title>Styles</title>
<style>p { text-transform: none; }</style>
<link rel="stylesheet" href="styles/theme.css"/>
<style media="print">p { text-transform: uppercase; }</style>
</head>
<body>
<h1>Styles</h1>
<p class="screen-only">Media query text.</p>
<p class="caps">don't stop-me</p>
<div class="hidden">secret <span class="reveal">shown</span> later</div>
<p class="strike">Struck text.</p>
<p>H<span class="super">2</span>O and x<span class="sub">2</span>.</p>
<p class="fallback">No supports.</p>
<p class="var-use">Custom property weight.</p>
<p class="var-fallback">Fallback weight.</p>
<p class="shorthand">Font shorthand.</p>
<p class="preline">Line one   with spaces
line two</p>
<ul class="plain"><li>Plain item</li></ul>
</body></html>
""".encode("utf-8")
    write_epub(
        "styles.epub",
        "Styles",
        "synthetic-styles",
        {
            "ch1.xhtml": ch1,
            "styles/base.css": base,
            "styles/theme.css": theme,
            "styles/print.css": print_only,
        },
        ["ch1.xhtml"],
    )


def make_paths() -> None:
    """Manifest hrefs that try to escape the archive root."""
    opf = OPF.format(
        title="Paths",
        identifier="synthetic-paths",
        metadata_extra="",
        manifest='    <item id="escape" href="../../escape.xhtml" media-type="application/xhtml+xml"/>',
        spine='    <itemref idref="escape"/>',
    ).encode("utf-8")
    with zipfile.ZipFile(ROOT / "paths.epub", "w", zipfile.ZIP_DEFLATED) as archive:
        def add(path: str, data: bytes) -> None:
            info = zipfile.ZipInfo(path, FIXED_TIME)
            info.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(info, data)

        add("mimetype", b"application/epub+zip")
        add("META-INF/container.xml", CONTAINER.encode("utf-8"))
        add("content.opf", opf)
        add("escape.xhtml", b"<html><body><p>Escaped.</p></body></html>")


def make_layout() -> None:
    """Fixed-layout pages: title page, prose, list, table and index columns."""
    page1 = """<?xml version="1.0" encoding="utf-8"?>
<html xmlns="http://www.w3.org/1999/xhtml">
<head><title>Layout</title></head>
<body style="margin:0;width:818px;height:1065px">
<div style="position:relative;width:818px;height:1065px">
<div><img src="images/page.png" width="818" height="1065"/></div>
<div style="position:absolute;left:100px;bottom:800px;font-size:64px;font-family:FranklinGothicURW-Hea_is">Learning Teaching</div>
<div style="position:absolute;left:100px;bottom:700px;font-size:37px">The Essential Guide to English</div>
<div style="position:absolute;left:100px;bottom:660px;font-size:37px">Language Teaching</div>
<div style="position:absolute;left:100px;bottom:560px;font-size:28px;font-family:FranklinGothicURW-Dem_ir">Third Edition</div>
<div style="position:absolute;left:100px;bottom:500px;font-size:31px;font-family:FranklinGothicURW-Hea_is">Jim Scrivener</div>
</div>
</body></html>
""".encode("utf-8")

    page2 = """<?xml version="1.0" encoding="utf-8"?>
<html xmlns="http://www.w3.org/1999/xhtml">
<head><title>Layout</title></head>
<body style="margin:0;width:818px;height:1065px">
<div style="position:relative;width:818px;height:1065px">
<div><img src="images/page.png" width="818" height="1065"/></div>
<div style="position:absolute;left:100px;bottom:1030px;font-size:14px">Chapter 1 Starting out</div>
<div style="position:absolute;left:700px;bottom:37px;font-size:14px">9</div>
<div style="position:absolute;left:100px;bottom:950px;font-size:31px;font-family:FranklinGothicURW-Hea_is">Chapter 1 Starting out</div>
<div style="position:absolute;left:100px;bottom:900px;font-size:16px">This is the first paragraph of the fixed layout page.</div>
<div style="position:absolute;left:100px;bottom:882px;font-size:16px">It is wrapped over several visual lines that should reflow</div>
<div style="position:absolute;left:100px;bottom:864px;font-size:16px">into one logical paragraph.</div>
<div style="position:absolute;left:80px;bottom:800px;font-size:19px;font-weight:700">1</div>
<div style="position:absolute;left:100px;bottom:800px;font-size:19px;font-weight:700">Section one</div>
<div style="position:absolute;left:100px;bottom:770px;font-size:17px;font-family:FranklinGothicURW-Dem_ir">Task 1.1 Details</div>
<div style="position:absolute;left:100px;bottom:720px;font-size:16px">• First item</div>
<div style="position:absolute;left:117px;bottom:702px;font-size:16px">continued</div>
<div style="position:absolute;left:100px;bottom:684px;font-size:16px">• Second item</div>
<div style="position:absolute;left:100px;bottom:640px;font-size:16px">A second paragraph follows the list and should start a new block.</div>
</div>
</body></html>
""".encode("utf-8")

    page3 = """<?xml version="1.0" encoding="utf-8"?>
<html xmlns="http://www.w3.org/1999/xhtml">
<head><title>Layout</title></head>
<body style="margin:0;width:818px;height:1065px">
<div style="position:relative;width:818px;height:1065px">
<div><img src="images/page.png" width="818" height="1065"/></div>
<div style="position:absolute;left:100px;bottom:1030px;font-size:14px">Chapter 1 Starting out</div>
<div style="position:absolute;left:700px;bottom:37px;font-size:14px">10</div>
<div style="position:absolute;left:100px;bottom:800px;font-size:13px;font-weight:700">Name</div>
<div style="position:absolute;left:300px;bottom:800px;font-size:13px;font-weight:700">Count</div>
<div style="position:absolute;left:500px;bottom:800px;font-size:13px;font-weight:700">Price</div>
<div style="position:absolute;left:100px;bottom:780px;font-size:13px">Alpha</div>
<div style="position:absolute;left:300px;bottom:780px;font-size:13px">1</div>
<div style="position:absolute;left:500px;bottom:780px;font-size:13px">2.00</div>
<div style="position:absolute;left:100px;bottom:760px;font-size:13px">Beta</div>
<div style="position:absolute;left:300px;bottom:760px;font-size:13px">3</div>
<div style="position:absolute;left:500px;bottom:760px;font-size:13px">4.00</div>
<div style="position:absolute;left:100px;bottom:740px;font-size:13px">Gamma</div>
<div style="position:absolute;left:300px;bottom:740px;font-size:13px">5</div>
<div style="position:absolute;left:500px;bottom:740px;font-size:13px">6.00</div>
<div style="position:absolute;left:100px;bottom:720px;font-size:13px">Delta</div>
<div style="position:absolute;left:300px;bottom:720px;font-size:13px">7</div>
<div style="position:absolute;left:500px;bottom:720px;font-size:13px">8.00</div>
</div>
</body></html>
""".encode("utf-8")

    left_entries = [
        "alpha, 1",
        "beta, 2",
        "gamma, 3",
        "delta, 4",
        "epsilon, 5",
        "zeta, 6",
        "eta, 7",
        "theta, 8",
    ]
    right_entries = [
        "iota, 9",
        "kappa, 10",
        "lambda, 11",
        "mu, 12",
        "nu, 13",
        "xi, 14",
        "omicron, 15",
        "pi, 16",
    ]
    page4 = ("""<?xml version="1.0" encoding="utf-8"?>
<html xmlns="http://www.w3.org/1999/xhtml">
<head><title>Layout</title></head>
<body style="margin:0;width:818px;height:1065px">
<div style="position:relative;width:818px;height:1065px">
<div><img src="images/page.png" width="818" height="1065"/></div>
<div style="position:absolute;left:700px;bottom:37px;font-size:14px">11</div>
""" + "".join(
        f'<div style="position:absolute;left:80px;bottom:{900 - i * 20}px;font-size:13px">{entry}</div>\n'
        for i, entry in enumerate(left_entries)
    ) + "".join(
        f'<div style="position:absolute;left:400px;bottom:{890 - i * 20}px;font-size:13px">{entry}</div>\n'
        for i, entry in enumerate(right_entries)
    ) + """</div>
</body></html>
""").encode("utf-8")

    write_epub(
        "layout.epub",
        "Layout",
        "synthetic-layout",
        {
            "page1.xhtml": page1,
            "page2.xhtml": page2,
            "page3.xhtml": page3,
            "page4.xhtml": page4,
            "images/page.png": PNG,
        },
        ["page1.xhtml", "page2.xhtml", "page3.xhtml", "page4.xhtml"],
        '<meta property="rendition:layout">pre-paginated</meta>',
    )


def make_formatting() -> None:
    """Reflowable formatting rules: spacers, margins, lists, quotes, tables."""
    css = """.spacer { margin: 3em 0; }
blockquote p { margin: 1em 0; }
"""
    ch1 = """<?xml version="1.0" encoding="utf-8"?>
<html xmlns="http://www.w3.org/1999/xhtml">
<head><title>Formatting</title><link rel="stylesheet" href="style.css"/></head>
<body>
<h1>Formatting</h1>
<p><br/></p>
<p class="spacer"><br/><br/></p>
<h2>Subtitle</h2>
<p>First paragraph with a <a href="https://example.com">link</a> and <em>emphasis</em>.</p>
<p><br/></p>
<ul>
<li><p>one</p><p>two</p></li>
<li>three</li>
</ul>
<blockquote><p>Quoted one.</p><p>Quoted two.</p></blockquote>
<table><tr><th>H</th><th>H2</th></tr>
<tr><td><em>a</em></td><td><strong>b</strong></td></tr></table>
<dl><dt><em>Term</em></dt><dd><strong>Definition</strong></dd></dl>
<p>Verse:<br/>line one<br/>line two</p>
<pre>  indented
    art</pre>
</body></html>
""".encode("utf-8")
    write_epub(
        "formatting.epub",
        "Formatting",
        "synthetic-formatting",
        {"ch1.xhtml": ch1, "style.css": css.encode("utf-8")},
        ["ch1.xhtml"],
    )


if __name__ == "__main__":
    make_semantics()
    make_encoding()
    make_malformed()
    make_styles()
    make_paths()
    make_layout()
    make_formatting()
    print("wrote synthetic corpus to", ROOT)
