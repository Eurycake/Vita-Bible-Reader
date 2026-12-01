"""Generate a 128x128 8-bit indexed LiveArea icon (dark blue with a gold cross)."""
from PIL import Image

W = H = 128
im = Image.new("RGB", (W, H))
px = im.load()
for y in range(H):
    for x in range(W):
        c = (20, 40 + y // 4, 90 + y // 3)
        if (56 <= x < 72 and 24 <= y < 104) or (36 <= x < 92 and 44 <= y < 60):
            c = (240, 200, 80)
        px[x, y] = c

im.convert("P", palette=Image.ADAPTIVE, colors=256).save("sce_sys/icon0.png", optimize=True)
