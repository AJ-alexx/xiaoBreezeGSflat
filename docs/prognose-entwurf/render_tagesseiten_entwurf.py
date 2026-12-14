#!/usr/bin/env python3
"""ENTWURF / design draft, not firmware: two launch-site pages for the 800x480 1-bit e-paper.

  1. "Fluggelände heute": 09-19 h hourly, flyable sites sorted by flyable hours.
  2. "Fluggelände 2 Tage": tomorrow and the day after at 09/12/15/18 h.

Everything drawn here is invented EXAMPLE DATA (site names, winds, weather);
nothing is fetched and nothing here is a forecast. The firmware does not show
these pages yet. The script only draws; it shares no code with the firmware
except the bitmap fonts, which it reads so that glyph sizes match the panel.

Usage (needs Pillow, like render_prognose_mockup.py):
  python3 docs/prognose-entwurf/render_tagesseiten_entwurf.py
Writes fluggelaende-heute-entwurf[-viele][@2x].png and
fluggelaende-2tage-entwurf[-viele][@2x].png next to this file.
"""
import math
import os
import re
from pathlib import Path

from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
REPO = Path(os.environ.get("BDGS_REPO", HERE.parents[1]))
W, H = 800, 480
BLACK, WHITE = 0, 255

# ------------------------------------------------------------ example limits
MIN_WIND, MAX_WIND, MAX_GUST = 8, 25, 35      # km/h, as set under "Fluggelände"
MAX_ROWS = 12                                 # sites per page before a follow-up page


# ------------------------------------------------------------ fonts (firmware)
def load_gfx(name):
    src = (REPO / "components/gfx/Fonts" / f"{name}.h").read_text()
    bm = re.search(r"Bitmaps\[\] PROGMEM = \{(.*?)\};", src, re.S).group(1)
    bitmap = bytes(int(b, 16) for b in re.findall(r"0x[0-9A-Fa-f]{2}", bm))
    gl = re.search(r"Glyphs\[\] PROGMEM = \{(.*?)\};", src, re.S).group(1)
    glyphs = [tuple(int(n) for n in g.split(",")) for g in re.findall(r"\{([^{}]+)\}", gl)]
    first = int(re.search(r"Glyphs, (0x[0-9A-Fa-f]+),", src).group(1), 16)
    return bitmap, glyphs, first


def load_glcd():
    src = (REPO / "components/gfx/glcdfont.c").read_text()
    body = re.search(r"font\[\] PROGMEM = \{(.*?)\};", src, re.S).group(1)
    return bytes(int(b, 16) for b in re.findall(r"0x[0-9A-Fa-f]{2}", body))


FONTS = {s: load_gfx(f"FlatSansBold{s}pt") for s in (12, 18, 24)}
GLCD = load_glcd()

img = px = d = None


def new_page():
    global img, px, d
    img = Image.new("L", (W, H), WHITE)
    px = img.load()
    d = ImageDraw.Draw(img)
    d.fontmode = "1"


def dot(x, y, c=BLACK):
    if 0 <= x < W and 0 <= y < H:
        px[x, y] = c


def title_width(text, size=12):
    _, glyphs, first = FONTS[size]
    return sum(glyphs[b - first][3] for b in text.encode("latin-1"))


