# Copyright 2026 NWChemEx-Project
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
"""What the scripts which draw the diagrams share.

This is not a script. To redraw a diagram, run the script named after it, e.g.,
``draw_concepts_diagram.py``. The diagrams use the symbols in ``ICONS`` and the
colors in ``STAGES``, so a piece looks the same in each. If you change
something here, rerun every ``draw_*.py`` script.

Each diagram is laid out as HTML, which macOS's Quick Look (``qlmanage``)
renders to a PNG, so PNGs can only be made on macOS. With ``--html`` a script
writes the HTML instead, which any browser can open. The two fonts are
downloaded from Google Fonts (Open Font License).
"""

import argparse
import math
import pathlib
import subprocess
import tempfile
import urllib.request

from PIL import Image, ImageChops, ImageFont

HERE = pathlib.Path(__file__).resolve().parent
FONT_URL = (
    "https://raw.githubusercontent.com/google/fonts/"
    "d50d12f162efc7bde4ce60f64b03949c56c9f317/ofl/"
)
FONTS = {
    "Caveat Brush": "caveatbrush/CaveatBrush-Regular.ttf",  # names
    "Patrick Hand": "patrickhand/PatrickHand-Regular.ttf",  # labels
}

INK = "#23262f"
NAME_FONT = "font-family: 'Caveat Brush', cursive"

# The stage at which a piece is made: label, fill, and shadow
STAGES = {
    "distribution": ("Distribution", "#ffe07a", "#d9ae2b"),
    "import": ("Import", "#9ed3ff", "#5597cf"),
    "configuration": ("Configuration", "#a8ebb0", "#5bb06a"),
    "execution": ("Execution", "#ffb3b0", "#d9716d"),
    "any": ("Any stage", "#e6e8ef", "#a9adbb"),
}

# Border radii which make the boxes look drawn by hand
WOBBLES = [
    "255px 18px 225px 18px/18px 225px 18px 255px",
    "18px 225px 18px 255px/255px 18px 225px 18px",
    "225px 20px 255px 16px/16px 255px 20px 225px",
]

W = 'fill="#ffffff"'
DOT = f'fill="{INK}"'

# The symbol of each piece, drawn on a 40 x 40 grid
ICONS = {
    "plugin": f"""<path d="M14 5v8M26 5v8"/>
        <path {W} d="M9 13h22v7c0 7-5 10-11 10S9 27 9 20z"/>
        <path d="M20 30v7"/>""",
    "module manager": f"""<path {W} d="M5 8h13l3 4h14v21H5z"/>
        <path d="M11 20h18M11 26h12"/>""",
    "variant": f"""<rect {W} x="5" y="11" width="21" height="24" rx="3"/>
        <rect {W} x="13" y="5" width="21" height="24" rx="3"/>
        <path d="M18 17h11M23.5 11.5v11"/>""",
    "module graph": f"""<path d="M20 11L9 28M20 11l11 17M12 31h16"/>
        <circle {W} cx="20" cy="9" r="5.5"/>
        <circle {W} cx="9" cy="31" r="5.5"/>
        <circle {W} cx="31" cy="31" r="5.5"/>""",
    "module": f"""<path {W} d="M20 4l15 8v16l-15 8-15-8V12z"/>
        <path d="M5 12l15 8 15-8M20 20v16"/>""",
    "driver": f"""<circle {W} cx="20" cy="20" r="15"/>
        <circle cx="20" cy="20" r="4.5"/>
        <path d="M5.5 17l10 2M34.5 17l-10 2M20 24.5V35"/>""",
    "overlay": f"""<path {W} d="M20 17l16 8-16 9-16-9z"/>
        <path {W} d="M20 6l16 8-16 9-16-9z"/>""",
    "module implementation": f"""
        <rect {W} x="4" y="6" width="32" height="28" rx="4"/>
        <path d="M15 14l-6 6 6 6M25 14l6 6-6 6"/>""",
    "constant module": f"""
        <rect {W} x="7" y="17" width="26" height="19" rx="4"/>
        <path d="M12 17v-4a8 8 0 0 1 16 0v4M20 24v5"/>""",
    "binding": f"""<path {W} d="M5 21L20 6h14v14L19 35z"/>
        <circle cx="27.5" cy="12.5" r="2.6"/>
        <path d="M14 21l6 6M18 17l6 6"/>""",
    "property type": f"""<path {W} d="M9 4h16l7 7v25H9z"/>
        <path d="M14 17h12M14 23h12M14 29h7"/>""",
    "variable": f"""<rect {W} x="5" y="8" width="30" height="24" rx="4"/>
        <path d="M15 15l10 11M25 15L15 26"/>""",
    "path": f"""<path d="M7 34c0-12 16-5 16-15"/>
        <path {W} d="M23 21c-6-7-8-9-8-12a8 8 0 0 1 16 0c0 3-2 5-8 12z"/>
        <circle cx="23" cy="9.5" r="2"/>""",
}
ICONS["driver implementation"] = ICONS["driver"]

