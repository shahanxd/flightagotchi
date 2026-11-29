"""
Turns serial captures from the device into images.

  python tools/serial_to_png.py capture.txt out.png            screenshot ("shot")
  python tools/serial_to_png.py capture.txt sheet.png --sheet  expression sheet ("sheet")

Screenshots are scaled 2x with sharp pixels so they look like the real screen.
"""
import sys
from PIL import Image, ImageDraw, ImageFont

W, FACE_H = 320, 70


def c565(v):
    return (((v >> 11) & 31) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31)


def shot(lines, out, scale=2):
    img = Image.new("RGB", (W, 240), (255, 0, 255))
    rows = 0
    for ln in lines:
        if not ln.startswith("@S "):
            continue
        parts = ln.split()
        if len(parts) < 3:
            continue
        try:
            y, hx = int(parts[1]), parts[2]
        except ValueError:
            continue
        if not 0 <= y < 240:
            continue
        for x in range(min(W, len(hx) // 4)):
            try:
                img.putpixel((x, y), c565(int(hx[x * 4:x * 4 + 4], 16)))
            except ValueError:
                pass
        rows += 1
    img.resize((W * scale, 240 * scale), Image.NEAREST).save(out)
    print("rows:", rows)


def sheet(lines, out):
    faces = []
    stride = (W + 7) // 8
    for ln in lines:
        if not ln.startswith("@F "):
            continue
        p = ln.split()
        name, fg, ac = p[1], int(p[2], 16), int(p[3], 16)
        n = stride * FACE_H
        a = bytes.fromhex(p[4][:len(p[4]) // 2 * 2]).ljust(n, bytes(1))
        b = bytes.fromhex(p[5][:len(p[5]) // 2 * 2]).ljust(n, bytes(1)) if len(p) > 5 else bytes(n)
        img = Image.new("RGB", (W, FACE_H), (0, 0, 0))
        for y in range(FACE_H):
            for x in range(W):
                m = 0x80 >> (x & 7)
                i = y * stride + (x >> 3)
                if b[i] & m:
                    img.putpixel((x, y), c565(ac))
                elif a[i] & m:
                    img.putpixel((x, y), c565(fg))
        faces.append((name, img))
    cols = 3
    cw, ch = W, FACE_H + 22
    rows = (len(faces) + cols - 1) // cols
    sheet_img = Image.new("RGB", (cols * cw + (cols + 1) * 10, rows * ch + 20), (24, 24, 28))
    d = ImageDraw.Draw(sheet_img)
    try:
        f = ImageFont.truetype("C:/Windows/Fonts/consola.ttf", 14)
    except OSError:
        f = ImageFont.load_default()
    for i, (name, img) in enumerate(faces):
        x, y = 10 + (i % cols) * (cw + 10), 10 + (i // cols) * ch
        sheet_img.paste(img, (x, y))
        d.text((x + 4, y + FACE_H + 3), name, fill=(200, 200, 200), font=f)
    sheet_img = sheet_img.resize((sheet_img.width * 2 // 2, sheet_img.height * 2 // 2))
    sheet_img.save(out)
    print("faces:", len(faces))


if __name__ == "__main__":
    lines = open(sys.argv[1], encoding="utf-8", errors="replace").read().splitlines()
    if "--sheet" in sys.argv:
        sheet(lines, sys.argv[2])
    else:
        shot(lines, sys.argv[2])
