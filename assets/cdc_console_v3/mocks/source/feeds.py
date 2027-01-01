"""Generate the CRT image plates for the CDC design study, using only Pillow.

The three desks display the same exercise so the comparison is about the
instrument layout. All artwork is procedural, including the two camera feeds.
These are illustrations for still renders and have no connection to game code.
"""

from functools import lru_cache
from math import atan2, cos, degrees, hypot, log1p, pi, radians, sin
from random import Random

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ICE = (184, 255, 248)
MINT = (90, 244, 200)
OCHRE = (255, 188, 84)
AMBER = (255, 211, 138)
INK = (3, 18, 22)


@lru_cache(maxsize=48)
def _font(size):
    for name in ("consolab.ttf", "DejaVuSansMono-Bold.ttf"):
        try:
            return ImageFont.truetype(name, size=size)
        except OSError:
            continue
    return ImageFont.load_default(size=size)


def _text(d, position, label, size, color, anchor="lm", width=None, stroke=0):
    face = _font(max(4, round(size)))
    if width and face.getlength(label) > width:
        face = _font(max(4, int(size * width / face.getlength(label))))
    d.text(position, label, fill=color, font=face, anchor=anchor,
           stroke_width=stroke, stroke_fill=(4, 19, 24))


@lru_cache(maxsize=12)
def _falloff(size):
    return ImageChops.invert(Image.radial_gradient("L")).resize(size)


def _plate(size, center=(6, 35, 37), edge=(1, 10, 14)):
    return _tint(_falloff(size), center, edge)


def _tint(mask, light, dark):
    return Image.composite(Image.new("RGB", mask.size, light),
                           Image.new("RGB", mask.size, dark), mask)


def _halo(img, pt, size, color):
    x, y = pt
    w, h = (max(4, int(k)) for k in size)
    bounds = (round(x - w / 2), round(y - h / 2))
    region = img.crop((*bounds, bounds[0] + w, bounds[1] + h))
    fall = ImageChops.invert(Image.radial_gradient("L"))
    glow = ImageChops.multiply(fall, fall).resize((w, h))
    img.paste(ImageChops.add(region, _tint(glow, color, (0, 0, 0))), bounds)


def _between(p, q, t):
    return tuple(a * (1 - t) + b * t for a, b in zip(p, q))


def _shade(rgb, t):
    return tuple(max(0, min(round(t * v), 255)) for v in rgb)


def _phosphor(img):
    """A little bloom, with a dimmer outer edge and horizontal line structure."""
    w, h = img.size
    high = img.point(lambda v: max(0, v - 76))
    glow = high.filter(ImageFilter.GaussianBlur(max(w, h) / 180))
    img = ImageChops.add(img, glow.point(lambda v: v * .38))
    mask = _falloff(img.size).point(lambda v: min(255, 200 + .46 * v))
    return ImageChops.multiply(img, mask.convert("RGB"))


def _orbit(img, rng):
    w, h = img.size
    # A receding horizon, with the brightest ice in the light at the far limb.
    _halo(img, (w * .75, h * .47), (w, h * .9), (8, 27, 43))
    _halo(img, (w * .22, h * .78), (w, h), (57, 31, 23))
    d = ImageDraw.Draw(img)
    for _ in range(630):
        x, y = rng.randrange(w), rng.randrange(h)
        size = rng.choices((0, 1, 2), (60, 14, 1))[0]
        star = _shade((195, 208, 222), rng.uniform(.22, 1.15))
        d.rectangle((x - size, y, x + size, y + size), star)
        if size == 2:
            d.line((x, y - size * 2, x, y + size * 3), star)
    r = 2.42 * w
    cx, cy = w * 1.27, r + h * .30
    # Project the atmospheric gradient one column at a time. The upper part
    # fades out over the star field, the lower part masks it completely.
    fall = max(1, int(.13 * h))
    strip = Image.new("RGBA", (1, h + fall))
    for y in range(fall):
        strip.putpixel((0, y), (79, 176, 221, round(255 * (y / fall) ** 3)))
    for offset in range(h):
        t = min(1, offset / (.09 * h))
        c = _between((158, 230, 250), (42, 99, 145), t ** .5)
        strip.putpixel((0, fall + offset), _shade(c, .18 + .82 * (1 - offset / h) ** 3) + (255,))
    for x in range(w):
        top = cy - (r * r - (x - cx) ** 2) ** .5
        img.paste(strip, (x, round(top) - fall), strip)
    # A fragmented ice field follows the curvature of the horizon.
    for _ in range(1500):
        offset = rng.uniform(0, h * .73)
        a = radians(rng.uniform(-125, -96))
        rr = r - offset
        step = radians(rng.uniform(.12, 2.7)) / 3
        streak = [(cx + rr * cos(a + j * step), cy + rr * sin(a + j * step)) for j in range(4)]
        d.line(streak, _shade((126, 205, 230), rng.uniform(.15, 1.0) * (1 - offset / h) ** 2.7),
               rng.randrange(1, 5))
    for k in range(4):
        d.arc((cx - r - k, cy - r - k, cx + r + k, cy + r + k),
              -137, -87, _shade((200, 249, 255), 1 - .08 * k), 2)
    _halo(img, (.915 * w, .333 * h), (.74 * w, .40 * h), (100, 90, 70))
    _halo(img, (.915 * w, .333 * h), (.51 * w, .07 * h), (194, 92, 55))