BODY = "M18 98c0-24 14-32 32-32s32 8 32 32z"
FACE = f"""<circle cx="42" cy="38" r="2.6" {DOT}/>
    <circle cx="58" cy="38" r="2.6" {DOT}/><path d="M42 47q8 8 16 0"/>"""

# The character of each actor, drawn on a 100 x 100 grid
CHARACTERS = {
    "Developer": f"""<path fill="#7cc4ff" d="{BODY}"/>
        <circle fill="#f3c9a5" cx="50" cy="40" r="25"/>
        <path fill="#5b3a29" d="M25 36C24 16 38 9 51 11c16-3 26 9 24 25-7-3-10
            -8-12-12-10 7-26 5-38 12z"/>
        <circle {W} cx="41" cy="39" r="7.5"/>
        <circle {W} cx="59" cy="39" r="7.5"/>
        <path d="M48.5 39h3M44 53q6 5 12 0"/>
        <circle cx="41" cy="39" r="1.8" {DOT}/>
        <circle cx="59" cy="39" r="1.8" {DOT}/>
        <path fill="#cfd4e2" d="M27 74h46l4 22H23z"/>
        <path d="M45 82l-5 4 5 4M55 82l5 4-5 4"/>""",
    "User": f"""<path {W} d="{BODY}"/>
        <path fill="#ffb3b0" d="M42 67l8 14 8-14z"/>
        <circle fill="#a9714b" cx="50" cy="40" r="25"/>
        <path {DOT} d="M25 34c-6-8 1-17 9-15 3-10 15-11 20-6 9-4 17 2 16 10 7 2
            8 9 4 13-9-8-34-9-49-2z"/>{FACE}
        <path fill="#a8ebb0" d="M75 66v10l-10 17c-2 4 0 5 3 5h22c3 0 5-1 3-5
            L83 76V66z"/>
        <path d="M72 66h14M71 87h16"/>""",
    "Framework": f"""<path d="M50 14V5"/>
        <circle fill="#ffb3b0" cx="50" cy="6" r="4.5"/>
        <rect fill="#c9d6ee" x="22" y="15" width="56" height="44" rx="11"/>
        <path d="M17 30v14M83 30v14"/>
        <circle {W} cx="39" cy="33" r="7"/><circle {W} cx="61" cy="33" r="7"/>
        <circle cx="40" cy="34" r="2.4" {DOT}/>
        <circle cx="60" cy="34" r="2.4" {DOT}/>
        <path d="M39 48h22M46 45v6M54 45v6"/>
        <rect fill="#9ed3ff" x="28" y="66" width="44" height="32" rx="7"/>
        <circle fill="#ffe07a" cx="50" cy="81" r="7"/>
        <path d="M28 74q-13 2-14 15M72 74q13 2 14 15"/>""",
    "Driver": f"""<path fill="#a8ebb0" d="{BODY}"/>
        <circle fill="#e0a77c" cx="50" cy="40" r="25"/>{FACE}
        <path fill="#e4574f" d="M25 31c0-15 11-22 25-22s25 7 25 22z"/>
        <path fill="#b93f39" d="M46 31c12-4 32-3 41 3-10 3-30 2-41-3z"/>
        <circle {W} cx="50" cy="83" r="15"/>
        <circle cx="50" cy="83" r="4" {DOT}/>
        <path d="M35 82h11M54 82h11M50 87v11"/>""",
}

GAP = 9  # Between a box and the arrows which touch it
SHADOW = 3  # Extra gap on the sides which have the shadow


def place(x, y, style, content=""):
    """Returns content in an absolutely positioned div."""
    return (
        f'<div style="position: absolute; left: {x:g}px; top: {y:g}px; '
        f'{style}">{content}</div>'
    )


def drawing(content, size, grid, width):
    """Returns an SVG of line art."""
    return (
        f'<svg width="{size}" height="{size}" viewBox="0 0 {grid} {grid}" '
        f'style="flex: none; fill: none; stroke: {INK}; '
        f"stroke-width: {width}; stroke-linecap: round; "
        f'stroke-linejoin: round">{content}</svg>'
    )