def title(x, baseline, text, size=12, color=BLACK, align="l"):
    """Adafruit_GFX custom-font text; x/baseline like g.setCursor()."""
    bitmap, glyphs, first = FONTS[size]
    if align == "r":
        x -= title_width(text, size)
    elif align == "c":
        x -= title_width(text, size) // 2
    for b in text.encode("latin-1"):
        off, gw, gh, adv, xo, yo = glyphs[b - first]
        for i in range(gw * gh):
            if bitmap[off + i // 8] & (0x80 >> (i % 8)):
                dot(x + xo + i % gw, baseline + yo + i // gw, color)
        x += adv
    return x


def fit_title(x, baseline, text, width, size=12):
    """Like the firmware's fitTitle(): shorten with '..' instead of overflowing."""
    shown = text
    while title_width(shown, size) > width and len(shown) > 3:
        shown = shown[:-3].rstrip() + ".." if shown.endswith("..") else shown[:-1].rstrip() + ".."
    return title(x, baseline, shown, size)


def small(x, y, text, scale=1, color=BLACK, align="l"):
    """Classic 6x8 GFX font (cp437); x/y = top-left like the firmware."""
    data = text.encode("cp437")
    if align == "r":
        x -= 6 * scale * len(data)
    elif align == "c":
        x -= 3 * scale * len(data)
    for b in data:
        for col in range(5):
            bits = GLCD[b * 5 + col]
            for row in range(8):
                if bits & (1 << row):
                    for sx in range(scale):
                        for sy in range(scale):
                            dot(x + col * scale + sx, y + row * scale + sy, color)
        x += 6 * scale
    return x


# ------------------------------------------------------------ weather symbols
def weather_icon(x, y, code, div=3, night=False):
    """Port of the firmware's forecastIcon() (3-day weather report symbols)."""
    def p(v):
        q = v / div
        return int(math.copysign(math.floor(abs(q) + 0.5), q))

    def line(x1, y1, x2, y2):
        d.line((x + p(x1), y + p(y1), x + p(x2), y + p(y2)), fill=BLACK)

    def disc(dx, dy, r, color):
        r = p(r)
        d.ellipse((x + p(dx) - r, y + p(dy) - r, x + p(dx) + r, y + p(dy) + r), fill=color)

    def ring(dx, dy, r):
        r = p(r)
        d.ellipse((x + p(dx) - r, y + p(dy) - r, x + p(dx) + r, y + p(dy) + r), outline=BLACK)

    def round_rect(dx, dy, w, h, r, color):
        d.rounded_rectangle((x + p(dx), y + p(dy), x + p(dx) + p(w) - 1, y + p(dy) + p(h) - 1),
                            radius=p(r), fill=color)

    if code < 0:
        small(x - 5, y - 6, "?", 2)
        return
    if code <= 2 and night:
        disc(-18, -15, 26, BLACK)
        disc(-6, -24, 23, WHITE)
        if code == 0:
            return
    elif code <= 2:
        ring(-18, -15, 23)
        ring(-18, -15, 22)
        for i in range(8):
            a = i * math.pi / 4
            line(-18 + int(30 * math.cos(a)), -15 + int(30 * math.sin(a)),
                 -18 + int(39 * math.cos(a)), -15 + int(39 * math.sin(a)))
        if code == 0:
            return
    disc(-23, 3, 21, BLACK)
    disc(2, -13, 30, BLACK)
    disc(31, 5, 23, BLACK)
    round_rect(-40, 0, 91, 29, 13, BLACK)
    disc(-23, 3, 18, WHITE)
    disc(2, -13, 27, WHITE)
    disc(31, 5, 20, WHITE)
    round_rect(-37, 0, 85, 26, 10, WHITE)
    if code in (45, 48):
        for row in range(3):
            d.line((x + p(-45), y + p(36 + row * 8), x + p(-45) + p(92) - 1, y + p(36 + row * 8)),
                   fill=BLACK)
    elif 51 <= code < 95:
        snow = 71 <= code <= 77 or code in (85, 86)
        for i in (-1, 0, 1):
            xx = i * 28
            if snow:
                line(xx - 5, 39, xx + 5, 49)
                line(xx + 5, 39, xx - 5, 49)
                d.line((x + p(xx), y + p(37), x + p(xx), y + p(37) + p(15) - 1), fill=BLACK)
            else:
                line(xx + 4, 36, xx - 3, 51)
                line(xx + 5, 36, xx - 2, 51)
    elif code >= 95:
        d.polygon([(x + p(4), y + p(30)), (x + p(-13), y + p(52)), (x + p(5), y + p(48))], fill=BLACK)
        d.polygon([(x + p(5), y + p(46)), (x + p(-5), y + p(70)), (x + p(18), y + p(43))], fill=BLACK)


# ------------------------------------------------------------ launch symbol
def unit(bearing):
    a = math.radians(bearing)
    return math.sin(a), -math.cos(a)


def launch_symbol(px_, py_, launch, wind_from, r):
    """Solid half disc whose round side faces the site's launch direction, and
    the forecast wind as an arrow flowing towards it (north up). The pair is
    centred on (px_, py_); it needs about 2.3 r + 2 px along the wind axis."""
    length = round(r * 1.3)
    fx, fy = unit(wind_from)                                   # towards where the wind comes from
    shift = (r + 2 + length) / 2 - r * 0.2
    cx, cy = px_ - fx * shift, py_ - fy * shift                # midpoint of the flat side
    d.pieslice((cx - r, cy - r, cx + r, cy + r), launch - 180, launch, fill=BLACK)
    nx, ny = -fy, fx
    tip = (cx + fx * (r + 2), cy + fy * (r + 2))
    tail = (cx + fx * (r + 2 + length), cy + fy * (r + 2 + length))
    head_l, head_w, shaft = length * 0.55, max(3.0, length * 0.32), 1.0 if r < 11 else 1.5
    neck = (tip[0] + fx * head_l, tip[1] + fy * head_l)
    d.polygon([(tail[0] + nx * shaft, tail[1] + ny * shaft), (neck[0] + nx * shaft, neck[1] + ny * shaft),
               (neck[0] - nx * shaft, neck[1] - ny * shaft), (tail[0] - nx * shaft, tail[1] - ny * shaft)],
              fill=BLACK, outline=BLACK)
    d.polygon([tip, (neck[0] + nx * head_w, neck[1] + ny * head_w),
               (neck[0] - nx * head_w, neck[1] - ny * head_w)], fill=BLACK, outline=BLACK)


def rain_mark(x, y):
    for i in range(3):
        d.line((x + 2 + i * 4, y, x + i * 4, y + 4), fill=BLACK)


def thunder_mark(x, y):
    d.polygon([(x + 5, y), (x + 1, y + 4), (x + 4, y + 4), (x + 2, y + 8), (x + 8, y + 3), (x + 5, y + 3)],
              fill=BLACK)


# ------------------------------------------------------------ example data
# name, launch direction (deg, wind should come from there), half sector width,
# distance km, speed factor, direction offset, old-forecast marker
SITES = [
    ("Sonnenhang", 180, 50, 3.4, 0.80, -8, False),
    ("Hangwiese Süd", 200, 45, 6.1, 0.90, 0, False),
    ("Südrampe", 225, 45, 8.7, 1.10, 5, False),
    ("Westgrat", 265, 40, 12.0, 1.02, 10, True),
    ("Almwiese West", 250, 35, 21.5, 0.75, 0, False),
    ("Nordkante", 0, 45, 4.8, 0.90, 0, False),          # never fits these winds: not listed
]
MORE_SITES = [
    ("Kammweg", 215, 40, 14.2, 0.95, -4, False), ("Föhnblick", 190, 35, 17.9, 0.85, 6, False),
    ("Talblick West", 270, 45, 9.3, 0.90, 4, False), ("Jochwiese", 235, 30, 26.4, 1.00, -6, False),
    ("Steinbruch Süd", 170, 40, 11.1, 0.80, 0, False), ("Winde Nord", 240, 60, 5.2, 0.70, 0, False),
    ("Lerchenhang", 205, 30, 31.0, 1.05, 8, True), ("Birkenkopf", 255, 30, 19.6, 0.92, -10, False),
    ("Mühlberg Süd", 185, 30, 23.3, 0.78, 12, False), ("Rehwiese", 245, 25, 28.8, 0.88, 6, False),
    ("Hirschsprung", 220, 25, 34.5, 0.97, -12, False), ("Eulenstein", 275, 30, 15.7, 0.83, 0, False),
]
COMPASS = ["N", "NNO", "NO", "ONO", "O", "OSO", "SO", "SSO", "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"]


def cell(site, base_dir, base_speed, wx_code, missing=False):
    """Limit check of one site and hour: mean wind, gust and launch sector."""
    name, launch, half, km, factor, offset, old = site
    if missing:
        return {"state": "missing"}
    direction = (base_dir + offset) % 360
    speed = round(base_speed * factor)
    gust = round(base_speed * factor * 1.4 + 4)
    off = abs((direction - launch + 180) % 360 - 180)
    ok = MIN_WIND <= speed <= MAX_WIND and gust <= MAX_GUST and off <= half
    return {"state": "ok" if ok else "out", "from": direction, "speed": speed, "gust": gust, "wx": wx_code}


def today_cells(site):
    cells = []
    for hour in range(9, 20):
        base_dir = 185 + 8 * (hour - 9)
        base_speed = 10 + 11 * math.sin(math.pi * (hour - 8) / 12)
        wx = 80 if hour in (15, 16) and site[3] > 8 else 95 if hour == 17 and site[3] > 20 else 2
        cells.append(cell(site, base_dir, base_speed, wx, missing=site[0] == "Westgrat" and hour == 16))
    return cells


TWO_DAYS = [  # per time: base direction, base speed, station weather code
    [(215, 12, 2), (230, 18, 1), (245, 20, 2), (255, 14, 3)],          # tomorrow
    [(235, 15, 3), (255, 22, 61), (270, 27, 80), (285, 19, 3)],        # day after
]


def two_day_cells(site):
    cells = []
    for day, times in enumerate(TWO_DAYS):
        for i, (base_dir, base_speed, code) in enumerate(times):
            wx = 61 if day == 1 and i in (1, 2) and site[3] > 6 else 2
            cells.append(cell(site, base_dir, base_speed, wx,
                              missing=site[0] == "Almwiese West" and day == 1 and i == 3))
    return cells


def flyable_rows(sites, cells_of):
    rows = []
    for site in sites:
        cells = cells_of(site)
        count = sum(c["state"] == "ok" for c in cells)
        if count:
            rows.append((site, cells, count))
    rows.sort(key=lambda row: (-row[2], row[0][3]))            # longest flyable first, then nearest
    return rows


# ------------------------------------------------------------ shared drawing
def header(heading, sub, page_label, line3):
    end = title(12, 34, heading, 18)
    if sub:
        title(end + 12, 34, sub, 12)
    badge = "ENTWURF - BEISPIELDATEN"
    bw = 6 * len(badge) + 8
    d.rectangle((W - 10 - bw, 3, W - 10, 14), fill=BLACK)
    small(W - 10 - bw + 4, 5, badge, color=WHITE)
    small(W - 10 - bw - 6, 5, page_label, align="r")
    small(788, 18, f"Grenzwerte: Wind {MIN_WIND}-{MAX_WIND}, Böe bis {MAX_GUST} km/h", align="r")
    small(788, 30, line3, align="r")
    d.rectangle((0, 42, W - 1, 43), fill=BLACK)


def footer(lines):
    for i, text in enumerate(lines):
        small(12, 441 + 11 * i, text)
    d.line((0, 463, W - 1, 463), fill=BLACK, width=1)
    small(12, 469, "BEISPIELDATEN | Modellprognose ICON-D2/EU (Open-Meteo) mit Grenzwertprüfung | "
          "keine Flugfreigabe, keine Flugwetterberatung")


def dotted_h(x0, x1, y, step=4):
    for x in range(x0, x1 + 1, step):
        dot(x, y)


def dotted_v(x, y0, y1, step=4):
    for y in range(y0, y1 + 1, step):
        dot(x, y)


def draw_cell(x0, y0, cw, row_h, site, c, with_gust):
    cx, cy = x0 + cw // 2, y0 + row_h // 2
    if c["state"] == "missing":
        small(cx, cy - 8, "?", 2, align="c")
        return
    if c["state"] == "out":
        d.line((cx - 4, cy, cx + 4, cy), fill=BLACK, width=1)
        return
    text = f"{c['speed']}/{c['gust']}" if with_gust else str(c["speed"])
    if row_h >= 46:                                            # symbol above, value below
        r = max(8, min(13, int((row_h - 25) / 3.1)))
        box = 3.1 * r + 2
        top = y0 + (row_h - box - 19) / 2
        launch_symbol(cx, round(top + box / 2), site[1], c["from"], r)
        title(cx, round(top + box + 19), text, 12, align="c")
    else:                                                      # symbol left, value right
        launch_symbol(x0 + 13, cy, site[1], c["from"], 7)
        if with_gust:
            end = small(x0 + 26, cy - 8, str(c["speed"]), 2)
            small(end, cy, f"/{c['gust']}")
        else:
            small(x0 + cw - 3, cy - 8, text, 2, align="r")
    if c["wx"] >= 95:
        thunder_mark(x0 + cw - 11, y0 + 3)
    elif c["wx"] >= 51:
        rain_mark(x0 + cw - 13, y0 + 4)


def draw_rows(rows, top, bottom, name_r, x0, cw, columns, with_gust, day_split=None):
    row_h = min(72, (bottom - top) // len(rows))
    for i, (site, cells, count) in enumerate(rows):
        y0 = top + i * row_h
        cy = y0 + row_h // 2
        if i:
            dotted_h(10, x0 + columns * cw, y0, 3)
        name = site[0] + (" *" if site[6] else "")
        sector = COMPASS[round(site[1] / 22.5) % 16]
        if row_h >= 40:
            span = f"{count} von {len(cells)}" if with_gust else f"{count} h"
            fit_title(12, cy - 1, name, name_r - 14)
            small(12, cy + 5, f"Start {sector} | {span} | {site[3]:.1f} km".replace(".", ","))
        else:
            tag = f"{count}/{len(cells)}" if with_gust else f"{count}h"
            if title_width(name) <= name_r - 24 - 6 * len(tag):
                small(name_r - 2, cy - 4, tag, align="r")
            fit_title(12, cy + 8, name, name_r - 14)
        for col, c in enumerate(cells):
            draw_cell(x0 + col * cw, y0, cw, row_h, site, c, with_gust)
    end = top + len(rows) * row_h
    for col in range(columns + 1):
        x = x0 + col * cw
        if day_split and col == day_split:
            d.line((x, top - 60, x, end), fill=BLACK, width=2)
        else:
            dotted_v(x, top, end, 3)
    return end


def save(stem):
    out = img.point(lambda v: 255 if v > 127 else 0).convert("1")
    out.save(HERE / f"{stem}.png")
    out.resize((W * 2, H * 2), Image.NEAREST).save(HERE / f"{stem}@2x.png")
    print("wrote", HERE / f"{stem}.png")


# ------------------------------------------------------------ page 1: today
def page_today(sites, stem, page_label):
    new_page()
    rows = flyable_rows(sites, today_cells)
    shown, rest = rows[:MAX_ROWS], len(rows) - min(len(rows), MAX_ROWS)
    header("Fluggelände heute", "So 12.07.", page_label,
           f"Stand 12.07. 06:00 | {len(shown)} von {len(rows)} fliegbar" +
           (f" | {rest} auf Folgeseite" if rest else ""))
    name_r, x0, cw = 198, 202, 53
    d.rounded_rectangle((6, 48, 793, 436), radius=8, outline=BLACK, width=1)
    small(12, 56, "Wetter am")
    small(12, 66, "Stationsstandort")
    small(12, 76, "(nicht je Gelände)")
    small(12, 96, "Uhr, Ortszeit")
    station_codes = [1, 1, 2, 2, 2, 3, 3, 80, 80, 3, 2]
    for col, code in enumerate(station_codes):
        cx = x0 + col * cw + cw // 2
        weather_icon(cx + (6 if code == 0 else 0), 68, code)
        title(cx, 107, f"{9 + col:02d}", 12, align="c")
    d.line((7, 112, 792, 112), fill=BLACK, width=1)
    draw_rows(shown, 114, 434, name_r, x0, cw, 11, with_gust=False)
    launch_symbol(20, 445, 225, 225, 5)
    footer([
        "     Halbkreis = Startrichtung des Geländes | Pfeil = Wind (Strömungsrichtung, Nord oben) | "
        "Zahl = Wind km/h in Startplatzhöhe",
        "- außerhalb der Grenzwerte | ? keine Daten |     Regen /    Gewitter laut Ortsprognose des Geländes | "
        "* ältere Prognose",
    ])
    rain_mark(12 + 6 * 46, 453)
    thunder_mark(12 + 6 * 57 + 2, 451)
    save(stem)


# ------------------------------------------------------------ page 2: two days
def page_two_days(sites, stem, page_label):
    new_page()
    rows = flyable_rows(sites, two_day_cells)
    shown, rest = rows[:MAX_ROWS], len(rows) - min(len(rows), MAX_ROWS)
    header("Fluggelände 2 Tage", "", page_label,
           f"Stand 12.07. 06:00 | {len(shown)} von {len(rows)} möglich" +
           (f" | {rest} auf Folgeseite" if rest else ""))
    name_r, x0, cw = 190, 194, 74
    d.rounded_rectangle((6, 48, 793, 436), radius=8, outline=BLACK, width=1)
    for day, label in enumerate(("MORGEN · Mo 13.07.", "ÜBERMORGEN Di 14.07.")):
        left = x0 + day * 4 * cw
        d.rectangle((left + 2, 50, left + 4 * cw - 2, 70), fill=BLACK)
        title(left + 2 * cw, 67, label, 12, WHITE, align="c")
        for i, (_, _, code) in enumerate(TWO_DAYS[day]):
            cx = left + i * cw + cw // 2
            weather_icon(cx + (6 if code == 0 else 0), 90, code)
            title(cx, 129, f"{9 + 3 * i:02d}", 12, align="c")
    small(12, 78, "Wetter am")
    small(12, 88, "Stationsstandort")
    small(12, 98, "(nicht je Gelände)")
    small(12, 119, "Uhr, Ortszeit")
    d.line((7, 133, 792, 133), fill=BLACK, width=1)
    draw_rows(shown, 135, 434, name_r, x0, cw, 8, with_gust=True, day_split=4)
    launch_symbol(20, 445, 225, 225, 5)
    footer([
        "     Halbkreis = Startrichtung | Pfeil = Wind (Strömungsrichtung, Nord oben) | "
        "18/30 = Wind in Startplatzhöhe / Bodenböe, km/h",
        "- außerhalb der Grenzwerte | ? keine Daten |     Regen /    Gewitter laut Ortsprognose des Geländes | "
        "* ältere Prognose",
    ])
    rain_mark(12 + 6 * 46, 453)
    thunder_mark(12 + 6 * 57 + 2, 451)
    save(stem)


if __name__ == "__main__":
    page_today(SITES, "fluggelaende-heute-entwurf", "Seite 2/6")
    page_today(SITES + MORE_SITES, "fluggelaende-heute-entwurf-viele", "Seite 2/8")
    page_two_days(SITES, "fluggelaende-2tage-entwurf", "Seite 3/6")
    page_two_days(SITES + MORE_SITES, "fluggelaende-2tage-entwurf-viele", "Seite 4/8")