def _camera(img, aux):
    """A sub-resolution return. At the seat it occupies only a few pixels."""
    w,h=img.size
    rng=Random(238)
    cx,cy=w/2,h/2
    s=min(w,h)
    if aux:
        _orbit(img,rng)
        d=ImageDraw.Draw(img)
        _text(d, (.06*w,.099*h),"AUX",.104*s,ICE,stroke=2)
        # A dim unresolved point at the top of the wide image.
        _halo(img,(.53*w,.29*h),(13,11),(115,126,147))
        d.ellipse((.53*w-1,.29*h-1,.53*w+1,.29*h+1),ICE)
        return
    # At high gain the field is narrow and the optical return has no legible hull.
    _halo(img,(.77*w,.82*h),(1.04*w,1.2*h),(12,36,47))
    _halo(img,(.11*w,.28*h),(.71*w,.7*h),(8,20,26))
    d=ImageDraw.Draw(img)
    for _ in range(24):
        x,y=rng.randrange(w),rng.randrange(h)
        tone=_shade((155,202,235),rng.uniform(.28,.79))
        d.rectangle((x-1,y-1,x+1,y+1),tone)
    for i in range(h):
        c=rng.randrange(1,7)
        if i%5==1:
            d.line((0,i,w,i),_shade((58,110,139),c*.075))
    _halo(img,(cx,cy),(.051*s,.042*s),(68,97,115))
    _halo(img,(cx,cy),(.024*s,.014*s),(112,151,184))
    d.ellipse((cx-3,cy-2,cx+3,cy+2),(242,250,255))
    # Amber corner gates and a separate, fixed etched reticle.
    thick=max(2,round(.0043*s))
    radius=.145*s
    for i in range(4):
        a=90*i
        d.arc((cx-radius,cy-radius,cx+radius,cy+radius),a+24,a+66,ICE,thick)
        u,v=cos(radians(a)),sin(radians(a))
        d.line((cx+radius*u*.5,cy+radius*v*.5,cx+radius*u*1.56,cy+radius*v*1.56),ICE,thick)
    for a in (-1,1):
        for b in (-1,1):
            x,y=cx+.04*s*a,cy+.04*s*b
            d.line(((x-a*.02*s,y),(x,y),(x,y-b*.02*s)),AMBER,thick)
    _text(d,(.5*w,.091*h),"HIGH MAG",.049*s,MINT,"mm")
    for a in (-1, 1):
        for b in (-1, 1):
            x, y = cx + w * .315 * a, cy + s * .316 * b
            d.line(((x - a * .069 * s, y), (x, y), (x, y - b * .066 * s)), AMBER, thick + 1)
        for i in range(-9, 10):
            x, y = cx + a * w * .443, cy + i * .034 * s
            d.line((x, y, x - (.043 if i % 3 == 0 else .017) * a * s, y), ICE, thick)
        d.polygon(((x - a * .072 * s, cy), (x - a * .095 * s, cy - .018 * s),
                   (x - a * .095 * s, cy + .018 * s)), AMBER)
    label = min(s * .062, w * .057)
    _text(d, (.056 * w, .09 * h), "CAM   MAIN", label, ICE, stroke=2)
    _text(d, (.944 * w, .09 * h), "01  ESCORT", label, AMBER, "rm", stroke=2)
    _text(d, (.056 * w, .90 * h), "LOCK", label, AMBER, stroke=2)
    _text(d, (.944 * w, .90 * h), "SOL  VALID", label, ICE, "rm", stroke=2)


