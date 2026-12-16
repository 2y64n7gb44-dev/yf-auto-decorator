"""Draws logo.png and the menu button: the spiral of the editor button, in red."""
import math
from PIL import Image, ImageChops, ImageDraw, ImageFilter

N = 1344


def disc(x, y, r):
    m = Image.new("L", (N, N), 0)
    ImageDraw.Draw(m).ellipse([x - r, y - r, x + r, y + r], fill=255)
    return m


def gradient(top, bottom):
    g = Image.new("RGBA", (1, N))
    for y in range(N):
        g.putpixel((0, y), tuple(int(a + (b - a) * y / N) for a, b in zip(top, bottom)) + (255,))
    return g.resize((N, N))


c = N / 2
out = Image.new("RGBA", (N, N), (0, 0, 0, 0))
out.paste((0, 0, 0, 255), mask=disc(c, c, 660))
out.paste((255, 255, 255, 255), mask=disc(c, c, 636))
out.paste((70, 0, 8, 255), mask=disc(c, c, 590))
out.paste(gradient((255, 92, 84), (168, 0, 22)), mask=disc(c, c, 566))
shine = ImageChops.subtract(disc(c, c, 540), disc(c, c + 70, 560)).filter(ImageFilter.GaussianBlur(10))
out.paste((255, 190, 180, 255), mask=shine.point(lambda v: v * 0.6))

# Crescents that get smaller while they turn inwards
swirl = Image.new("RGBA", (N, N), (0, 0, 0, 0))
for i in range(8):
    size = 410 * 0.79 ** i
    turn = math.radians(215 + 62 * i)
    move = size * 0.24
    x, y = c + (410 - size) * 0.12 * math.cos(turn), c + (410 - size) * 0.12 * math.sin(turn)
    part = ImageChops.subtract(disc(x, y, size), disc(x - move * math.cos(turn), y - move * math.sin(turn), size * 0.93))
    layer = Image.new("RGBA", (N, N), (255, 255, 255, 0))
    layer.putalpha(part.point(lambda v: int(v * 0.82)))
    swirl.alpha_composite(layer)
shadow = Image.new("RGBA", (N, N), (60, 0, 8, 0))
shadow.putalpha(swirl.getchannel("A").filter(ImageFilter.GaussianBlur(14)).point(lambda v: int(v * 0.7)))
out.alpha_composite(shadow, (0, 12))
out.alpha_composite(swirl)
out.resize((336, 336), Image.LANCZOS).save("logo.png")
out.resize((192, 192), Image.LANCZOS).save("resources/menu-button.png")
