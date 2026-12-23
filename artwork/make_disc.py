"""Make the disc labels in artwork/cover/ (800x800):

  sbc-tester-disc.png             under the blank Xbox disc overlay
  sbc-tester-disc-no-overlay.png  just the printed label, rim to hub

  python artwork/make_disc.py "<disc overlay.png>"

Uses the same sources as make_cover.py (artwork/source/, not in git). The
overlay is the blank Xbox disc (black band with the Xbox logo, and the hub)
from the artwork builder; it is not in git either.
"""
import os
import sys
from PIL import Image, ImageDraw, ImageFilter

from make_cover import OUT, shadowed, src, stencil_title

S, C, R_LABEL, R_HUB = 800, 400, 372, 114


def ring(r_out, r_in):
    m = Image.new("L", (S * 4, S * 4), 0)
    d = ImageDraw.Draw(m)
    d.ellipse([(C - r_out) * 4] * 2 + [(C + r_out) * 4] * 2, fill=255)
    if r_in:
        d.ellipse([(C - r_in) * 4] * 2 + [(C + r_in) * 4] * 2, fill=0)
    return m.resize((S, S), Image.LANCZOS)


def label():
    bg = src("cockpit-bg.jpg")
    bg = bg.resize((S, round(bg.height * S / bg.width)), Image.LANCZOS)
    top = (bg.height - S) // 2
    art = bg.crop((0, top, S, top + S))
    shade = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(shade)
    for y in range(S):                      # darker behind the titles
        a = 150 * max(0.0, 1 - abs(y - 245) / 140)
        d.line([(0, y), (S, y)], fill=(4, 8, 14, int(a)))
    art.alpha_composite(shade)

    # the controller, big and low: the hub covers its middle, the rim cuts the base
    ctl = src("sbc-controller.png")
    ctl = ctl.crop(ctl.getbbox())
    cw = 740
    ctl = ctl.resize((cw, round(ctl.height * cw / ctl.width)), Image.LANCZOS)
    shadowed(art, ctl, ((S - cw) // 2, 318), blur=18, offset=(0, 12), opacity=220,
             glow=(150, 190, 230, 80))

    # logo and "CONTROLLER TESTER" under the black band, above the hub
    logo = src("steel-battalion-logo.png")
    logo = logo.crop(logo.getbbox())
    lw = 430
    logo = logo.resize((lw, round(logo.height * lw / logo.width)), Image.LANCZOS)
    y = 196
    shadowed(art, logo, ((S - lw) // 2, y), blur=5, offset=(0, 3), opacity=240)
    y += logo.height + 9
    sub = stencil_title("CONTROLLER TESTER", round(lw * 0.80))
    shadowed(art, sub, ((S - sub.width) // 2, y), blur=5, offset=(0, 3), opacity=240)
    return art


def clean(im):
    """Black out fully transparent pixels, so viewers that ignore alpha show nothing there."""
    out = Image.new("RGBA", im.size, (0, 0, 0, 0))
    out.paste(im, mask=im.getchannel("A").point(lambda v: 255 if v else 0))
    return out


def main(overlay):
    art = label()
    os.makedirs(OUT, exist_ok=True)
    witho = art.copy()
    witho.putalpha(ring(R_LABEL + 2, R_HUB - 4))
    witho.alpha_composite(Image.open(overlay).convert("RGBA").resize((S, S)))
    clean(witho).save(os.path.join(OUT, "sbc-tester-disc.png"))
    bare = art.copy()
    bare.putalpha(ring(R_LABEL, R_HUB))
    clean(bare).save(os.path.join(OUT, "sbc-tester-disc-no-overlay.png"))
    print("wrote sbc-tester-disc, sbc-tester-disc-no-overlay")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