# Echo positions in LumenProject.cpp's radar exercise. These snapshots use a
# four-second revolution and RadarSimulation.hpp's logarithmic range mapping.
_TRACKS = (
    ((6_000, 700, 8_000), (3, 0, 2)),
    ((-36_000, -600, 81_000), (1, 0, -3)),
    ((824_000, 9_000, 566_000), (-8, .5, 15)),
    ((180_000, 12_000, -320_000), (12, -1, 6)),
    ((-1_126_000, 20_000, -780_000), (-20, 1, 12)),
)
_SNAPSHOT = 24.8


def _echo(index):
    p, v = _TRACKS[index]
    # Report the last sample already back at the receiver at capture time.
    beam = atan2(p[0], p[2]) % (2 * pi)
    lag = hypot(*p) / 299_792.458
    lap = int((_SNAPSHOT - (2 * beam / pi + 2 * lag)) // 4)
    for _ in range(3):
        timestamp = 4 * lap + 2 * beam / pi + lag
        current = tuple(a + b * timestamp for a, b in zip(p, v))
        distance = hypot(*current)
        beam = atan2(current[0], current[2]) % (2 * pi)
        lag = distance / 299_792.458
    return distance, beam, _SNAPSHOT - timestamp


def _radar(img):
    w, h = img.size
    cx, cy = w / 2, h / 2
    s = min(w, h)
    r = .434 * s
    d = ImageDraw.Draw(img)
    thin = max(1, round(s * .0024))

    def point(a, radius=1):
        return cx + r * radius * sin(a), cy - r * radius * cos(a)

    def circle(radius, color, thickness):
        rr = r * radius
        d.ellipse((cx - rr, cy - rr, cx + rr, cy + rr), outline=color, width=thickness)

    def mapped(km):
        return log1p(km / 1_000) / log1p(2_000)

    angle = _SNAPSHOT * pi / 2
    for j in range(76, -1, -1):
        a = angle - radians(j)
        intensity = (1 - j / 76) ** 2
        color = tuple(round(v) for v in _between((6, 25, 30), (23, 178, 129), intensity))
        d.polygon(((cx, cy), point(a), point(a - .022)), color)

    for i in range(0, 360, 3):
        a = radians(i)
        if i % 30 == 0:
            d.line(((cx, cy), point(a)), (24, 92, 80), thin)
        d.line((point(a, 1.01), point(a, 1.078 if i % 15 == 0 else 1.038)), (73, 174, 155), thin)
    for distance in (10_000, 100_000, 1_000_000, 2_000_000):
        circle(mapped(distance), (52, 162, 141), thin)
    circle(1, (78, 216, 181), thin * 2)
    for distance, text in ((10_000, "10K"), (100_000, "100K"), (1_000_000, "1M")):
        _text(d, point(radians(191), mapped(distance)), text, s * .042, (120, 219, 200), "mm", stroke=2)
    d.line(((cx, cy), point(angle)), (159, 255, 207), thin * 2)
    d.polygon((point(0, .055), point(2.32, .048), point(-2.32, .048)), ICE)
    for i in range(5):
        distance, angle, age = _echo(i)
        x, y = point(angle, mapped(distance))
        color = ICE if i else OCHRE
        _halo(img, (x, y), (s * .122, s * .122), _shade(color, .57))
        rr = s * .014
        d.ellipse((x - rr, y - rr, x + rr, y + rr), color)
        if not i:
            k = s * .050
            d.line(((x, y - k), (x + k, y), (x, y + k), (x - k, y), (x, y - k)), AMBER, thin * 2)
            _text(d, (x + s * .008, y - s * .071), "01", s * .068, AMBER, "mm", stroke=2)
            _text(d, (x + s * .057, y), f"{age:.1f}S", s * .055, AMBER, stroke=2)
        else:
            right = x < cx
            off = s * .029 * (1 if right else -1)
            _text(d, (x + off, y), f"{age:.1f}S", s * .048, ICE, "lm" if right else "rm", stroke=2)


def _thermal(img):
    # Component boundaries remain visible even where two parts have the same heat.
    w, h = img.size
    s = min(w, h)
    d = ImageDraw.Draw(img)

    def p(x, y):
        return w / 2 + x * s, h / 2 + y * s

    def circle(x, y, r, color, edge=INK, width=.010):
        d.ellipse((p(x - r, y - r), p(x + r, y + r)), color, edge, max(2, round(width * s)))

    def box(x, y, a, b, color, width=.008):
        d.rounded_rectangle((p(x - a / 2, y - b / 2), p(x + a / 2, y + b / 2)),
                            .011 * s, color, INK, max(2, round(width * s)))

    cold, cool, tepid = (57, 58, 169), (124, 66, 185), (202, 61, 112)
    warm, hot, peak = (253, 102, 39), (255, 193, 65), (255, 241, 176)
    for sign in (-1, 1):
        box(sign * .305, .157, .096, .237, cold)
        box(sign * .305, .116, .083, .108, cool)
    circle(0, .16, .296, cold)
    circle(0, .16, .257, cool)
    for i, x in enumerate((-.16, 0, .16)):
        box(x, -.208, .083, .482, (tepid, hot, warm)[i])
        box(x, -.056, .118, .252, (cool, peak, hot)[i])
        box(x, .008, .12, .063, (tepid, hot, warm)[i])
    circle(0, .16, .2, (80, 51, 139))
    circle(0, .16, .139, tepid)
    circle(0, .16, .082, warm)
    for sign in (-1, 1):
        box(sign * .204, .159, .093, .109, warm if sign == 1 else cool)
    box(0, .326, .258, .064, cold)


def _readout(img, kind):
    w, h = img.size
    d = ImageDraw.Draw(img)
    if kind == "limit_line":
        _text(d, (w / 2, h / 2), "B2  RELOADING", h * .97, AMBER, "mm", w * .90)
        return
    if kind == "contact":
        km, bearing, age = _echo(0)
        rows = (("01", "ESCORT"), ("RNG", f"{round(km):,} KM"),
                ("BRG", f"{round(degrees(bearing)):03}°"), ("SOL", "VALID"), ("AGE", f"{age:.1f} S"))
    elif kind == "gear_setup":
        rows = (("SHIFT", "N/A"), ("BAND", "--"), ("DWELL", "--"), ("DELAY", "--"), ("RELIEF", "--"),
                ("EFFORT", "--"), ("AVOID", "--"), ("HYST", "--"))
    else:
        raise ValueError(f"Unknown mock display {kind!r}")
    dy = h * .92 / (len(rows) + .4)
    for i, (field, value) in enumerate(rows):
        y = h * .04 + dy * (i + (.55 if i == 0 else .91))
        bright = i == 0 or field == "SOL"
        sz = min(dy * (.99 if bright else .86), w * (.18 if bright else .12))
        _text(d, (.061 * w, y), field, sz, AMBER if bright else MINT, width=.32 * w)
        _text(d, (.939 * w, y), value, sz, AMBER if bright else ICE, "rm", .565 * w)
    d.line((.058 * w, h * .04 + dy * 1.26, .94 * w, h * .04 + dy * 1.26), MINT, max(1, int(h * .007)))


def draw_screen(kind, width, height, variant):
    """Return one RGB mock display in its requested aspect ratio and pixel size."""
    if width < 1 or height < 1:
        raise ValueError("Screen dimensions must be positive")
    if variant not in ("A", "B", "C"):
        raise ValueError("Expected design A, B or C")
    video = kind in ("camera_main", "camera_aux")
    scale = max(1360 if video else 720, max(width, height)) / max(width, height)
    size = max(1, round(width * scale)), max(1, round(height * scale))
    if video:
        img = _plate(size, (11, 30, 49), (3, 9, 22))
        _camera(img, kind == "camera_aux")
    elif kind.startswith("log_"):
        # Powered raster, without characters, header, cursor or simulated messages.
        img = _plate(size, (14, 64, 58), (6, 27, 31))
    else:
        img = _plate(size)
        if kind == "radar":
            _radar(img)
        elif kind == "thermal":
            _thermal(img)
        else:
            _readout(img, kind)
    img = _phosphor(img).resize((width, height), Image.Resampling.LANCZOS)
    mask = Image.new("L", (1, height), 255)
    d = ImageDraw.Draw(mask)
    for y in range(0, height, max(3, round(height / 235))):
        d.point((0, y), 217)
    return ImageChops.multiply(img, mask.resize(img.size, Image.Resampling.NEAREST).convert("RGB"))
