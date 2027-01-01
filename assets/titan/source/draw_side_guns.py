"""Sheet of generation 2.8, titan-side-guns.svg: the side sets and the radiators on top. draw_blueprints.py runs it when TITAN_GEN is 2.8.

The left side, the top view, two cross-sections, the heights of the weapons and the radiators' lengthwise cut. In Portuguese, for the owner.
Alone, it also prints how much room the radiators have:  TITAN_GEN=2.8 python draw_side_guns.py
"""
import math, os
from html import escape
import fuso_layout as F

ST, B, T = F.stations(), F.blocks(), F.A + F.T
at = lambda x: F.at(ST, x)
RISE, SET = F.RADIATORS["height"], F.TRI
W, H, C = at(T)
G = (F.PDC["lift"] + F.PDC["trunnion"]) * math.sqrt(.5); PY, PZ = W - C / 2 + G, H - C / 2 + G      # a PDC on an upper edge, out of its well
STYLE = """<style>text{fill:#222;font-size:14px}.h{font-size:21px;font-weight:600}.v{font-size:16px;font-weight:600}.n{font-size:13.5px;fill:#555}.b{font-weight:600}.hull{fill:#f6f6f6;stroke:#333;stroke-width:3;stroke-linejoin:round}.in{fill:none;stroke:#999;stroke-dasharray:5 4}
.wep{fill:#eab3b3;stroke:#a33}.eng{fill:#d3e6b5;stroke:#5b7f2a}.etc{fill:#e9ebee;stroke:#aab}.gun{fill:#d9605a;stroke:#7d2420}.pack{fill:#ff7a3c;fill-opacity:.18;stroke:#c2480f;stroke-width:1.6}.fin{stroke:#c2480f;stroke-width:2.6}
.closed{stroke:#c2480f;stroke-width:1.4;stroke-dasharray:4 3;fill:#ff7a3c;fill-opacity:.12}.fan{fill:#ff7a3c;fill-opacity:.75;stroke:#c2480f}.opt{stroke:#c2480f;stroke-dasharray:3 3}.see{stroke:#2f5f9e;stroke-width:1.6;stroke-dasharray:6 4}.pdc{fill:#2f5f9e}.table{fill:#fff;stroke:#5b3fb5;stroke-width:2}.disc{fill:#fff;stroke:#5b3fb5;stroke-width:1.4}
.tri{fill:none;stroke:#7F77DD;stroke-width:1.6}.joint{fill:#5b3fb5}.well{fill:#d9d4f7;stroke:#5b3fb5;stroke-width:1.4}.icp{fill:none;stroke:#333;stroke-width:2.5}.sen{fill:#8b5a14}.buf{fill:#aee2d9;stroke:#2a8577}.cargo{fill:#e6d8c6;stroke:#9a7d55}.ammo{fill:#f5d29c;stroke:#a06a1a}.bar{fill:#333}.skin{stroke:#333;stroke-width:3}</style>"""


def both(y0, y1): return ((y0, y1), (-y1, -y0)) if y0 >= 0 else ((y0, y1),)
def look(y, z): return math.degrees(math.atan2(z - PZ, PY - y))


def room():
    """For each pack: free depth under the skin, and what limits it."""
    out = {}
    for n, xs, y0, y1 in F.RADIATORS_TOP: out[n] = min((round(at(x)[1] - F.zr(b[5])[1]), b[0]) for x in xs for b in B if b[1] - 3 < x < b[2] + 3 for u, v in both(b[3], b[4]) if min(v, y1) - max(u, y0) > .01)
    return out


