# Dibuja packaging/GuitarraSC.ico: una perilla con su arco encendido. Necesita Pillow. Solo hace falta si cambia el icono.
import math, pathlib
from PIL import Image, ImageDraw
S = 1024; im = Image.new('RGBA', (S, S), (0, 0, 0, 0)); d = ImageDraw.Draw(im); c = S / 2
d.rounded_rectangle((24, 24, S - 24, S - 24), 200, fill=(24, 26, 31, 255), outline=(62, 66, 74, 255), width=10)
box = lambda r: (c - r, c - r, c + r, c + r)
d.arc(box(370), 135, 405, fill=(62, 60, 58, 255), width=74); d.arc(box(370), 135, 330, fill=(255, 176, 56, 255), width=74)
for a in (135, 330): d.ellipse([v + k * 37 for v, k in zip((c + 333 * math.cos(math.radians(a)), c + 333 * math.sin(math.radians(a))) * 2, (-1, -1, 1, 1))], fill=(255, 176, 56, 255))
d.ellipse(box(245), fill=(58, 61, 68, 255)); d.ellipse(box(200), fill=(42, 44, 50, 255))
a = math.radians(330); d.line((c + 80 * math.cos(a), c + 80 * math.sin(a), c + 225 * math.cos(a), c + 225 * math.sin(a)), fill=(240, 233, 218, 255), width=52)
im.save(pathlib.Path(__file__).with_name('GuitarraSC.ico'), sizes=[(n, n) for n in (16, 24, 32, 48, 64, 128, 256)])
