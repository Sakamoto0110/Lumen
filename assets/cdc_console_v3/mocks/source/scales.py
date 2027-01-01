"""Print Kestrel scale plates. The moving hands are separate meshes."""

from functools import lru_cache
from math import cos, radians, sin

from PIL import Image, ImageDraw, ImageFont

from art import DIALS, OUT


GRAPHITE = "#0D1418"
CREAM = "#FFF0C9"
SECONDARY = "#DBE5DE"
CENTER = 480
# Each entry gives a printed interval and the number of subdivisions within it.
GRADUATIONS = {
    (-180, 180): (90, 6), (-90, 90): (45, 5), (0, 100): (20, 4),
    (0, 150): (30, 6), (0, 200): (50, 5), (0, 800): (200, 4),
}


@lru_cache(maxsize=8)
def _font(size):
    return ImageFont.truetype("C:/Windows/Fonts/arialbd.ttf", size)


def _print(plate, text, center, size, max_width, color=CREAM):
    """Keep cap height constant even for the longest dial legends."""
    face = _font(size)
    left, top, right, bottom = face.getbbox(text)
    mask = Image.new("L", (right - left, bottom - top))
    ImageDraw.Draw(mask).text((-left, -top), text, fill=255, font=face)
    if mask.width > max_width:
        mask = mask.resize((max_width, mask.height), Image.Resampling.LANCZOS)
    x = round(center[0] - mask.width / 2)
    y = round(center[1] - mask.height / 2)
    plate.paste(color, (x, y, x + mask.width, y + mask.height), mask)


def _polar(angle, radius):
    return CENTER + radius * sin(radians(angle)), CENTER - radius * cos(radians(angle))


def face(name):
    limits = DIALS[name]
    low, high = limits
    step, subdivisions = GRADUATIONS[limits]
    divisions = (high - low) // step
    plate = Image.new("RGB", (2 * CENTER, 2 * CENTER), GRAPHITE)
    d = ImageDraw.Draw(plate)
    d.arc((28, 28, 932, 932), -225, 45, CREAM, 9)
    for index in range(divisions * subdivisions + 1):
        angle = -135 + 270 * index / (divisions * subdivisions)
        major = index % subdivisions == 0
        middle = index % subdivisions == subdivisions / 2
        length = 80 if major else 54 if middle else 35
        width = 25 if major else 15 if middle else 11
        d.line((_polar(angle, 451), _polar(angle, 451 - length)), CREAM, width)
        if major:
            value = low + step * (index // subdivisions)
            radius = 258 if abs(angle) == 135 else 272
            _print(plate, str(value), _polar(angle, radius), 112, 179)

    label = name.removesuffix(" °C")
    if name in ("TRAVERSE", "ELEV"):
        unit = "DEG"
    elif label in ("TEMP", "MOTOR", "OIL", "BUS", "LOOP"):
        unit = "°C"
    else:
        unit = "%"
    _print(plate, label, (CENTER, 768), 106, 404, SECONDARY)
    _print(plate, unit, (CENTER, 862), 88, 180)
    return plate.resize((384, 384), Image.Resampling.LANCZOS)


def _mk4_face(name, limits):
    """Outer digits clear a hand whose pivot-to-tip length is 0.52 texture radii."""
    low, high = limits
    step, subdivisions = (50, 5) if limits == (0, 300) else GRADUATIONS[limits]
    count = (high - low) // step * subdivisions
    plate = Image.new("RGB", (2 * CENTER, 2 * CENTER), GRAPHITE)
    d = ImageDraw.Draw(plate)
    rim = 264
    d.arc((CENTER - rim, CENTER - rim, CENTER + rim, CENTER + rim), -225, 45, CREAM, 8)
    for index in range(count + 1):
        angle = -135 + 270 * index / count
        major = index % subdivisions == 0
        halfway = index % subdivisions == subdivisions / 2
        length = 72 if major else 48 if halfway else 32
        width = 23 if major else 15 if halfway else 10
        d.line((_polar(angle, rim), _polar(angle, rim - length)), CREAM, width)
        if major:
            value = low + step * (index // subdivisions)
            _print(plate, str(value), _polar(angle, 368), 118, 160)

    # The printed legend and unit sit between the two ends of the sweep.
    label = name.removesuffix(" °C")
    if name in ("TRAVERSE", "ELEV"):
        unit = "DEG"
    elif label in ("TEMP", "MOTOR", "OIL", "BUS", "LOOP"):
        unit = "°C"
    else:
        unit = "%"
    _print(plate, label, (CENTER, 787), 111, 317, SECONDARY)
    _print(plate, unit, (CENTER, 875), 86, 177)
    return plate.resize((384, 384), Image.Resampling.LANCZOS)


def mk4_faces():
    """Bake only the sixteen Mk IV textures, leaving the earlier dials intact."""
    dials = {**DIALS, "TEMP": (0, 300), "LOOP °C": (0, 100), "HYD": (0, 100)}
    for index, (name, limits) in enumerate(dials.items()):
        _mk4_face(name, limits).save(OUT / f"T_meter{index}.png")


if __name__ == "__main__":
    for index, name in enumerate(DIALS):
        face(name).save(OUT / f"R_meter{index}.png")
