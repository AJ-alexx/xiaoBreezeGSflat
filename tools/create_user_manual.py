#!/usr/bin/env python3
"""Generate guide diagrams and render the illustrated user guide to PDF.

Run with the packages from tools/requirements-docs.txt installed.
Display examples are repository assets, not live station data.
"""

import re
from html import escape
from pathlib import Path

from markdown_it import MarkdownIt
from PIL import Image as PillowImage, ImageDraw, ImageFont
from reportlab.lib import colors
from reportlab.lib.enums import TA_LEFT
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle, getSampleStyleSheet
from reportlab.platypus import (
    Image, PageBreak, Paragraph, SimpleDocTemplate, Spacer, Table, TableStyle,
)

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "docs/benutzeranleitung.md"
OUTPUT = SOURCE.with_suffix(".pdf")
STYLES = getSampleStyleSheet()
STYLES.add(ParagraphStyle(
    "Manual", fontName="Helvetica", fontSize=10, leading=14,
    spaceAfter=8, alignment=TA_LEFT,
))
STYLES.add(ParagraphStyle(
    "Cell", parent=STYLES["Manual"], fontSize=8.5, leading=12, spaceAfter=0,
))
STYLES.add(ParagraphStyle(
    "List", parent=STYLES["Manual"], leftIndent=15, bulletIndent=1, spaceAfter=5,
))
STYLES["Title"].textColor = colors.black
for level in range(1, 4):
    STYLES[f"Heading{level}"].textColor = colors.black


def markup(tokens):
    result = []
    for token in tokens or []:
        if token.type == "text":
            result.append(escape(token.content))
        elif token.type == "code_inline":
            result.append(f'<font name="Courier">{escape(token.content)}</font>')
        elif token.type in ("softbreak", "hardbreak"):
            result.append(" " if token.type == "softbreak" else "<br/>")
        elif token.type in ("strong_open", "strong_close", "em_open", "em_close"):
            tag = "b" if token.type.startswith("strong") else "i"
            result.append(f"<{'' if token.type.endswith('_open') else '/'}{tag}>")
        elif token.type == "link_open":
            result.append(f'<link href="{escape(token.attrGet("href"), quote=True)}">')
        elif token.type == "link_close":
            result.append("</link>")
        else:
            raise ValueError(f"Unsupported inline token: {token.type}")
    return "".join(result)


def footer(canvas, document):
    canvas.saveState()
    canvas.setStrokeColor(colors.black)
    canvas.line(42, 37, A4[0]-42, 37)
    canvas.setFont("Helvetica", 8)
    canvas.drawString(42, 24, "Benutzeranleitung | Bedienung und Einstellungen")
    canvas.drawRightString(A4[0]-42, 24, f"Seite {document.page}")
    canvas.restoreState()


