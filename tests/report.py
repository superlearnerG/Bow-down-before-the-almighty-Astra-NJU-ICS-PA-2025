"""Render the local report using the installed Chrome and project-private profile."""
from pathlib import Path
import base64
import os
import re
import subprocess
import tempfile
from markdown_it import MarkdownIt

md = Path("REPORT.md").read_text()
body = MarkdownIt("commonmark", {"html": False}).enable("table").render(md)

def embed(match):
    data = base64.b64encode(Path(match[1]).read_bytes()).decode()
    return f'src="data:image/png;base64,{data}"'

body = re.sub(r'src="(results/[\w-]+\.png)"', embed, body)
css = """
@page { size: A4; margin: 18mm 18mm 19mm;
  @bottom-left {content:"ICS 2025   /   RV32IM"; font:8pt sans-serif; color:#526d76}
  @bottom-right {content:counter(page) "   /   " counter(pages);font:8pt sans-serif;color:#526d76}
}
body{font:10.5pt/1.68 'Noto Sans CJK SC',sans-serif;color:#152a3e;max-width:176mm;margin:auto}
h1{font-size:23pt;line-height:1.4;border-top:6pt solid #17776c;padding-top:.8em}
h2{font-size:16pt;color:#10655e;border-bottom:1.5pt solid #80c7b8;padding-bottom:.22em}
h3{font-size:12pt;color:#234b70} h1,h2,h3{break-after:avoid}
p,li{orphans:2;widows:2}p{margin:.6em 0}li{margin:.2em 0}
table{width:100%;border-collapse:collapse;font-size:9pt;margin:1em 0}th{text-align:left;color:#145953;background:#e6f4f1}
td,th{padding:4pt 5pt;border-bottom:1px solid #ccdbdf} tr, pre, img{break-inside:avoid}
code,pre{font:9pt/1.52 'DejaVu Sans Mono','Noto Sans CJK SC',monospace;overflow-wrap:anywhere}
code{color:#125560} pre{white-space:pre-wrap;background:#eff4f7;padding:9pt;border-left:2pt solid #237b74}
img{width:48%;vertical-align:top;border:1px solid #b5c9ce}
blockquote{margin:1em 0;padding:2pt 10pt;border-left:3pt solid #cc8034;background:#fff5e9}
a{color:#0e5769;text-decoration:none}strong{color:#152e48}
@media print{body{print-color-adjust:exact} h2{margin-top:1.2em} pre,table{break-before:avoid}}
@media screen{body{padding:24px}h2{margin-top:2em}}
"""
page = Path("REPORT.html").resolve()
page.write_text('<!doctype html><html lang="zh-CN"><meta charset="utf-8"><title>ICS 2025 · RV32IM 实验报告</title>'
                f'<style>{css}</style><body>{body}</body></html>')
pdf = Path("REPORT.pdf").resolve()
with tempfile.TemporaryDirectory(dir=".local-toolchain") as tmp:
    path = Path(tmp).resolve()
    env = {**os.environ, "HOME": str(path), "XDG_CACHE_HOME": str(path/"cache"),
           "XDG_CONFIG_HOME": str(path/"config")}
    subprocess.run(["google-chrome", "--headless", "--disable-gpu", "--disable-extensions",
                    "--no-first-run", "--disable-background-networking", f"--user-data-dir={path}/profile",
                    "--no-pdf-header-footer", f"--print-to-pdf={path}/report.pdf", page.as_uri()],
                   env=env, check=True, timeout=60, stderr=subprocess.PIPE)
    text = subprocess.check_output(["pdftotext", str(path/"report.pdf"), "-"]).decode()
    if not all(word in text for word in ("PA0", "PA1", "PA2", "PA3", "PA4",
                                          "实验", "Sv32", "SIGSEGV", "PAL_MKFReadChunk",
                                          "Neon Relay", "ALL CLEAR")):
        raise ValueError("PDF text verification failed")
    (path/"report.pdf").replace(pdf)
    print(f"Verified {pdf.name}: {text.count(chr(12))} pages, {len(text)} text characters")
