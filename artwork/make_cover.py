"""Make the SBC Tester covers in artwork/cover/:

  sbc-tester-front.png  762x974   logo, "Controller Tester", controller photo
  sbc-tester-back.png   762x1080  blurred background, screenshots, overview

  python artwork/make_cover.py

Sources (not in git, see artwork/source/README.md):
  artwork/source/steel-battalion-logo.png   the game's logo, transparent
  artwork/source/sbc-controller.png         the controller photo, transparent
  artwork/source/cockpit-bg.jpg             cockpit background, 762x974
Screenshots are xemu captures in artwork/cover/screens/.
The "Controller Tester" title is drawn with Bahnschrift Bold (Windows) and a
brushed-metal fill, to sit under the logo.
"""
import os
import random
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont, ImageOps

HERE = os.path.dirname(os.path.abspath(__file__))
SRC, OUT = os.path.join(HERE, "source"), os.path.join(HERE, "cover")
SCREENS = os.path.join(OUT, "screens")
FONTS = "C:/Windows/Fonts/"
W, FH, BH = 762, 974, 1080
AMBER, WHITE, BODY, DIM = (236, 176, 60), (255, 255, 255), (222, 226, 232), (150, 158, 172)


def src(name, mode="RGBA"):
    return Image.open(os.path.join(SRC, name)).convert(mode)