def sheet(path, stamp):
    o = []; add = o.append; K1, K = .51, .36; XA, XB, LEFT, WIDE = -700, 2000, -850, 1536
    X1 = lambda x: 40 + (x - LEFT) * K1; X = lambda x: 40 + (x - XA) * K
    def rect(x0, y0, x1, y1, k): add('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" class="%s"/>' % (min(x0, x1), min(y0, y1), abs(x1 - x0), abs(y1 - y0), k))
    def poly(p, k): add('<polygon points="%s" class="%s"/>' % (" ".join("%.1f,%.1f" % q for q in p), k))
    def line(x0, y0, x1, y1, k): add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" class="%s"/>' % (x0, y0, x1, y1, k))
    def dot(x, y, r, k): add('<circle cx="%.1f" cy="%.1f" r="%.1f" class="%s"/>' % (x, y, r, k))
    def text(x, y, t, k="", a="start"): add('<text x="%.1f" y="%.1f" text-anchor="%s" class="%s">%s</text>' % (x, y, a, k, escape(t)))
    kind = lambda b: {"cargo": "cargo", "hangar": "etc"}.get(b[8]) or {"turret": "wep", "eng": "eng", "tank": "buf", "ammo": "ammo"}.get(b[7], "etc")
    text(30, 34, "Titan: armas em triângulo nos lados e radiadores em cima", "h"); text(30, 57, stamp, "n")

    # 1: the left side, so that the front stays on the left
    ZC = 130 + (H + 90) * K1; Z = lambda z: ZC - z * K1; side = [LEFT] + [q[0] for q in ST if LEFT < q[0] < XB] + [XB]; xs = [XA] + side[1:]
    text(30, 92, "Lado esquerdo da nave. Frente à esquerda. O lado direito é igual, espelhado.", "v")
    poly([(X1(x), Z(at(x)[1])) for x in side] + [(X1(x), Z(-at(x)[1])) for x in side[::-1]], "hull")
    for s in (1, -1): add('<polyline points="%s" class="in"/>' % " ".join("%.1f,%.1f" % (X1(x), Z(s * (at(x)[1] - at(x)[2]))) for x in side))
    for n, fx, *_ in F.RADIATORS_TOP:
        if n != "Turret_Outer":
            for x in fx: line(X1(x), Z(at(x)[1]), X1(x), Z(at(x)[1] + RISE), "fin")
    for x in F.PDC_X:
        if LEFT < x < XB:
            for s in (1, -1): dot(X1(x), Z(s * (at(x)[1] - at(x)[2] / 2)), 5, "pdc")
    for d in F.INTERCEPTORS: dot(X1(T + d), Z(0), 46 * K1, "icp")
    for q in F.DIRECTORS:
        if q[1] == "flank" and LEFT < q[2] < XB: dot(X1(q[2]), Z(q[3]), q[4] * K1 * .8, "sen")
    poly([(X1(T + 205 * math.cos(math.radians(45 * i + 22.5))), Z(205 * math.sin(math.radians(45 * i + 22.5)))) for i in range(8)], "gun")
    for dz in (-75, 0, 75): rect(X1(T - 150), Z(dz + 20), X1(T - 470), Z(dz - 20), "gun")
    at_ = lambda x, z, u, v: (X1(x - u), Z(z + v))            # u toward the front, v up
    def gun(x, z, k):
        g = SET[k]; r = g["radius"]
        for y in ((0,) if "apart" not in g else (g["apart"], -g["apart"])): rect(*at_(x, z, 0, y + g["bore"]), *at_(x, z, g["barrel"], y - g["bore"]), "gun")
        rect(*at_(x, z, -r, r * .85), *at_(x, z, r, -r * .85), "gun")
    for (x, z), mix in zip(SET["at"], SET["mix"]):
        dot(X1(x), Z(z), SET["table"] * K1, "table"); J = F.joints(); J = [(v, -u) for u, v in J] if mix == 2 else J      # one of 2 and one of 1: the turntable a quarter turn round
        if mix == 3: gun(x - SET["three"]["forward"] * .3, z, "three")
        elif mix == 2: gun(x - J[0][0], z + J[0][1], "one"); gun(x, z + (J[1][1] + J[2][1]) / 2, "two")
        else: [gun(x - u, z + v, "one") for u, v in J]
        poly([at_(x, z, u, v) for u, v in J], "tri")
        for u, v in J: dot(*at_(x, z, u, v), 10 * K1, "joint")
        text(X1(x), Z(z) + SET["table"] * K1 + 17, {3: "arma de 3", 2: "uma de 2 e uma de 1", 1: "três de 1"}[mix], "b", "middle")
    text(X1(T), Z(-225) + 14, "torreta central", "b", "middle"); text(X1(420), Z(64), "interceptadores", "n", "middle"); text(X1(1780), Z(64), "interceptadores", "n", "middle")
    for x, t in ((-475, "radiador do canhão de cima"), (T, "radiadores das torretas"), (1825, "radiador da arma traseira")): text(X1(x), Z(H + RISE) - 8, t, "n", "middle")

    # 2: from above
    y0 = Z(-H) + 60; C2 = y0 + 40 + 950 * K; Y = lambda y: C2 - y * K; text(30, y0, "Vista de cima, com os poços dos conjuntos dentro do casco", "v")
    poly([(X(x), Y(at(x)[0])) for x in xs] + [(X(x), Y(-at(x)[0])) for x in xs[::-1]], "hull")
    for b in sorted(B, key=lambda b: F.zr(b[5])[1]):
        if b[2] > XA and b[1] < XB and b[0].split("__")[0] in ("Turret_Well", "Water_Belt_Front", "Water_Belt_Back", "Citadel_Hold_Front", "Magazine_Front", "Magazine_Top_Gun", "Water_Reserve_Top"):
            for u, v in both(b[3], b[4]): rect(X(b[1]), Y(u), X(b[2]), Y(v), kind(b))
    for (x, z), w in zip(SET["at"], F.wells()):
        for s in (1, -1): rect(X(w[0]), Y(s * w[2]), X(w[1]), Y(s * W), "well"); rect(X(x - 58), Y(s * W), X(x + 58), Y(s * (W + 78)), "gun")
    for s in (1, -1): rect(X(T - 205), Y(s * W), X(T + 205), Y(s * (W + 95)), "gun")
    for n, fx, u0, u1 in F.RADIATORS_TOP:
        for u, v in both(u0, u1):
            rect(X(fx[0] - 20), Y(u), X(fx[-1] + 20), Y(v), "pack")
            for x in fx: line(X(x), Y(u), X(x), Y(v), "fin")
    r = F.RESERVE; [text(X((r[0] + r[1]) / 2), Y(s * 700) + 5, "água nova", "n", "middle") for s in (1, -1)]; text(X(150), Y(0) + 5, "meio da nave", "n", "middle"); tx = X(XB) + 45
    for i, (t, k) in enumerate((("Como ler", "v"), ("Roxo: os poços dos conjuntos, com 250 m de fundo.", ""), ("Laranja: os radiadores, que entram no casco.", ""), ("Verde-água: o cinturão de água e os tanques novos.", ""), ("Bege e amarelo: carga e munição atrás dos poços.", ""), ("Pontos azuis: PDCs. Marrons: sensores de mira.", ""), ("", ""),
                                ("Como as armas giram", "v"), ("• A de 3 gira junto com a turntable.", ""), ("• A de 2 e a de 1 têm também o próprio giro.", ""), ("• A de 2 fica mais alta: o cano passa por cima da de 1.", ""), ("• O cano da de 1 passa por baixo da ponte da de 2.", ""), ("• Três de 1 ficam em três alturas, pelo mesmo motivo.", ""))):
        text(tx, y0 + 60 + 26 * i, t, k)

    # 3: two cross-sections, seen from behind
    y1 = Y(-W) + 92; ZL = y1 + 50 + (H + RISE) * K; z_ = lambda z: ZL - z * K
    for x, mid, name in ((SET["at"][2][0] + 20, 40 + 1010 * K, "Corte no terceiro conjunto, visto de trás"), (T, 40 + 3100 * K, "Corte no meio das torretas centrais, visto de trás")):
        q = lambda y: mid + y * K; w, h, c = at(x); octo = lambda w, h, c: [(q(a), z_(b)) for a, b in ((w, h - c), (w - c, h), (c - w, h), (-w, h - c), (-w, c - h), (c - w, -h), (w - c, -h), (w, c - h))]
        text(q(-1000), y1, name, "v"); poly(octo(w, h, c), "hull"); poly(octo(*F.inner(x)), "in")
        for b in B:
            if b[1] < x < b[2] and not b[0].startswith("Side_Gun_Well"):
                for u, v in both(b[3], b[4]): rect(q(u), z_(F.zr(b[5])[0]), q(v), z_(F.zr(b[5])[1]), kind(b))
        for s in (1, -1):
            if x == T:
                poly([(q(s * 920), z_(205)), (q(s * 1010), z_(150)), (q(s * 1010), z_(-150)), (q(s * 920), z_(-205))], "gun")
                for n, _, u, v in F.RADIATORS_TOP[:2]: rect(q(s * u), z_(h), q(s * v), z_(h + RISE), "fan"); rect(q(s * u), z_(h), q(s * v), z_(h - RISE), "closed")
                for sz in (1, -1): dot(q(s * PY), z_(sz * PZ), 5, "pdc")
            else:
                z = SET["at"][2][1]; g = SET["three"]; w0 = F.wells()[2]; f0 = w - SET["floor"]; rect(q(s * w0[2]), z_(w0[4]), q(s * w), z_(w0[5]), "well"); rect(q(s * f0), z_(z - SET["table"]), q(s * (f0 + SET["thick"])), z_(z + SET["table"]), "table")
                for v in (0, 52, -52): rect(q(s * (f0 + SET["thick"])), z_(z + v - 8), q(s * (w + 8)), z_(z + v + 8), "joint")
                rect(q(s * (w + g["base"])), z_(z - g["radius"]), q(s * (w + g["top"])), z_(z + g["radius"]), "gun")
        if x == T:
            text(q(600), z_(-20), "torreta", "n", "middle"); text(q(-600), z_(-20), "torreta", "n", "middle"); a = math.radians(look(w - c, h)); line(q(PY), z_(PZ), q(PY - 330), z_(PZ + 330 * math.tan(a)), "see")
        else: text(q(-1000), y1 + 22, "Turntable no fundo, hardpoints em cima dela, arma do lado de fora.", "n"); [text(q(s * 685), z_(-152) + 5, "carga", "n", "middle") for s in (1, -1)]

    # 4: the heights, on one side of the hull, the skin as the ground
    y2 = z_(-H) + 78; KH = 1.25; GR = y2 + 40 + 96 * KH; up = lambda z: GR - z * KH; f0 = SET["thick"] - SET["floor"]
    text(30, y2, "Alturas das armas para fora do casco", "v"); text(30, y2 + 22, "O casco é o chão. Pontilhado: por onde o cano passa quando a arma vira para o outro lado.", "n")
    d = 1.5 * SET["joints"]                                   # from the weapon of 1 to the middle of the weapon of 2, as in the 3D model
    def side_gun(cx, k, more=0, dirs=(1, -1), post=()):
        g = SET[k]; low = g["base"] + more; r = g["radius"]; r = r * .8; ax = g["axis"] + more
        for p in post: rect(cx + (p - 8) * KH, up(low), cx + (p + 8) * KH, GR + 16, "joint")
        for j, s in enumerate(dirs): rect(cx, up(ax + g["bore"]), cx + s * g["barrel"] * KH, up(ax - g["bore"]), "gun" if j == 0 else "opt\" fill=\"none")
        if "bridge" in g: rect(cx - 14 * KH, up(g["base"]), cx + 14 * KH, up(g["base"] + g["bridge"]), "etc")
        rect(cx - r * KH, up(low + g.get("bridge", 0)), cx + r * KH, up(g["top"] + more), "gun")
    line(40, GR, WIDE - 40, GR, "skin"); a = 300; side_gun(a, "one", 0, (1, -1), (0,)); side_gun(a + d * KH, "two", 0, (-1, 1), (0,)); text(a + d * KH / 2, GR + 40, "uma de 2 e uma de 1", "b", "middle")
    b_ = 830; [side_gun(b_ + p * KH, "one", SET["one"]["step"] * i, (1,) if i < 2 else (-1,), (0,)) for i, p in enumerate((-104, 0, 104))]; text(b_, GR + 40, "três de 1, em três alturas", "b", "middle")
    c_ = 1230; g = SET["three"]; [poly([(c_ + p * KH - 8, GR + 16), (c_ + p * KH + 8, GR + 16), (c_ + (p * .6 + 20) * KH + 8, up(g["base"])), (c_ + (p * .6 + 20) * KH - 8, up(g["base"]))], "joint") for p in (-52, 0, 52)]; side_gun(c_ + 20 * KH, "three", 0, (1,)); text(c_, GR + 40, "arma de 3, inclinada para a frente", "b", "middle")

    # 5: lengthwise, the radiators beside the big guns
    y3 = GR + 92; ZQ = y3 + 30 + 640 * K; q_ = lambda z: ZQ - z * K; XC, XD = -1350, 2750; Xl = lambda x: 40 + (x - XC) * K * .985; xs = [XC] + [q[0] for q in ST if XC < q[0] < XD] + [XD]
    text(30, y3, "Corte ao longo da nave, 150 m à direita do meio. Só a metade de cima.", "v"); poly([(Xl(x), q_(at(x)[1])) for x in xs] + [(Xl(XD), q_(-60)), (Xl(XC), q_(-60))], "hull")
    for b in B:
        a0, a1 = max(b[1], XC), min(b[2], XD); lo, hi = F.zr(b[5])
        if a0 < a1 and any(u < 150 < v for u, v in both(b[3], b[4])) and hi > -60: rect(Xl(a0), q_(max(lo, -60)), Xl(a1), q_(hi), kind(b))
    for g in F.GUNS:
        s = g["s"]; x, z, _ = F.top_gun_poses(g)["open"]; poly([(Xl(x + s * q[0]), q_(z + q[2])) for q in g["hood"]], "gun"); rect(Xl(max(XC, min(XD, x - s * 900))), q_(z + 15), Xl(x - s * 170), q_(z - 15), "gun")
    for n, fx, u, v in F.RADIATORS_TOP:
        for x in fx:
            t = at(x)[1]
            if u < 150 < v: line(Xl(x), q_(t), Xl(x), q_(t + RISE), "fin"); line(Xl(x), q_(t), Xl(x), q_(t - RISE), "closed")
            elif n == "Turret_Inner": line(Xl(x), q_(t), Xl(x), q_(t + RISE), "opt")
    for x, t in ((-475, "canhão de cima"), (1825, "arma traseira"), (T, "torretas (mais para o lado)")): text(Xl(x), q_(H + RISE) - 9, t, "b" if x != T else "n", "middle")
    text(Xl(-270), q_(300), "bateria A", "n", "middle"); text(Xl(1650), q_(298), "resfriamento", "n", "middle")
    end = q_(-60) + 34; rect(40, end, 40 + 500 * K, end + 5, "bar"); text(50 + 500 * K, end + 8, "500 m (vista de cima e cortes)", "n"); tall = int(end + 34)
    open(path, "w", encoding="utf-8", newline="\n").write('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %d %d" width="%d" height="%d" font-family="Segoe UI, Arial, sans-serif">\n<title>Titan 2.8: armas em triângulo nos lados e radiadores em cima</title>\n%s\n<rect width="%d" height="%d" fill="#fff"/>\n%s\n</svg>\n' % (WIDE, tall, WIDE, tall, STYLE, WIDE, tall, "\n".join(o)))


if __name__ == "__main__":
    print("free depth for a fin of %d m:" % RISE, room()); print("a PDC on an upper edge sees across the top from %.0f degrees up; over the outer fins, %.0f" % (look(W - C, H), look(680, H + RISE)))
