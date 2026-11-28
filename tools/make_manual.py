#!/usr/bin/env python3
"""Builds the PDF manual: python3 tools/make_manual.py docs/tour docs/manual.txt NineLives-manual.pdf
docs/tour holds params.json and the editor-*.png pictures, both written by the snapshot tool (tools/snapshot.cpp) from the real plugin window.
Control tables are generated from the parameter table, so the manual always matches the build the pictures came from."""
import json, os, sys
from reportlab.lib import colors
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.units import mm
from reportlab.platypus import Image, PageBreak, Paragraph, SimpleDocTemplate, Spacer, Table, TableStyle, KeepTogether
from xml.sax.saxutils import escape

tour, txt, out = sys.argv[1], sys.argv[2], sys.argv[3]
params = json.load(open(os.path.join(tour, 'params.json')))
H1 = ParagraphStyle('h1', fontName='Helvetica-Bold', fontSize=20, leading=24, textColor=colors.HexColor('#a43dff'), spaceAfter=8)
H2 = ParagraphStyle('h2', fontName='Helvetica-Bold', fontSize=14, leading=18, textColor=colors.HexColor('#1383a0'), spaceBefore=6, spaceAfter=4)
B = ParagraphStyle('b', fontName='Helvetica', fontSize=9.5, leading=13, spaceAfter=4)
S = ParagraphStyle('s', fontName='Helvetica', fontSize=8, leading=10)
SB = ParagraphStyle('sb', parent=S, fontName='Helvetica-Bold')

def sections(path):
    cur, body, res = None, [], []
    for line in open(path, encoding='utf-8').read().splitlines():
        if line.startswith('# '):
            if cur: res.append((cur, body))
            cur, body = line[2:].strip(), []
        elif line.strip(): body.append(line.strip())
    if cur: res.append((cur, body))
    return res

def fmt(p, v):
    u, k = p['unit'], p['kind']
    if k == 2: return 'on' if v > 0.5 else 'off'
    if k == 3: return p['choices'][int(v)] if p['choices'] else str(int(v))
    if u == 'Hz' and v < 1: return 'off'
    if u in ('int',): return str(round(v))
    if u == 'smp': return '%d samples' % round(v)
    t = ('%.1f' % v).rstrip('0').rstrip('.') if abs(v) < 100 and v != int(v) else str(int(round(v)))
    return t + (' ' + u if u and u not in ('int',) else '')

def rng(p):
    if p['kind'] == 2: return 'on / off'
    if p['kind'] == 3: return ', '.join(p['choices'])
    return fmt(p, p['min']) + ' to ' + fmt(p, p['max'])

MODS = [('ma', 'Assistant', 'editor-assistant.png'), ('rep', 'Repair', 'editor-repair.png'), ('eq', 'EQ', 'editor-eq.png'), ('reb', 'Rebalance', 'editor-rebalance.png'), ('res', 'Softer Paws', 'editor-softer-paws.png'),
        ('low', 'Low End', None), ('mb', 'MultiPaw', None), ('tr', 'ClawShaper', 'editor-clawshaper.png'), ('warm', 'Warmth', None), ('width', 'Width', None), ('max', 'Maximizer', 'editor-maximizer.png')]
story = []
def P(t, st=B): story.append(Paragraph(escape(t), st))
secs = sections(txt)
P('Nine Lives', H1); P('Mastering and repair plugin | Studio 87 | free and open source (AGPL-3.0-or-later)', B); story.append(Spacer(1, 6))
for title, lines in secs:
    if title in ('Under the hood', 'Limits you should know'): continue
    P(title, H2)
    for l in lines: P(l)
story.append(PageBreak()); P('Interface tour', H1)
P('The pictures below are the real plugin window, rendered by the build that produced this manual. Below each picture is a table of every control: range, default and the text of its info bubble. Hover any control in the plugin to read the bubble.')
for n, (key, name, img) in enumerate(MODS):
    if n: story.append(PageBreak())
    P(name, H1)
    if img and os.path.exists(os.path.join(tour, img)):
        w = 175 * mm; story.append(Image(os.path.join(tour, img), width=w, height=w * 940 / 1600)); story.append(Spacer(1, 6))
    else:
        P('This module is on the Modules page (no separate picture in this version of the manual).', S)
    rows = [[Paragraph('Control', SB), Paragraph('Range', SB), Paragraph('Default', SB), Paragraph('What it does', SB)]]
    for p in params:
        if p['mod'] != key: continue
        if key == 'eq' and p['id'].startswith('eq') and p['id'][2].isdigit() and p['id'][2] != '1': continue
        nm = p['name'].replace('Band 1 ', 'Band 1 to 8: ') if key == 'eq' and p['id'].startswith('eq1_') else p['name']
        rows.append([Paragraph(escape(nm), S), Paragraph(escape(rng(p)), S), Paragraph(escape(fmt(p, p['def'])), S), Paragraph(escape(p['tip']), S)])
    t = Table(rows, colWidths=[34 * mm, 34 * mm, 20 * mm, 88 * mm], repeatRows=1)
    t.setStyle(TableStyle([('BACKGROUND', (0, 0), (-1, 0), colors.HexColor('#e8e0f5')), ('GRID', (0, 0), (-1, -1), 0.3, colors.HexColor('#bbbbbb')), ('VALIGN', (0, 0), (-1, -1), 'TOP'), ('TOPPADDING', (0, 0), (-1, -1), 2), ('BOTTOMPADDING', (0, 0), (-1, -1), 2)]))
    story.append(t)
    if key == 'eq': P('The EQ has 8 bands with the same controls; the table shows band 1.', S)
for title, lines in secs:
    if title in ('Under the hood', 'Limits you should know'):
        story.append(PageBreak()); P(title, H1)
        for l in lines: P(l)
def foot(c, d): c.setFont('Helvetica', 8); c.setFillColor(colors.grey); c.drawString(15 * mm, 8 * mm, 'Nine Lives | Studio 87'); c.drawRightString(195 * mm, 8 * mm, 'page %d' % d.page)
SimpleDocTemplate(out, pagesize=A4, leftMargin=15 * mm, rightMargin=15 * mm, topMargin=15 * mm, bottomMargin=15 * mm, title='Nine Lives manual', author='Studio 87').build(story, onFirstPage=foot, onLaterPages=foot)
print('wrote', out)
