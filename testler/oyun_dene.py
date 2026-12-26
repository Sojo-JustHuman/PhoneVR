# Oyun karesi baş dönüşüyle doğru örtülüyor mu: karenin çizildiği yön değişse de ekrandaki dünya aynı kalmalı
import os, subprocess, sys
EN, BOY = 1200, 540
def al(oyun, yaw, pitch):
    r = subprocess.run([sys.argv[1], "/tmp/oy.ham", str(EN), str(BOY), "18", str(yaw), str(pitch)], env={**os.environ, "OYUN": oyun}, capture_output=True, text=True)
    assert "hatasi" not in r.stdout and "golgelendirici" not in r.stdout, r.stdout
    return open("/tmp/oy.ham", "rb").read()
kotu = 0
for yaw, pitch, oyun in [(0, 0, "8,0"), (20, 5, "12,5"), (-15, -10, "-15,-2"), (30, 0, "25,6")]:
    a, b = al(f"{yaw},{pitch}", yaw, pitch), al(oyun, yaw, pitch); fark = []
    for goz in (0, 1):
        for y in range(BOY // 2 - 90, BOY // 2 + 90, 6):
            for x in range(EN // 4 + goz * EN // 2 - 90, EN // 4 + goz * EN // 2 + 90, 6):
                i = (y * EN + x) * 4; fark.append(max(abs(a[i + k] - b[i + k]) for k in range(3)))
    fark.sort(); p95 = fark[len(fark) * 95 // 100]; parlak = sum(a[(BOY // 2 * EN + EN // 4) * 4: (BOY // 2 * EN + EN // 4) * 4 + 3]); ol = p95 < 8 and parlak > 60; kotu += not ol
    print("tamam " if ol else "HATA  ", f"bas {yaw},{pitch} kare {oyun}: fark p95 {p95}")
print("Hepsi tamam" if not kotu else f"{kotu} hata"); sys.exit(kotu > 0)