def diagrams():
    font = ROOT / "components/widget_svg/fonts/FlatWidgetSans-Regular.ttf"
    bold = ROOT / "components/widget_svg/fonts/FlatWidgetSans-Bold.ttf"
    heading = ImageFont.truetype(str(bold), 32)
    body = ImageFont.truetype(str(font), 25)
    small = ImageFont.truetype(str(font), 20)
    examples = [
        ("bedienung-menue", "Mit dem Handy ins Stationsmenue", [
            ("1  WLAN verbinden", ["BD-Groundstation", "Passwort: configureme", "(bei Neueinrichtung)"]),
            ("2  Browser oeffnen", ["http://192.168.4.1/", "oder Stations-IP", "im Heimnetz"]),
            ("3  Menue waehlen", ["Dashboard / Tools", "Settings / System", "Aenderungen speichern"]),
        ], "Settings: Save  |  Display: Display speichern  |  ntfy: ntfy speichern"),
        ("bedienung-taster", "Seiten-Taster: vor, zurueck und Automatik", [
            ("KURZ VOR", ["Tippen + loslassen", "Naechste Seite", "Ansicht bleibt stehen"]),
            ("KURZ ZURUECK", ["Andere Richtung tippen", "Vorherige Seite", "Daten bleiben aktuell"]),
            ("> 3 SEKUNDEN", ["Beliebige Richtung halten", "Automatik startet", "Dann loslassen"]),
        ], "Nur neue Favoriten unterbrechen. Kurz blaettern fixiert wieder deine Auswahl."),
        ("bedienung-ntfy-senden", "Eine Nachricht vom Handy auf die Station", [
            ("1  Station einrichten", ["Server: https://ntfy.sh", "Thema: DEIN-THEMA", "ntfy speichern"]),
            ("2  In ntfy senden", ["Gleicher Server + Thema", "Nachrichtentext:", "0,5.dauer.Treffpunkt"]),
            ("3  Anzeige abwarten", ["Bestaetigung im Thema", "Text auf dem Display", "30 Minuten sichtbar"]),
        ], "Eigenes Thema verwenden. Bei Schutz: Token mit Lese- UND Schreibrecht."),
    ]
    for name, title, cards, note in examples:
        image = PillowImage.new("RGB", (1200, 390), "#f4f7fa")
        draw = ImageDraw.Draw(image)
        draw.text((30, 22), title, font=heading, fill="#142d45")
        for index, (label, lines) in enumerate(cards):
            x = 30 + index * 390
            draw.rounded_rectangle((x, 85, x+350, 290), radius=16,
                                   fill="white", outline="#b4c5d4", width=2)
            draw.text((x+18, 106), label, font=body, fill="#174f78")
            for row, line in enumerate(lines):
                draw.text((x+18, 158+row*36), line, font=small, fill="#142d45")
            if index < 2:
                draw.line((x+357, 190, x+381, 190), fill="#174f78", width=4)
                draw.polygon([(x+381, 190), (x+372, 183), (x+372, 197)], fill="#174f78")
        draw.text((30, 323), note, font=small, fill="#142d45")
        image.save(SOURCE.parent / "images" / f"{name}.png")

    image = PillowImage.new("RGB", (1200, 1200), "white")
    draw = ImageDraw.Draw(image)
    ink = "#142d45"
    draw.text((30, 20), "Verdrahtung: XIAO ESP32-S3 und E-Paper V2", font=heading, fill=ink)
    draw.text((40, 85), "E-Paper HAT", font=body, fill=ink)
    draw.text((330, 85), "XIAO", font=body, fill=ink)
    connections = [("VCC", "3V3"), ("GND", "GND"), ("CLK", "D0 / GPIO1"),
                   ("DIN / MOSI", "D1 / GPIO2"), ("CS", "D3 / GPIO4"),
                   ("DC", "D4 / GPIO5"), ("RST", "D5 / GPIO6"),
                   ("BUSY", "D7 / GPIO44")]
    for row, (signal, pin) in enumerate(connections):
        y = 130+row*43
        draw.text((40, y), signal, font=small, fill=ink)
        draw.line((205, y+12, 305, y+12), fill=ink, width=3)
        draw.text((330, y), pin, font=small, fill=ink)
    for row, line in enumerate([
        "Nur 3,3 V! Gemeinsame Masse.",
        "Vor dem Verdrahten stromlos machen.",
        "GPIO44 bleibt Display-BUSY.",
        "GPIO43 ist kein Ersatz fuer BUSY.",
        "GPIO3 beim Einschalten/Reset freilassen.",
        "BOOT / GPIO0 ist nicht der Seiten-Taster.",
        "Bestehende Funkverdrahtung bleibt gleich.",
    ]):
        draw.text((620, 130+row*43), line, font=small, fill=ink)
    draw.line((30, 495, 1170, 495), fill=ink, width=2)
    draw.text((30, 515), "Federnder (Ein)-Aus-(Ein)-Taster", font=heading, fill=ink)
    for y, pin, contact in [(650, "D2 / GPIO3", "A: vorwaerts"),
                            (820, "D6 / GPIO43", "B: rueckwaerts"),
                            (990, "GND", "COM")]:
        draw.text((40, y-15), pin, font=body, fill=ink)
        draw.line((280, y, 950, y), fill=ink, width=3)
        draw.ellipse((943, y-7, 957, y+7), fill="white", outline=ink, width=3)
        draw.text((975, y-15), contact, font=small, fill=ink)
    draw.rectangle((750, 805, 850, 835), fill="white", outline=ink, width=3)
    draw.text((765, 842), "1 kOhm", font=small, fill=ink)
    draw.text((730, 875), "erforderlich", font=small, fill=ink)
    for x, y in [(450, 650), (610, 820)]:
        draw.line((x, y, x, y-105), fill="#174f78", width=3)
        draw.rectangle((x-12, y-75, x+12, y-35), fill="white", outline="#174f78", width=3)
        draw.ellipse((x-5, y-5, x+5, y+5), fill=ink)
        draw.text((x+22, y-100), "3V3", font=small, fill=ink)
        draw.text((x+22, y-65), "10 kOhm", font=small, fill=ink)
        draw.text((x+22, y-35), "optional", font=small, fill=ink)
    for row, line in enumerate([
        "COM mit Durchgangspruefer bestimmen; Anschlusslage nicht voraussetzen.",
        "Mittelstellung: beide Kontakte offen. Interne Pull-ups sind aktiv.",
        "GPIO43: externer Pull-up auf der GPIO-Seite des 1-kOhm-Widerstands.",
        "Kurz: vor/zurueck + fixieren. Lang > 3 s: Automatik. Nur neue Favoriten unterbrechen.",
    ]):
        draw.text((30, 1040+row*36), line, font=small, fill=ink)
    image.save(SOURCE.parent / "images" / "bedienung-verdrahtung.png")


