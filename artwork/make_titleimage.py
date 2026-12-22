# Draws artwork/titleimage-source.png: a stylised Steel Battalion style panel
# (our own drawing). tools/make-titleimage.ps1 turns it into the XBX images.
from PIL import Image, ImageDraw
import os
S = 512
img = Image.new("RGB", (S, S), (6, 12, 24))
d = ImageDraw.Draw(img)
# panel body
d.rounded_rectangle((24, 150, 488, 420), 28, fill=(34, 44, 60), outline=(90, 110, 140), width=6)
# gear slot with lit gear
d.rounded_rectangle((60, 180, 110, 390), 10, fill=(10, 16, 26))
for i in range(7):
    y = 190 + i * 28
    d.rectangle((70, y, 100, y + 20), fill=(255, 160, 32) if i == 2 else (60, 72, 92))
# button grid with a few lights on
for r in range(3):
    for c in range(4):
        x, y = 150 + c * 52, 200 + r * 46
        on = (r, c) in ((0, 1), (1, 3), (2, 0), (2, 2))
        d.rounded_rectangle((x, y, x + 40, y + 34), 6, fill=(255, 176, 48) if on else (64, 78, 100))
# aiming lever: stick on a base
d.ellipse((380, 330, 460, 380), fill=(20, 26, 36), outline=(90, 110, 140), width=4)
d.rounded_rectangle((406, 120, 434, 356), 12, fill=(150, 160, 176))
d.rounded_rectangle((388, 70, 452, 150), 20, fill=(200, 208, 220))
d.ellipse((400, 82, 420, 102), fill=(230, 50, 40))
d.ellipse((424, 82, 444, 102), fill=(64, 200, 255))
# rotation lever on the left
d.rounded_rectangle((44, 96, 140, 124), 12, fill=(150, 160, 176))
d.rounded_rectangle((78, 60, 106, 112), 10, fill=(200, 208, 220))
# "SBC" letters
d.text((160, 338), "SBC", fill=(64, 208, 255), font_size=64)
out = os.path.join(os.path.dirname(__file__), "titleimage-source.png")
img.save(out)
print(out)
