"""Builds renders/study_rear/sheet.html from stats.json. Run study_rear.py -- --study first."""
import json, math, os
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), "renders", "work", "study_rear"); R = json.load(open(os.path.join(D, "stats.json"))); f = lambda v, n=1: f"{v:.{n}f}".replace(".", ",")
colr = lambda n: "#e0483e" if n == 0 else "#ee8f3a" if n == 1 else "#f2d25c" if n <= 3 else "#4fb3a5" if n <= 6 else "#3b7fd0"


def cmap(g):
    o = ""
    for th, az, p, i in g: r = th / 90 * 92; a = math.radians(az); o += f'<circle cx="{98+r*math.cos(a):.1f}" cy="{98-r*math.sin(a):.1f}" r="2.8" fill="{colr(p)}"/>'
    return f'<svg width="196" height="196">{o}<circle cx="98" cy="98" r="{12/90*92:.1f}" fill="#10151d" stroke="#b99be0" stroke-width="2"/><rect x="81" y="93.5" width="34" height="9" fill="none" stroke="#fff" stroke-width="1.3"/></svg>'


INFO = {"A": ("Colar armado", "Armas na borda do colar, coladas nos bocais.", "Duas persianas largas, do teto e do piso", "Armas exatamente onde o ataque chega", "Muito peso na ponta. Um impacto forte pega armas e bocais juntos"),
        "B": ("Casulos laterais", "Armas em dois casulos blindados, por fora dos drives 1 e 5.", "Uma persiana por bocal: se uma emperra, as outras fecham", "Blindam os drives dos tiros de lado. Sem ponto cego fora do jato", "A mais pesada e a mais larga. Perder um casulo abre um lado"),
        "C": ("Ombro", "Armas na rampa atrás da cidadela, atirando por cima dos drives.", "Duas persianas largas, num colar leve", "Leve, com as armas perto da munição", "Fraca no nível da nave, perto do jato. O colar leve aguenta menos impacto"),
        "D": ("Mistura", "Metade dos PDCs nas laterais, o resto dividido entre a rampa e o colar.", "Uma persiana por bocal, num colar leve", "A melhor defesa para o lado do inimigo, e a mais espalhada. Pesa igual à C", "Menos PDCs para cima e para baixo. O colar leve aguenta menos impacto")}
best = lambda k, hi: (max if hi else min)(R[o][k] if not callable(k) else k(R[o]) for o in INFO); cols = ""
ROWS = [("Pitch de 30° (hoje: 16 s)", lambda q: q["pitch"]["pitch_s"], lambda v: f(v) + " s", 0), ("Peso a mais", lambda q: q["pitch"]["added_Mt"], lambda v: f"{v:.0f} milhões de t", 0), ("Centro de massa recua", lambda q: q["pitch"]["com"] - R["base"]["pitch"]["com"], lambda v: f"{v:.0f} m", 0),
        ("PDCs por ponto, no nível da nave", lambda q: q["level_avg"], f, 1), ("PDCs por ponto, em tudo", lambda q: q["pdc_avg"], f, 1), ("PDCs perdidos num impacto", lambda q: q["one_hit"], lambda v: "%d de 16" % v, 0)]
