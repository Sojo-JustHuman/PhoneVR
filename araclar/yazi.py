"""Yazı tipinden uzaklık alanı (SDF) atlası üretir: cekirdek/yazi_verisi.h
Uzaklık alanı sayesinde yazı VR'da yakından da uzaktan da net kalır.
Kullanım: python araclar/yazi.py <font.ttf> [ağırlık]"""
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy.ndimage import distance_transform_edt as edt

HARF = "".join(chr(c) for c in range(32, 127)) + "çğıöşüÇĞİÖŞÜâîû·…–−°×"
BOY, KAT, PAY, EN, YUK = 40, 8, 5, 512, 512   # atlas harf boyu, büyütme, kenar payı
f = ImageFont.truetype(sys.argv[1], BOY * KAT)
if len(sys.argv) > 2:
    f.set_variation_by_axes([float(sys.argv[2])])
ust, alt = f.getmetrics()
atlas, x, y, satir, kayit = np.zeros((YUK, EN), np.uint8), 0, 0, 0, []
for h in HARF:
    x0, y0, x1, y1 = f.getbbox(h)
    ileri = f.getlength(h) / KAT / BOY
    if x1 <= x0 or h == " ":
        kayit.append((ord(h), 0, 0, 0, 0, 0, 0, ileri)); continue
    x0, y0 = x0 // KAT * KAT, y0 // KAT * KAT
    w, k = -(-(x1 - x0) // KAT) + 2 * PAY, -(-(y1 - y0) // KAT) + 2 * PAY
    im = Image.new("L", (w * KAT, k * KAT))
    ImageDraw.Draw(im).text((PAY * KAT - x0, PAY * KAT - y0), h, 255, f)
    a = np.asarray(im) > 127
    d = (edt(a) - edt(~a))[KAT // 2::KAT, KAT // 2::KAT] / KAT
    g = np.clip(128 + d / PAY * 127, 0, 255).astype(np.uint8)
    if x + w > EN: x, y, satir = 0, y + satir, 0
    assert y + k <= YUK, "atlas doldu"
    atlas[y:y + k, x:x + w] = g
    kayit.append((ord(h), x, y, w, k, (x0 / KAT - PAY) / BOY, (y0 / KAT - PAY - ust / KAT) / BOY, ileri))
    x += w; satir = max(satir, k)
kul = y + satir
yuk = 1
while yuk < kul: yuk *= 2
atlas = atlas[:yuk]
with open("cekirdek/yazi_verisi.h", "w") as o:
    o.write("// araclar/yazi.py tarafından üretildi, elle değiştirme.\n#pragma once\n#include <cstdint>\n")
    o.write("struct Harf { uint16_t kod, x, y, en, boy; float sol, ust, ileri; };  // sol/ust/ileri: yazı boyuna oranla\n")
    o.write(f"const int YAZI_EN = {EN}, YAZI_BOY = {yuk}; const float YAZI_PX = {BOY}, YAZI_PAY = {PAY};\nconst Harf HARFLER[] = {{\n")
    for k in kayit: o.write("{%d,%d,%d,%d,%d,%.4ff,%.4ff,%.4ff},\n" % k)
    o.write("};\n")
atlas.tofile("varliklar/yazi.ham")
print(len(kayit), "harf,", atlas.shape)