def main():
    diagrams()
    tokens = MarkdownIt("commonmark").enable("table").parse(
        SOURCE.read_text(encoding="utf-8")
    )
    story = []
    width = A4[0]-84
    index = 0
    lists = []
    bullet = None
    while index < len(tokens):
        token = tokens[index]
        if token.type == "heading_open":
            content = tokens[index+1]
            level = int(token.tag[1:])
            anchor = re.sub(r"[^a-z0-9 -]", "", content.content.lower()).replace(" ", "-")
            style = STYLES["Title" if level == 1 else f"Heading{min(level-1, 3)}"]
            story.append(Paragraph(f'<a name="{anchor}"/>'+markup(content.children), style))
            index += 3
            continue
        if token.type in ("bullet_list_open", "ordered_list_open"):
            lists.append(None if token.type == "bullet_list_open" else int(token.attrGet("start") or 1))
        elif token.type in ("bullet_list_close", "ordered_list_close"):
            lists.pop()
        elif token.type == "list_item_open":
            bullet = "\u2022" if lists[-1] is None else f"{lists[-1]}."
            if lists[-1] is not None:
                lists[-1] += 1
        elif token.type == "paragraph_open":
            content = tokens[index+1]
            if any(item.type == "link_open" and item.attrGet("href") == OUTPUT.name
                   for item in content.children or []):
                index += 3
                continue
            images = [item for item in content.children or [] if item.type == "image"]
            if images:
                for item in images:
                    image = Image(str(SOURCE.parent / item.attrGet("src")))
                    max_height = {
                        "images/bedienung-radar.png": 240,
                        "images/bedienung-widgetkacheln.png": 306,
                    }.get(item.attrGet("src"), 210)
                    scale = min(1, width/image.imageWidth, max_height/image.imageHeight)
                    image.drawWidth = image.imageWidth*scale
                    image.drawHeight = image.imageHeight*scale
                    before, after = Spacer(1, 7), Spacer(1, 7)
                    before.keepWithNext = image.keepWithNext = after.keepWithNext = True
                    story.extend([before, image, after])
            else:
                story.append(Paragraph(
                    markup(content.children), STYLES["List" if bullet else "Manual"],
                    bulletText=bullet,
                ))
            bullet = None
            index += 3
            continue
        elif token.type == "fence":
            story.append(Paragraph(
                '<font name="Courier">'+escape(token.content.strip()).replace("\n", "<br/>")+'</font>',
                STYLES["Cell"],
            ))
            story.append(Spacer(1, 10))
        elif token.type == "hr":
            story.append(PageBreak())
        elif token.type == "table_open":
            rows = []
            index += 1
            while tokens[index].type != "table_close":
                if tokens[index].type == "tr_open":
                    rows.append([])
                elif tokens[index].type == "inline":
                    rows[-1].append(Paragraph(markup(tokens[index].children), STYLES["Cell"]))
                index += 1
            table = Table(rows, colWidths=[width*0.39, width*0.61], repeatRows=1, hAlign="LEFT")
            table.setStyle(TableStyle([
                ("VALIGN", (0, 0), (-1, -1), "TOP"),
                ("BACKGROUND", (0, 0), (-1, 0), colors.HexColor("#eeeeee")),
                ("LINEBELOW", (0, 0), (-1, 0), 0.6, colors.black),
                ("LINEBELOW", (0, 1), (-1, -1), 0.25, colors.HexColor("#aaaaaa")),
                ("LEFTPADDING", (0, 0), (-1, -1), 7),
                ("RIGHTPADDING", (0, 0), (-1, -1), 7),
                ("TOPPADDING", (0, 0), (-1, -1), 6),
                ("BOTTOMPADDING", (0, 0), (-1, -1), 6),
            ]))
            story.extend([table, Spacer(1, 10)])
        elif token.type not in ("list_item_close",):
            raise ValueError(f"Unsupported block token: {token.type}")
        index += 1
    document = SimpleDocTemplate(
        str(OUTPUT), pagesize=A4, leftMargin=42, rightMargin=42,
        topMargin=40, bottomMargin=48, title="Benutzeranleitung",
        author="xiaoBreezeGSflat", subject="WLAN-Einstellungen und Displayanzeigen",
    )
    document.build(story, onFirstPage=footer, onLaterPages=footer)
    print(OUTPUT)


if __name__ == "__main__":
    main()
