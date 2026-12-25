"""icon.py ICON.png OUT.ico OUT.png [SHEET.png]     the icon in all sizes, 16 to 256, each made from the picture itself and sharpened for its size.
At 16 to 24 pixels the whole picture is only noise: there the middle of the face is taken a little nearer (CROP), so that flames, eyes and nose are still seen."""
import io, struct, sys
from PIL import Image, ImageDraw, ImageEnhance, ImageFilter
SIZES = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256]
SHARP = {16: (0.5, 90), 20: (0.5, 80), 24: (0.5, 70), 32: (0.6, 60), 40: (0.6, 45), 48: (0.6, 35), 64: (0.6, 18), 96: (0.5, 10), 128: (0.5, 6)}
CROP = {16: (16, 24, 248, 256), 20: (16, 24, 248, 256), 24: (10, 14, 252, 256)}
def one(p, n):
    if n == p.width: return p.copy()
    i = p.crop(CROP.get(n, (0, 0) + p.size)).resize((n, n), Image.LANCZOS, reducing_gap=None); r, k = SHARP[n]; i = i.filter(ImageFilter.UnsharpMask(r, k, 0))
    return ImageEnhance.Contrast(i).enhance(1.06) if n <= 24 else i
def dib(i):                                                           # Windows takes small sizes most surely as plain bitmaps
    n = i.width; rgba = i.convert('RGBA').transpose(Image.FLIP_TOP_BOTTOM).tobytes('raw', 'BGRA'); mask = bytes(((n + 31) // 32 * 4) * n); return struct.pack('<IiiHHIIiiII', 40, n, 2 * n, 1, 32, 0, len(rgba) + len(mask), 0, 0, 0, 0) + rgba + mask
def main(a):
    p = Image.open(a[0]).convert('RGB'); p.info.clear(); made = {n: one(p, n) for n in SIZES}; parts = []
    for n in SIZES:
        if n >= 96: b = io.BytesIO(); made[n].convert('RGBA').save(b, 'PNG', optimize=True); parts.append(b.getvalue())
        else: parts.append(dib(made[n]))
    head = struct.pack('<HHH', 0, 1, len(SIZES)); at = 6 + 16 * len(SIZES)
    for n, x in zip(SIZES, parts): head += struct.pack('<BBBBHHII', n & 255, n & 255, 0, 0, 1, 32, len(x), at); at += len(x)
    open(a[1], 'wb').write(head + b''.join(parts)); made[256].save(a[2], 'PNG', optimize=True)
    if len(a) > 3:
        s = Image.new('RGB', (1240, 640), 'white'); d = ImageDraw.Draw(s); d.rectangle((0, 320, 1240, 640), fill=(32, 32, 32))
        for y in (0, 320):
            x = 10
            for n in SIZES[:8]: s.paste(made[n], (x, y + 10)); x += n + 14
            x = 10
            for n in (16, 24, 32, 48): s.paste(made[n].resize((n * 176 // n,) * 2, Image.NEAREST), (x, y + 130)); x += 200
        s.save(a[3])
if __name__ == '__main__': main(sys.argv[1:])
