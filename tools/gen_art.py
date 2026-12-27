#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""web/themes.js -> app/art_data.h: every sprite and map drawn by the browser prototype's own code at 8x, brought down
to the FM-1's pixels. Needs playwright and Pillow; only run it after changing web/themes.js (the header is committed).

A sprite: bytes in reading order. 0x0n = n + 1 clear pixels; else alpha (1..15) << 4 | colour (0..15).
A map (240 x 180, 128 colours): 0nnnnnnn c = run of n + 1 of c; 10nnnnnn = copy n + 1 from the row above;
11nnnnnn = n + 1 colours follow."""
import base64, io, json, sys
from pathlib import Path
from PIL import Image
from playwright.sync_api import sync_playwright
ROOT = Path(__file__).resolve().parent.parent
SS = 8
JS = """([w,h,ox,oy,code])=>{const c=document.createElement('canvas');c.width=w*%d;c.height=h*%d;const g=c.getContext('2d');
g.scale(%d,%d);g.translate(ox,oy);(new Function('g','Art','Core','X','Y',code))(g,Art,Core,x=>x*20+10,y=>y*20+30);return c.toDataURL('image/png').slice(22)}""" % (SS, SS, SS, SS)
out, pals, sprites = [], [], []
def rgb565(c): return ((c[0] >> 3) << 11) | ((c[1] >> 2) << 5) | (c[2] >> 3)
def be(v): return ((v >> 8) & 255) | ((v & 255) << 8)
def shrink(im):
    """box filter with premultiplied alpha"""
    im = im.convert("RGBa").resize((im.width // SS, im.height // SS), Image.BOX)
    return im.convert("RGBA")
total = 0
def carr(name, data, t="uint8_t", per=32):
    global total
    total += len(data) * (2 if t == "uint16_t" else 1)
    out.append(f"static const {t} {name}[{len(data)}] = {{")
    out.extend("".join(f"{v}," for v in data[i:i + per]) for i in range(0, len(data), per))
    out.append("};")
with sync_playwright() as p:
    b = p.chromium.launch(); pg = b.new_page()
    pg.set_content("<html></html>")
    for f in ("core.js", "themes.js"): pg.add_script_tag(path=str(ROOT / "web" / f))
    pg.evaluate("window.Art=Art;window.Core=Core")
    themes = pg.evaluate("Art.THEMES")
    def draw(w, h, ox, oy, code): return shrink(Image.open(io.BytesIO(base64.b64decode(pg.evaluate(JS, [w, h, ox, oy, code])))))
    def pack(name, ims):
        """images that share 16 colours"""
        px = [q[:3] for im in ims for q in im.getdata() if q[3] >= 40]
        s = Image.new("RGB", (len(px), 1)); s.putdata(px)
        s = s.quantize(16, method=Image.MEDIANCUT); pl = s.getpalette()[:48]; pl += [0] * (48 - len(pl))
        cols = [tuple(pl[i * 3:i * 3 + 3]) for i in range(16)]
        pi = len(pals); pals.append([be(rgb565(c)) for c in cols])
        for k, im in enumerate(ims):
            box = im.getbbox(); im2 = im.crop(box); d = []; run = 0; cache = {}
            for q in im2.getdata():
                a = round(q[3] / 17)
                if a == 0: run += 1; continue
                while run: d.append(min(run, 16) - 1); run -= min(run, 16)
                c = q[:3]
                if c not in cache: cache[c] = min(range(16), key=lambda i: sum((c[j] - cols[i][j]) ** 2 * (2, 4, 1)[j] for j in range(3)))
                d.append(a << 4 | cache[c])
            while run: d.append(min(run, 16) - 1); run -= min(run, 16)
            carr(f"sd_{name}_{k}", d)
            sprites.append((f"sd_{name}_{k}", im2.width, im2.height, box[0] - im.width // 2, box[1] - im.height // 2, pi))
        return len(sprites) - len(ims)
    ids = {}
    ids["MON"] = len(sprites)
    for t in range(4):
        for m in range(10):
            z = 0.74 if m in (3, 5) else 0.94
            pack(f"m{t}_{m}", [draw(40, 40, 20, 20, f"g.scale({z},{z});Art.monster(g,Art.THEMES[{t}].mon[{m}],{f / 4})") for f in range(4)])
    ids["HEAD"] = len(sprites)
    for t in range(4): pack(f"h{t}", [draw(44, 48, 22, 24, f"Art.bossPart(g,Art.THEMES[{t}],true,{f / 2 + .25})") for f in range(2)])
    ids["SEG"] = pack("seg", [draw(40, 40, 20, 20, f"Art.bossPart(g,Art.THEMES[0],false,{f / 2 + .25})") for f in range(2)])
    ids["TOWER"] = len(sprites)
    for t in range(4):
        for i in range(8): pack(f"t{t}_{i}", [draw(32, 36, 16, 18, f"g.scale(.86,.86);Art.tower(g,{t},{i},1,0)")])
    ids["CASTLE"] = len(sprites)
    for t in range(4): pack(f"c{t}", [draw(36, 48, 18, 24, f"Art.castle(g,{t},10,0)")])
    ids["SLOT"] = len(sprites)
    for t in range(4): pack(f"s{t}", [draw(20, 20, 10, 10, f"Art.rr(g,-7.5,-7.5,15,15,4,Art.THEMES[{t}].slot+'dd');g.strokeStyle='#ffffff77';g.lineWidth=1;g.stroke();Art.line(g,'#ffffffaa',1.3,-2.6,0,2.6,0);Art.line(g,'#ffffffaa',1.3,0,-2.6,0,2.6)")])
    ids["NOTE"] = pack("note", [draw(24, 28, 12, 14, f"Art.note(g,'#ffffff',{f / 4})") for f in range(4)])
    ids["SHIELD"] = pack("shield", [draw(32, 32, 16, 16, "g.beginPath();g.arc(0,-1,12.3,0,7);g.strokeStyle='#bff3ffdd';g.lineWidth=1.5;g.stroke();g.fillStyle='#bff3ff30';g.fill()")])
    ids["ARMOUR"] = pack("armour", [draw(32, 32, 16, 16, "g.beginPath();g.moveTo(-8,-3);g.quadraticCurveTo(0,-14,8,-3);g.strokeStyle='#c9ced8';g.lineCap='round';g.lineWidth=3;g.stroke();for(const x of[-5.6,0,5.6])Art.el(g,x,x?-5.8:-8.4,.9,.9,'#5d6472')")])
    ids["COIN"] = pack("coin", [draw(16, 16, 8, 8, "Art.el(g,0,.4,5.4,5.4,'#c98a1e');Art.el(g,0,-.3,4.5,4.5,'#ffd65c');Art.el(g,-1.2,-1.6,1.3,.9,'#fff3b8')")])
    ids["HEART"] = pack("heart", [draw(16, 16, 8, 8, "g.beginPath();g.moveTo(0,4.6);g.bezierCurveTo(-6.8,0,-3.2,-5,0,-1.3);g.bezierCurveTo(3.2,-5,6.8,0,0,4.6);g.fillStyle='#fff';g.fill()")])
    # the logo: colour 0.. dark outline, light fill, recoloured by theme when drawn
    logo = draw(232, 60, 116, 30, "g.font='700 40px Poppins';g.textAlign='center';g.lineJoin='round';g.strokeStyle='#000';g.lineWidth=9;g.strokeText('Keep Time',0,12);g.fillStyle='#fff';g.fillText('Keep Time',0,12)")
    ids["LOGO"] = pack("logo", [logo])
    for t in range(4):
        im = draw(240, 180, 0, -20, f"Art.map(g,{t},Core,X,Y)").convert("RGB")
        q = im.quantize(128, method=Image.MEDIANCUT, dither=0); pl = q.getpalette(); px = list(q.getdata())
        carr(f"mp{t}", [be(rgb565(pl[i * 3:i * 3 + 3])) if i * 3 + 2 < len(pl) else 0 for i in range(128)], "uint16_t")
        d = []; i = 0; lit = []
        def flush():
            while lit: n = min(64, len(lit)); d.append(0xC0 | n - 1); d.extend(lit[:n]); del lit[:n]
        while i < len(px):
            r = 1
            while r < 128 and i + r < len(px) and px[i + r] == px[i]: r += 1
            u = 0
            while i >= 240 and u < 64 and i + u < len(px) and px[i + u] == px[i + u - 240]: u += 1
            if u >= 2 and u >= min(r, 64): flush(); d.append(0x80 | u - 1); i += u
            elif r >= 3: flush(); d += [r - 1, px[i]]; i += r
            else: lit.append(px[i]); i += 1
        flush(); carr(f"map{t}", d); print("map", t, len(d))
    b.close()
def hx(s): return [int(s[i:i + 2], 16) for i in (1, 3, 5)]
h = ["/* SPDX-License-Identifier: MPL-2.0 */", "/* Generated by tools/gen_art.py from web/themes.js: do not edit. */", "#pragma once"]
h += [f"#define SP_{k} {v}" for k, v in ids.items()] + out
h.append(f"static const uint16_t SPR_PAL[{len(pals)}][16] = {{" + ",".join("{" + ",".join(map(str, x)) + "}" for x in pals) + "};")
h.append(f"static const spr_t SPR[{len(sprites)}] = {{" + ",".join("{%s,%d,%d,%d,%d,%d}" % s for s in sprites) + "};")
h.append("static const uint8_t *const MAP[4] = {map0,map1,map2,map3};\nstatic const uint16_t *const MAP_PAL[4] = {mp0,mp1,mp2,mp3};")
col = lambda s: "0x%04X" % rgb565(hx(s))
h.append("static const theme_t THEMES[4] = {")
for t in themes:
    q = lambda l: "{" + ",".join(json.dumps(x) for x in l) + "}"
    h.append("{%s,%s,%s,%s,%s,%s,%s,%s,%s,{%s},{%s}}," % (json.dumps(t["name"]), json.dumps(t["home"]), json.dumps(t["boss"]), q(t["towers"]), q([m["n"] for m in t["mon"]]),
        col(t["ink"]), col(t["panel"]), col(t["line"]), col(t["hot"]), ",".join(col(c) for c in t["cols"]), ",".join(col(m["a"]) for m in t["mon"])))
h.append("};")
(ROOT / "app" / "art_data.h").write_text("\n".join(h) + "\n")
print("sprites", len(sprites), "palettes", len(pals), "bytes", total + len(pals) * 32 + len(sprites) * 12)