class Diagram:
    """Collects the elements of one diagram; positions are in px."""

    def __init__(self, width, height, fonts):
        self.width, self.height = width, height
        self.name_font = ImageFont.truetype(str(fonts["Caveat Brush"]), 30)
        self.label_font = ImageFont.truetype(str(fonts["Patrick Hand"]), 25)
        self.boxes = {}  # name: (center x, center y, width, height)
        self.labels = []  # (left, top, width, height, text, arrow's points)
        self.arrow_html, self.box_html, self.label_html = [], [], []

    def _wobble(self):
        return WOBBLES[len(self.box_html) % len(WOBBLES)]

    def card(self, name, stage, x, y, width=210, height=124):
        """Draws a piece centered on (x, y). A newline splits the name."""
        lines = name.split("\n")
        key = " ".join(lines)
        self.boxes[key] = (x, y, width, height)
        if max(map(self.name_font.getlength, lines)) > width - 20:
            print(f"warning: the name {key!r} is too wide for its box")
        icon_size, gap = (44, 6) if len(lines) == 1 else (34, 2)
        icon = drawing(ICONS[key.lower()], icon_size, 40, 2.6)
        _, fill, shadow = STAGES[stage]
        style = (
            f"width: {width}px; height: {height}px; box-sizing: border-box; "
            "padding: 6px; display: flex; flex-direction: column; "
            f"align-items: center; justify-content: center; gap: {gap}px; "
            f"text-align: center; background: {fill}; "
            f"border: 3px solid {INK}; border-radius: {self._wobble()}; "
            f"box-shadow: 5px 6px 0 {shadow}; {NAME_FONT}; "
            "font-size: 30px; line-height: 30px"
        )
        text = f"<span>{'<br>'.join(lines)}</span>"
        self.box_html.append(
            place(x - width / 2, y - height / 2, style, icon + text)
        )

    def actor(self, name, x, y, width, height=120):
        """Draws an actor's bar, with its top left corner at (x, y)."""
        style = (
            f"width: {width}px; height: {height}px; box-sizing: border-box; "
            "padding: 6px 24px; display: flex; align-items: center; "
            f"gap: 20px; background: #f4f5f9; border: 3px solid {INK}; "
            f"border-radius: {self._wobble()}; "
            f"box-shadow: 5px 6px 0 #a9adbb; {NAME_FONT}; "
            "font-size: 44px; line-height: 48px"
        )
        character = drawing(CHARACTERS[name], 100, 100, 3)
        self.box_html.append(
            place(x, y, style, f"{character}<span>{name}</span>")
        )

    def legend(self, x, y, stages):
        """Draws the key to the colors, three stages per row."""
        style = f"{NAME_FONT}; font-size: 30px; line-height: 34px"
        self.label_html.append(place(x, y, style, "Made at:"))
        for i, stage in enumerate(stages):
            label, fill, _ = STAGES[stage]
            left, top = x + (i % 3) * 180, y + 50 + (i // 3) * 46
            style = (
                "width: 34px; height: 28px; box-sizing: border-box; "
                f"background: {fill}; border: 3px solid {INK}; "
                "border-radius: 9px 5px 10px 6px"
            )
            self.box_html.append(place(left, top, style))
            style = "white-space: nowrap; font-size: 25px; line-height: 26px"
            self.label_html.append(place(left + 43, top + 1, style, label))

    def side(self, name, side, offset=0):
        """Returns a point beside a box, offset px from the side's middle."""
        x, y, w, h = self.boxes[name]
        return {
            "left": (x - w / 2 - GAP, y + offset),
            "right": (x + w / 2 + GAP + SHADOW, y + offset),
            "top": (x + offset, y - h / 2 - GAP),
            "bottom": (x + offset, y + h / 2 + GAP + SHADOW),
        }[side]

    def arrow(self, tail, tip, text, bow=10, below=0):
        """Draws a labeled arrow, whose middle is bow px off a straight line.

        The label is on the arrow, or below px under it.
        """
        (x1, y1), (x2, y2) = tail, tip
        length = math.hypot(x2 - x1, y2 - y1)
        # The control point of a quadratic Bezier curve
        cx = (x1 + x2) / 2 - (y2 - y1) / length * bow * 2
        cy = (y1 + y2) / 2 + (x2 - x1) / length * bow * 2
        # The line stops 6 px before the tip, under the arrow's head
        rest = math.hypot(x2 - cx, y2 - cy)
        ex, ey = x2 - (x2 - cx) / rest * 6, y2 - (y2 - cy) / rest * 6
        head = f"head{len(self.arrow_html)}"
        self.arrow_html.append(
            f'<svg width="{self.width}" height="{self.height}" '
            'style="position: absolute; left: 0; top: 0; fill: none; '
            f'stroke: {INK}; stroke-width: 3; stroke-linecap: round">'
            f'<defs><marker id="{head}" orient="auto" markerWidth="5" '
            'markerHeight="5" refX="2" refY="2" overflow="visible">'
            f'<path d="M0 0L4 2L0 4Z" fill="{INK}" stroke="none"/>'
            f'</marker></defs><path d="M{x1:.1f} {y1:.1f}'
            f'Q{cx:.1f} {cy:.1f} {ex:.1f} {ey:.1f}" '
            f'marker-end="url(#{head})"/></svg>'
        )
        points = []
        for i in range(61):
            t = i / 60
            a, b, c = (1 - t) ** 2, 2 * t * (1 - t), t**2
            points.append((a * x1 + b * cx + c * x2, a * y1 + b * cy + c * y2))
        lines = text.split("\n")
        width = math.ceil(max(map(self.label_font.getlength, lines))) + 14
        height = 26 * len(lines) + 4
        left = points[30][0] - width / 2
        top = points[30][1] - height / 2 + below
        self.labels.append((left, top, width, height, text, points))
        style = (
            f"width: {width}px; padding: 2px 0; text-align: center; "
            "white-space: nowrap; background: #ffffff; font-size: 25px; "
            "line-height: 26px"
        )
        self.label_html.append(
            place(round(left), round(top), style, "<br>".join(lines))
        )

    def check(self):
        """Prints a warning for everything which collides."""

        def overlap(a, b):
            return (
                a[0] < b[0] + b[2]
                and b[0] < a[0] + a[2]
                and a[1] < b[1] + b[3]
                and b[1] < a[1] + a[3]
            )

        boxes = {
            name: (x - w / 2, y - h / 2, w, h)
            for name, (x, y, w, h) in self.boxes.items()
        }
        for i, label in enumerate(self.labels):
            text, points = " ".join(label[4].split("\n")), label[5]
            for name, box in boxes.items():
                if overlap(label, box):
                    print(f"warning: label {text!r} is on box {name!r}")
                if any(overlap((x, y, 0, 0), box) for x, y in points):
                    print(f"warning: arrow {text!r} crosses box {name!r}")
            for j, other in enumerate(self.labels):
                if i < j and overlap(label, other):
                    print(f"warning: labels {text!r} and {other[4]!r} overlap")
                on_label = (overlap((*p, 0, 0), label) for p in other[5])
                if i != j and any(on_label):
                    print(f"warning: arrow {other[4]!r} crosses {text!r}")

    def html(self, fonts, zoom=1.0):
        """Returns the diagram as a web page."""
        faces = "".join(
            f"@font-face {{font-family: '{name}'; src: url({path.as_uri()})}}"
            for name, path in fonts.items()
        )
        # Later elements are drawn on top of earlier ones
        content = "\n".join(self.arrow_html + self.box_html + self.label_html)
        return (
            '<!doctype html><meta charset="utf-8">'
            f"<style>{faces} body {{margin: 0; zoom: {zoom}}}</style>"
            f'<div style="position: relative; width: {self.width}px; '
            f"height: {self.height}px; background: #ffffff; color: {INK}; "
            f"font-family: 'Patrick Hand', cursive\">\n{content}\n</div>\n"
        )


def write_png(diagram, fonts, output, scratch):
    """Renders the diagram at about twice its size, and trims the margins."""
    page = scratch / f"{output.stem}.html"
    # Quick Look shows a page in a small square window, so shrink the page to
    # fit, and make up for it with the size of the image.
    page.write_text(diagram.html(fonts, zoom=0.42), encoding="utf-8")
    subprocess.run(
        ["qlmanage", "-t", "-s", "5000", "-o", str(scratch), str(page)],
        check=True,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    image = Image.open(scratch / f"{page.name}.png").convert("RGB")
    white = Image.new("RGB", image.size, "#ffffff")
    left, top, right, bottom = ImageChops.difference(image, white).getbbox()
    margin = 48
    image = image.crop(
        (
            max(0, left - margin),
            max(0, top - margin),
            right + margin,
            bottom + margin,
        )
    )
    image = image.quantize(256, dither=Image.Dither.NONE)
    image.save(output, optimize=True)


def main(name, draw):
    """Runs the script which draws one diagram.

    ``draw`` takes the fonts and returns the ``Diagram`` to write to
    ``name``.png.
    """
    parser = argparse.ArgumentParser(description=f"Draws {name}.png.")
    parser.add_argument(
        "--output",
        type=pathlib.Path,
        default=HERE,
        help="the folder to write to (default: the script's folder)",
    )
    parser.add_argument(
        "--html",
        action="store_true",
        help="write HTML and the fonts it uses, instead of a PNG",
    )
    args = parser.parse_args()
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory() as folder:
        scratch = pathlib.Path(folder).resolve()
        fonts = {}
        for font, url in FONTS.items():
            fonts[font] = (output if args.html else scratch) / url.split("/")[
                1
            ]
            urllib.request.urlretrieve(FONT_URL + url, fonts[font])
        diagram = draw(fonts)
        diagram.check()
        if args.html:
            page = output / f"{name}.html"
            page.write_text(diagram.html(fonts), encoding="utf-8")
        else:
            write_png(diagram, fonts, output / f"{name}.png", scratch)
