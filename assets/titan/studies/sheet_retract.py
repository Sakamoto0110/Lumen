"""Puts renders/study_retract/ together into renders/study_retract.png. Run study_retract.py in Blender with --render first. Needs Pillow."""
import json, os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__)); D = os.path.join(HERE, "renders", "study_retract")
S = json.load(open(os.path.join(D, "stats.json"), encoding="utf-8")); W = S["weapons"]; BY = {w["name"]: w for w in W}
BG, INK, SOFT = "#10151d", "#eef3f8", "#a9b9ca"; C = dict(fits="#3fbf7f", change="#f2a33a", none="#e5484d")
font = lambda n, b=False: ImageFont.truetype("C:/Windows/Fonts/" + ("segoeuib.ttf" if b else "segoeui.ttf"), n)
PW, PH, M = 620, 372, 40; CW = 2 * PW + 10; WIDTH = 2 * CW + 3 * M; im = Image.new("RGB", (WIDTH, 2600), BG); d = ImageDraw.Draw(im)


def wrap(text, f, width):
    out = [""]
    for w in text.split():
        t = (out[-1] + " " + w).strip()
        if d.textlength(t, font=f) <= width: out[-1] = t
        else: out.append(w)
    return out


def total(state, kind=None): return sum(1 for w in W if w["state"] == state and kind in (None, w["kind"]))
def sink(n): return "%d m" % BY[n]["sink"]


d.text((M, 24), "Recolhimento das armas da Titan", font=font(46, True), fill=INK); d.text((M, 84), "ESTUDO, NADA DECIDIDO. Feito sobre a geração 2.5, sem mudar a nave.", font=font(24), fill="#ffd08a")
x = M
for k, t in (("fits", "cabem sem mexer em nada"), ("change", "cabem, mas outra peça precisa abrir espaço"), ("none", "não cabem onde estão")):
    s = "%d %s" % (total(k), t); d.ellipse((x, 136, x + 20, 156), fill=C[k]); d.text((x + 30, 128), s, font=font(24), fill=INK); x += 30 + d.textlength(s, font=font(24)) + 44
# maps: front on the right, like the views below
k = CW / 10160; cy = 345
for title, mid, a in (("Vista de cima", M + CW / 2, 1), ("Vista de lado", 2 * M + CW * 1.5, 2)):
    X = lambda v: mid - v * k
    pts = [(X(s[0]), cy - s[a] * k) for s in S["stations"]] + [(X(s[0]), cy + s[a] * k) for s in reversed(S["stations"])]; d.polygon(pts, fill="#1b2430", outline="#4a5a6d")
    d.text((mid - CW / 2, 186), title + ", com a frente à direita", font=font(22, True), fill=SOFT); d.rectangle((X(S["recess"][1]), cy - S["recess"][1 + a] * k, X(S["recess"][0]), cy + S["recess"][1 + a] * k), fill="#1b2430", outline="#4a5a6d")
    for w in sorted(W, key=lambda w: ("fits", "change", "none").index(w["state"])):
        if a == 2 and w["at"][1] < 0: continue
        r = dict(top=14, main=14, front=10, icp=8, pdc=5)[w["kind"]]; u, v = X(w["at"][0]), cy - w["at"][a] * k * (-1 if a == 1 else 1); d.ellipse((u - r, v - r, u + r, v + r), fill=C[w["state"]], outline=BG)
ROWS = [
    ("top", "Canhão de cima", "change", "Desce %s com o cano quase deitado e cabe no poço que já existe. O cano invade o teto do salão de carga da frente (52 m) e raspa em duas células de carga. A abertura tem cerca de 1,1 km." % sink("Top_Gun")),
    ("main", "Torretas principais", "change", "Entram %s com os canos deitados para a frente, e o poço tem espaço de sobra. Os canos pedem um nicho no cinturão de água e batem no interceptador vizinho, em amarelo. Levar os dois da frente 100 m adiante resolve." % sink("Main_Turret_R")),
    ("front", "Armas da frente", "fits", "Entram %s e cabem inteiras no deck de armas da frente." % sink("Front_Gun_R")),
    ("icp", "Interceptadores ao lado das torretas", "change", "Entram %s com o cano deitado. Os oito pedem um nicho no cinturão de água." % sink("ICP_R_3")),
    ("pdc", "PDCs das bordas", "fits", "Os 84 cabem. Entram de %d a %d m." % (min(w["sink"] for w in W if w["name"].startswith("PDC_")), max(w["sink"] for w in W if w["name"].startswith("PDC_")))),
    ("rear", "Armas de trás", "none", "Das 24, 2 cabem como estão, 6 precisam de mudança e 16 não cabem: 10 ficam no recesso dos bocais, com parede de 26 m, e 6 batem nos drives de fora."),
]
assert total("none") == 16 and sum(1 for w in W if w["name"].startswith("Rear_")) == 24 and sum(1 for w in W if w["name"].startswith("Rear_") and w["state"] == "fits") == 2 and all(w["name"].startswith("Rear_") for w in W if w["state"] == "none") and sum(1 for w in W if w["state"] == "none" and w["sink"] is None) == 10 and BY["Top_Gun"]["hits"]["Loading_Hall_Front"] == 52
y = 500
for i in range(0, len(ROWS), 2):
    tall = 0
    for j, (tag, name, state, text) in enumerate(ROWS[i:i + 2]):
        x = M + j * (CW + M); d.ellipse((x, y + 9, x + 20, y + 29), fill=C[state]); d.text((x + 30, y), name, font=font(28, True), fill=INK)
        for q, (s, cap) in enumerate((("ready", "fora do casco"), ("hidden", "dentro do casco" if tag != "rear" else "tentativa de recolher"))):
            u = x + q * (PW + 10); im.paste(Image.open(os.path.join(D, "%s_%s.png" % (tag, s))).convert("RGB").resize((PW, PH), Image.LANCZOS), (u, y + 46)); d.text((u + 12, y + 52), cap, font=font(20), fill=SOFT)
        L = wrap(text, font(22), CW)
        for n, l in enumerate(L): d.text((x, y + 46 + PH + 10 + n * 29), l, font=font(22), fill=INK)
        tall = max(tall, len(L))
    y += 46 + PH + 10 + tall * 29 + 34
for n, l in enumerate(wrap("Vermelho: a arma. Cinza: a blindagem, com a porta fechada em tom claro. Laranja: a peça que a arma recolhida invade. Azul: as outras peças. A frente da nave fica à direita, menos no corte do PDC, visto da frente. Nas contas, a arma fica 5 m abaixo da blindagem inteira. Ainda não foi estudado como as portas se movem, nem o peso dos elevadores.", font(20), WIDTH - 2 * M)): d.text((M, y + n * 27), l, font=font(20), fill=SOFT); end = y + (n + 1) * 27
im.crop((0, 0, WIDTH, end + 24)).save(os.path.join(HERE, "renders", "study_retract.png"), optimize=True); print(im.size, end)
