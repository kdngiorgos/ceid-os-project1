#!/usr/bin/env python3
"""Renders Project1_επεξήγηση.md to a PDF with headless chromium (small markdown subset, no dependencies).

  python3 build_guide_pdf.py
"""
import html, re, subprocess, tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
SRC = HERE / 'Project1_επεξήγηση.md'
PDF = HERE / 'Project1_επεξήγηση.pdf'

CSS = """
@page { size: A4; margin: 16mm 15mm; }
body { font-family: 'SF Pro Display', 'Noto Sans', 'DejaVu Sans', sans-serif; font-size: 10pt; line-height: 1.45; color: #1d1d1f; }
h1 { font-size: 19pt; margin: 0 0 6pt; }
h2 { font-size: 14.5pt; margin: 20pt 0 6pt; padding-bottom: 3pt; border-bottom: 1.5pt solid #d2d2d7; break-after: avoid; }
h3 { font-size: 11.5pt; margin: 14pt 0 4pt; break-after: avoid; }
p { margin: 5pt 0; }
ul, ol { margin: 4pt 0; padding-left: 18pt; }
li { margin: 2pt 0; }
code { font-family: 'Noto Sans Mono', 'DejaVu Sans Mono', monospace; font-size: 8.6pt; background: #f2f2f4; padding: 0.5pt 3pt; border-radius: 3pt; }
pre { background: #f5f5f7; border: 0.5pt solid #d2d2d7; border-radius: 5pt; padding: 7pt 9pt; margin: 6pt 0; break-inside: avoid; white-space: pre-wrap; }
pre code { background: none; padding: 0; font-size: 8pt; line-height: 1.35; }
table { border-collapse: collapse; width: 100%; margin: 6pt 0; font-size: 9.2pt; }
th, td { border: 0.5pt solid #c7c7cc; padding: 3.5pt 5pt; text-align: left; vertical-align: top; }
th { background: #f2f2f4; }
tr { break-inside: avoid; }
hr { border: 0; border-top: 0.5pt solid #d2d2d7; margin: 14pt 0; }
li.todo { list-style: none; margin-left: -14pt; }
"""


def inline(text):
    # code spans are taken out first, so that * inside them is left alone
    # and bold or italic can wrap around them
    spans = []

    def keep(m):
        spans.append('<code>' + html.escape(m.group(1)) + '</code>')
        return f'\x00{len(spans) - 1}\x00'

    esc = html.escape(re.sub(r'`([^`]*)`', keep, text), quote=False)
    esc = re.sub(r'\*\*(.+?)\*\*', r'<b>\1</b>', esc)
    esc = re.sub(r'(?<![\w*])\*(?!\s)(.+?)(?<!\s)\*(?![\w*])', r'<i>\1</i>', esc)
    return re.sub(r'\x00(\d+)\x00', lambda m: spans[int(m.group(1))], esc)


def cells(line):
    """Split a table row on | that are outside code spans."""
    row, cur, in_code = [], '', False
    for ch in line.strip()[1:-1] if line.strip().endswith('|') else line.strip()[1:]:
        if ch == '`':
            in_code = not in_code
        if ch == '|' and not in_code:
            row.append(cur.strip())
            cur = ''
        else:
            cur += ch
    row.append(cur.strip())
    return row


def convert(md):
    lines = md.split('\n')
    out, i = [], 0
    while i < len(lines):
        line = lines[i]
        if line.startswith('```'):
            block = []
            i += 1
            while not lines[i].startswith('```'):
                block.append(lines[i])
                i += 1
            out.append('<pre><code>' + html.escape('\n'.join(block)) + '</code></pre>')
        elif re.match(r'#{1,3} ', line):
            n = len(line) - len(line.lstrip('#'))
            out.append(f'<h{n}>{inline(line[n + 1:])}</h{n}>')
        elif line.strip() == '---':
            out.append('<hr>')
        elif line.startswith('|'):
            rows = []
            while i < len(lines) and lines[i].startswith('|'):
                rows.append(cells(lines[i]))
                i += 1
            i -= 1
            body = ''.join('<tr>' + ''.join(f'<td>{inline(c)}</td>' for c in r) + '</tr>' for r in rows[2:])
            head = ''.join(f'<th>{inline(c)}</th>' for c in rows[0])
            out.append(f'<table><tr>{head}</tr>{body}</table>' if any(rows[0]) else f'<table>{body}</table>')
        elif line.startswith('- '):
            items = []
            while i < len(lines) and lines[i].startswith('- '):
                item = lines[i][2:]
                if item.startswith('[ ] '):
                    items.append('<li class="todo">☐ ' + inline(item[4:]) + '</li>')
                else:
                    items.append('<li>' + inline(item) + '</li>')
                i += 1
            i -= 1
            out.append('<ul>' + ''.join(items) + '</ul>')
        elif re.match(r'\d+\. ', line):
            start = int(line.split('.')[0])
            items = []
            while i < len(lines) and re.match(r'\d+\. ', lines[i]):
                items.append('<li>' + inline(lines[i].split('. ', 1)[1]) + '</li>')
                i += 1
            i -= 1
            out.append(f'<ol start="{start}">' + ''.join(items) + '</ol>')
        elif line.strip():
            para = [line]
            while i + 1 < len(lines) and lines[i + 1].strip() and not re.match(r'(```|#{1,3} |\||- |\d+\. |---$)', lines[i + 1]):
                i += 1
                para.append(lines[i])
            out.append('<p>' + inline(' '.join(para)) + '</p>')
        i += 1
    return '\n'.join(out)


page = ('<!DOCTYPE html><html lang="el"><head><meta charset="utf-8"><title>ΛΣ Project 1: οδηγός</title>'
        f'<style>{CSS}</style></head><body>{convert(SRC.read_text(encoding="utf-8"))}</body></html>')
with tempfile.TemporaryDirectory() as tmp:
    f = Path(tmp) / 'guide.html'
    f.write_text(page, encoding='utf-8')
    subprocess.run(['chromium', '--headless', '--disable-gpu', '--no-pdf-header-footer',
                    f'--print-to-pdf={PDF}', f.as_uri()], check=True, capture_output=True)
print(PDF)
