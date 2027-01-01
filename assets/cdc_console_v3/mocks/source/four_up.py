"""Four simultaneous views of the CDC exercise for the Kestrel seat study."""

import json
from math import degrees, hypot, atan2, radians, tan
from pathlib import Path
from random import Random

from PIL import Image, ImageChops, ImageDraw

from feeds import _TRACKS, AMBER, ICE, MINT, _echo, _halo, _phosphor, _plate, _text, draw_screen


WIDTH, HEIGHT = 950, 480
HEAD = 90
PAD = 50
RULE = (92, 184, 169)
SUBTLE = (39, 102, 100)


def _header(image, title, status, color=AMBER):
    d = ImageDraw.Draw(image)
    _text(d, (PAD, HEAD // 2), title, 55, MINT)
    _text(d, (WIDTH - PAD, HEAD // 2), status, 55, color, "rm")
    d.line((PAD, HEAD, WIDTH - PAD, HEAD), SUBTLE, 3)


def _raster(img):
    img = _phosphor(img)
    mask = Image.new("L", (1, img.height), 255)
    for y in range(1, img.height, 4):
        mask.putpixel((0, y), 220)
    return ImageChops.multiply(img, mask.resize(img.size, Image.Resampling.NEAREST).convert("RGB"))


# Framing decision for this shot. The artwork depicts a luminous point,
# not a measurement of the escort's unspecified hull dimensions.
VERTICAL_SPAN_KM = 40.0

def framing(distance_km):
    path = Path(__file__).resolve().parents[4] / 'models' / 'titan-weapon-cameras.json'
    cameras = json.loads(path.read_text(encoding='utf-8-sig'))['parts']
    cam = next(c for part in cameras.values() for c in part['cameras']
               if c['id'] == 'main_turret_r_camera_front')
    base_fov = cam['fov_deg']
    cropped_fov = 2 * atan2(VERTICAL_SPAN_KM / 2, distance_km)
    mag = tan(radians(base_fov / 2)) / tan(cropped_fov / 2)
    return base_fov, degrees(cropped_fov), mag

def _target(distance_km):
    _, _, magnification = framing(distance_km)
    pixels_per_km = (HEIGHT - HEAD) / VERTICAL_SPAN_KM
    plate = _plate((WIDTH, HEIGHT), (10, 31, 41), (2, 10, 17))
    rng = Random(101)
    d = ImageDraw.Draw(plate)
    for _ in range(70):
        x, y = rng.randrange(PAD, WIDTH - PAD), rng.randrange(HEAD + 12, HEIGHT - 12)
        v = rng.randint(25, 110)
        d.rectangle((x, y, x + 1, y + 1), (v, v + 13, v + 18))
    x, y = WIDTH // 2, (HEAD + HEIGHT) // 2
    # No resolvable silhouette. The luminous core is about two pixels in the seat render.
    _halo(plate, (x, y), (32, 28), (52, 87, 110))
    _halo(plate, (x, y), (13, 10), (115, 155, 168))
    d.ellipse((x - 3, y - 2, x + 3, y + 2), (250, 254, 255))
    for sign in (-1, 1):
        for side in (-1, 1):
            u, v = x + sign * 51, y + side * 44
            d.line(((u - sign * 24, v), (u, v), (u, v - side * 22)), AMBER, 5)
        for j in range(-3, 4):
            u = x + sign * 404
            v = y + j * 5 * pixels_per_km
            d.line((u, v, u - sign * (35 if j == 0 else 13), v), RULE, 4)
    _header(plate, "TARGET CAM", f"{magnification:.0f}× MAG")
    bar = 10 * pixels_per_km
    bx, by = 129, HEIGHT - 47
    d.line([(bx,by-11),(bx,by),(bx+bar,by),(bx+bar,by-11)], ICE, 5)
    _text(d, (bx+bar+21,by-7), "10 KM", 43, ICE)
    return _raster(plate)


def _mount():
    plate = _plate((WIDTH, HEIGHT))
    _header(plate, "MOUNT CAM", "MAIN", ICE)
    plate = _raster(plate)
    # Keep the original central image and etched sight, including its viewing angle.
    # The single-camera marginal legends are carried by the other panes here.
    feed = draw_screen("camera_main", WIDTH, 526, "A")
    field = HEIGHT - HEAD - 8
    offset = (feed.height - field) // 2
    plate.paste(feed.crop((0, offset, WIDTH, offset + field)), (0, HEAD + 8))
    return plate


def _pair(draw, y, title, value, color=ICE):
    _text(draw, (PAD, y), title, 63, MINT)
    _text(draw, (WIDTH - PAD, y), value, 76, color, "rm")


def _contact(km, bearing, age):
    plate = _plate((WIDTH, HEIGHT))
    _header(plate, "01    ESCORT", age)
    d = ImageDraw.Draw(plate)
    velocity=_TRACKS[0][1]
    _pair(d, 145, "RANGE", f"{round(km):,} KM")
    _pair(d, 234, "BEARING", f"{round(degrees(bearing)):03}°")
    _pair(d, 323, "SPEED", f"{hypot(*velocity):.2f} KM/S")
    _pair(d, 412, "COURSE", f"{degrees(atan2(velocity[0],velocity[2])):03.0f}°")
    return _raster(plate)


def _status(age):
    plate = _plate((WIDTH, HEIGHT))
    _header(plate, "SOLUTION", "VALID   " + age, ICE)
    d = ImageDraw.Draw(plate)
    _pair(d, 145, "LOCK", "SOLUTION")
    _pair(d, 234, "CHAMBER", "STABLE")
    d.line((PAD, 279, WIDTH-PAD, 279), SUBTLE, 3)
    for x, label, state, color in [(166,"01","READY",ICE),(475,"02","RELOAD",AMBER),(784,"03","READY",ICE)]:
        _text(d,(x,331), label, 61, MINT,"mm")
        _text(d,(x,412), state, 72, color,"mm")
    return _raster(plate)


def four_up():
    km, bearing, age = _echo(0)
    elapsed = f"{age:.1f} S"
    result = Image.new("RGB", (WIDTH * 2, HEIGHT * 2))
    result.paste(_target(km), (0, 0))
    result.paste(_mount(), (WIDTH, 0))
    result.paste(_contact(km, bearing, elapsed), (0, HEIGHT))
    result.paste(_status(elapsed), (WIDTH, HEIGHT))
    d = ImageDraw.Draw(result)
    d.line((0, HEIGHT, 2 * WIDTH, HEIGHT), RULE, 4)
    d.line((WIDTH, 0, WIDTH, 2 * HEIGHT), RULE, 4)
    return result


if __name__ == "__main__":
    cache = Path(__file__).resolve().parent / "cache"
    cache.mkdir(exist_ok=True)
    four_up().save(cache / "A_quad.png")