def metal(w, h, seed=7):
    """A brushed, scratched steel texture like the logo's."""
    rnd = random.Random(seed)
    tex = Image.new("L", (w, h))
    d = ImageDraw.Draw(tex)
    for y in range(h):                       # light top, a darker band, light again
        t = y / max(1, h - 1)
        v = 236 - 70 * t + 40 * max(0.0, t - 0.55)
        d.line([(0, y), (w, y)], fill=int(v))
    noise = Image.effect_noise((w, h), 28).filter(ImageFilter.BoxBlur(0.6))
    tex = ImageChops.blend(tex, noise, 0.22)
    d = ImageDraw.Draw(tex)
    for _ in range(w * h // 900):            # scratches
        x, y = rnd.uniform(0, w), rnd.uniform(0, h)
        dx, dy = rnd.uniform(-14, 14), rnd.uniform(-10, 10)
        d.line([(x, y), (x + dx, y + dy)], fill=rnd.choice((90, 110, 255, 250)), width=1)
    for _ in range(w * h // 300):            # pits
        x, y = rnd.randrange(w), rnd.randrange(h)
        d.point((x, y), fill=rnd.choice((60, 80, 100)))
    return tex


def stencil_title(text, width, font_name="bahnschrift.ttf", variation=b"Bold SemiCondensed",
                  spacing=0.12):
    """Text in a square military face, cut like a stencil, with a metal fill.
    Returns an RGBA image `width` wide."""
    size = 200
    font = ImageFont.truetype(FONTS + font_name, size)
    try:
        font.set_variation_by_name(variation)
    except (OSError, ValueError):
        pass
    gap = size * spacing
    widths = [font.getlength(c) for c in text]
    total = sum(widths) + gap * (len(text) - 1)
    asc, desc = font.getmetrics()
    mask = Image.new("L", (int(total) + 40, asc + desc + 40))
    d = ImageDraw.Draw(mask)
    x = 20
    for c, cw in zip(text, widths):
        d.text((x, 20), c, font=font, fill=255)
        if c not in " ":
            # one stencil bridge per letter, like the cuts in the logo
            bx = x + cw * (0.30 if c in "CTE" else 0.62)
            top = 20 + asc * 0.30
            d.rectangle((bx, top + asc * 0.18, bx + size * 0.035, top + asc * 0.30), fill=0)
        x += cw + gap
    mask = mask.crop(mask.getbbox())
    s = width / mask.width
    mask = mask.resize((width, round(mask.height * s)), Image.LANCZOS)
    w, h = mask.size
    tex = metal(w, h)
    # bevel: darker edges, light rim on top-left
    edge = mask.filter(ImageFilter.MinFilter(5))
    rim = ImageChops.subtract(mask, edge)
    body = ImageChops.subtract(tex, rim.point(lambda v: v * 0.45))
    hi = ImageChops.subtract(mask, ImageChops.offset(mask, 2, 2))
    body = ImageChops.add(body, hi.point(lambda v: v * 0.35))
    out = Image.merge("RGBA", (body.point(lambda v: v * 0.97),) + (body,) * 2 + (mask,))
    return out


def shadowed(base, layer, xy, blur=14, offset=(0, 10), opacity=200, glow=None):
    a = layer.getchannel("A")
    sh = Image.new("RGBA", base.size, (0, 0, 0, 0))
    blk = Image.new("RGBA", layer.size, (0, 0, 0, opacity))
    blk.putalpha(a.point(lambda v: v * opacity // 255))
    sh.alpha_composite(blk, (xy[0] + offset[0], xy[1] + offset[1]))
    base.alpha_composite(sh.filter(ImageFilter.GaussianBlur(blur)))
    if glow:
        g = Image.new("RGBA", base.size, (0, 0, 0, 0))
        col = Image.new("RGBA", layer.size, glow[:3] + (0,))
        col.putalpha(a.point(lambda v: v * glow[3] // 255))
        g.alpha_composite(col, xy)
        base.alpha_composite(g.filter(ImageFilter.GaussianBlur(18)))
    base.alpha_composite(layer, xy)


def titles(im, y, logo_w):
    """The logo and "CONTROLLER TESTER" under it, centred; returns the bottom y."""
    logo = src("steel-battalion-logo.png")
    logo = logo.crop(logo.getbbox())
    logo = logo.resize((logo_w, round(logo.height * logo_w / logo.width)), Image.LANCZOS)
    shadowed(im, logo, ((W - logo.width) // 2, y), blur=6, offset=(0, 4), opacity=230)
    y += logo.height + round(logo.height * 0.22)
    sub = stencil_title("CONTROLLER TESTER", round(logo_w * 0.84))
    shadowed(im, sub, ((W - sub.width) // 2, y), blur=6, offset=(0, 4), opacity=230)
    return y + sub.height


def front():
    im = src("cockpit-bg.jpg").resize((W, FH))
    # darken the top so the titles read, and the bottom under the controller
    shade = Image.new("RGBA", (W, FH))
    d = ImageDraw.Draw(shade)
    for y in range(FH):
        t = y / FH
        a = 150 * max(0.0, 1 - t / 0.32) + 110 * max(0.0, (t - 0.55) / 0.45)
        d.line([(0, y), (W, y)], fill=(4, 8, 14, int(a)))
    im.alpha_composite(shade)
    titles(im, 48, 690)
    ctl = src("sbc-controller.png")
    ctl = ctl.crop(ctl.getbbox())
    cw = 720
    ctl = ctl.resize((cw, round(ctl.height * cw / ctl.width)), Image.LANCZOS)
    shadowed(im, ctl, ((W - cw) // 2, FH - ctl.height - round(FH * 0.125)), blur=22, offset=(0, 16),
             opacity=235, glow=(150, 190, 230, 90))
    return im.convert("RGB")


def screen(name, w, h, crop_menu=False):
    s = Image.open(os.path.join(SCREENS, name)).convert("RGB")
    if crop_menu:                    # xemu's menu bar
        s = s.crop((0, 24, s.width, s.height))
    return ImageOps.fit(s, (w, h), Image.LANCZOS)


def back(font_bold, font_body):
    bg = src("cockpit-bg.jpg").resize((round(W * BH / FH), BH), Image.LANCZOS)
    bg = bg.crop(((bg.width - W) // 2, 0, (bg.width - W) // 2 + W, BH))
    bg = bg.filter(ImageFilter.GaussianBlur(9))
    im = bg.convert("RGBA")
    im.alpha_composite(Image.new("RGBA", (W, BH), (6, 10, 18, 140)))
    y = titles(im, 30, 470)
    d = ImageDraw.Draw(im)
    F = lambda n, s: ImageFont.truetype(FONTS + n, s)
    H1, P, SM = F(font_bold, 21), F(font_body, 16), F(font_body, 13)

    def ctext(t, f, y, fill=WHITE):
        d.text(((W - d.textlength(t, font=f)) / 2, y), t, font=f, fill=fill)

    ctext("Test every switch, lever, pedal and light of the Steel Battalion controller",
          F(font_body, 17), y + 10)

    def framed(s, x, y):
        d.rectangle((x - 4, y - 4, x + s.width + 3, y + s.height + 3), fill=AMBER)
        im.paste(s, (x, y))

    # hero shot
    hw, hh = 640, 360
    x0 = (W - hw) // 2
    top = y + 48
    framed(screen("main-720p.png", hw, hh), x0, top)
    # two smaller shots
    sw, sh = 306, 172
    gap = hw - 2 * sw
    row = top + hh + 18
    framed(screen("light-banks-480.png", sw, sh), x0, row)
    framed(screen("light-single.png", sw, sh), x0 + sw + gap, row)
    cap = row + sh + 7
    d.text((x0, cap), "Light test: panel banks", font=SM, fill=DIM)
    d.text((x0 + sw + gap, cap), "Light test: one light at a time", font=SM, fill=DIM)

    def wrap(text, font, width):
        lines, cur = [], ""
        for w in text.split():
            t = (cur + " " + w).strip()
            if d.textlength(t, font=font) <= width:
                cur = t
            else:
                lines.append(cur)
                cur = w
        return lines + [cur]

    feats = [
        ("All three blocks",
         "Every button, toggle, the gear lever, tuner dial, sight change, "
         "rotation and aiming levers, laid out like the panels."),
        ("Pedals and deadzones",
         "Slide step, brake and accelerator, 0-255 plus the raw value, "
         "with the game's own deadzones marked."),
        ("Lights",
         "Buttons light while held. Hold START for 2 s for the light test: "
         "panel banks, then one light at a time."),
        ("Demo mode",
         "No controller? Press A on a gamepad for a demo. Hold LT + RT + BACK "
         "to exit. 480i, 480p and 720p."),
    ]
    colw = (hw - 30) // 2
    fy = cap + 30
    for i, (head, text) in enumerate(feats):
        x = x0 + (i % 2) * (colw + 30)
        yy = fy + (i // 2) * 102
        d.text((x, yy), head, font=H1, fill=AMBER)
        for j, line in enumerate(wrap(text, P, colw)):
            d.text((x, yy + 30 + j * 21), line, font=P, fill=BODY)


    d.rectangle((0, BH - 70, W, BH), fill=(4, 6, 10, 235))
    foot = ["Built with RXDK by ChrisGPlugs. Thanks to Harcroft for testing and the",
            "deadzone and controller details, and to Rocky5 for the idea. Steel Battalion",
            "is a trademark of Capcom; this is not a Capcom product. Homebrew. Not for sale."]
    for j, line in enumerate(foot):
        d.text((x0, BH - 63 + j * 19), line, font=SM, fill=DIM)
    tid = "Title ID 53424354"
    d.text((x0 + hw - d.textlength(tid, font=SM), BH - 63 + 2 * 19), tid, font=SM, fill=DIM)
    return im.convert("RGB")


def main():
    os.makedirs(OUT, exist_ok=True)
    front().save(os.path.join(OUT, "sbc-tester-front.png"))
    print("wrote sbc-tester-front.png")
    back("segoeuib.ttf", "segoeui.ttf").save(os.path.join(OUT, "sbc-tester-back.png"))
    print("wrote sbc-tester-back.png")


if __name__ == "__main__":
    main()