for k, (n, sub, sh, pro, con) in INFO.items():
    tr = "".join(f'<tr{" class=best" if abs(g(R[k]) - best(g, hi)) < 1e-6 else ""}><td>{a}</td><td>{fm(g(R[k]))}</td></tr>' for a, g, fm, hi in ROWS)
    cols += f'''<section{' class="rec"' if k == "D" else ""}><h2><b>{k}</b>{n}</h2><p class="sub">{sub}</p><div class="im"><img src="{k}_open.png"></div><div class="two"><div class="sm"><em>escudo fechado</em><img src="{k}_closed.png"></div><div class="cv"><em>cobertura, vista de trás</em>{cmap(R[k]["grid"])}</div></div>
<table>{tr}</table><p><b>Escudo:</b> {sh}.</p><p><b>Ganha:</b> {pro}.</p><p><b>Custa:</b> {con}.</p></section>'''
leg = "".join(f'<span><i style="background:{c}"></i>{t}</span>' for c, t in (("#f2f4f7", "PDC"), ("#e8443a", "Interceptador"), ("#27b9e0", "Propulsor de pitch"), ("#a98d66", "Blindagem nova"), ("#7a45a0", "Bocal"))) + '<span class="g"></span>PDCs que alcançam cada ponto:' + "".join(f'<span><i style="background:{c}"></i>{t}</span>' for c, t in (("#e0483e", "0"), ("#ee8f3a", "1"), ("#f2d25c", "2 ou 3"), ("#4fb3a5", "4 a 6"), ("#3b7fd0", "7 ou mais")))
open(os.path.join(D, "sheet.html"), "w", encoding="utf-8").write(f'''<!doctype html><meta charset="utf-8"><style>*{{box-sizing:border-box;margin:0}}body{{width:1920px;background:#10151d;color:#dfe7f0;font:16px "Segoe UI",sans-serif;padding:32px 40px}}h1{{font-size:34px;font-weight:600}}h1 span{{font-size:17px;font-weight:600;color:#141a23;background:#e0a22e;padding:4px 12px;border-radius:4px;margin-left:16px;vertical-align:6px}}
.lead{{color:#9fb0c3;font-size:18px;margin-top:4px}}.w{{display:flex;gap:26px;margin-top:18px}}section{{flex:1;min-width:0;border-top:2px solid #2b3747;padding-top:12px}}section.rec{{border-top-color:#e0a22e}}h2{{font-size:25px;font-weight:600}}h2 b{{color:#e0a22e;margin-right:11px}}.sub{{color:#9fb0c3;min-height:46px;margin-top:2px}}
.im{{height:292px;overflow:hidden;position:relative}}.im img{{position:absolute;width:528px;left:-62px;top:-34px}}.two{{display:flex;gap:6px;margin:2px 0 8px}}.two>div{{position:relative;height:220px;overflow:hidden}}.sm{{flex:1}}.sm img{{position:absolute;width:296px;left:-36px;top:28px}}.cv{{width:200px}}.cv svg{{margin-top:22px}}em{{font-style:normal;color:#9fb0c3;font-size:14px;position:absolute;left:0;top:0;z-index:2}}
table{{width:100%;border-collapse:collapse;margin-bottom:10px}}td{{border-top:1px solid #202a37;padding:6px 0}}td:last-child{{text-align:right;font-weight:600;white-space:nowrap}}tr.best td:last-child{{color:#ffd08a}}p{{line-height:1.42;margin-bottom:5px}}p b{{color:#9fb0c3;font-weight:600}}
.leg{{display:flex;gap:18px;align-items:center;border-top:1px solid #2b3747;padding-top:12px;margin-top:10px;font-size:15px}}.leg i{{display:inline-block;width:13px;height:13px;margin-right:7px;vertical-align:-1px}}.g{{width:24px}}footer{{color:#9fb0c3;font-size:14.5px;margin-top:10px;line-height:1.45}}</style>
<h1>Titã: quatro propostas para a traseira<span>PROPOSTAS, NADA DECIDIDO</span></h1><p class="lead">Mesmos cinco drives e mesma quantidade de armas: 16 PDCs e 8 interceptadores. Todas ganham o recesso dos bocais e o escudo deslizante. Em amarelo, o melhor valor de cada linha.</p><div class="w">{cols}</div><div class="leg">{leg}</div>
<footer>Cobertura: pontos a 2 km dos bocais, em todas as direções para trás, fora do jato dos drives (círculo escuro, 12° para cada lado). O centro do mapa é reto para trás, e a faixa horizontal é o nível da nave, de onde vem o inimigo no combate lateral. Impacto: raio de 320 m. Pesos supõem chapas de 5 a 10 m de aço; a torreta ainda não foi realinhada ao novo centro de massa.</footer>''')
