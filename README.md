# Avuç

Telefonu karton bir gözlüğe takınca açılan, açık kaynak bir VR evi. Hedef: pahalı bir başlık alamayanların da kendi evi, elleri ve oyunları olan bir VR sistemi kullanabilmesi.

**Durum:** v0.12. Ev, kafa takibi, mercek ayarı, kamerayla eller ve odada hareket (6DoF) telefonda çalışır. 6DoF açılmadan önce uygulama telefonu ölçer, yetmezse 3DoF ile devam eder. Bilgisayar ekranı kablosuz olarak eve gelir ve elle kullanılır. OpenXR kullanan VR oyunları (Direct3D 11/12) SteamVR olmadan, Avuç'un kendi VR sistemiyle açılır (ilk sürüm; içinde Orman adlı ebelemece oyunuyla. Yalnızca SteamVR/OpenVR kullanan oyunlar ve Vulkan/OpenGL henüz yok).

**Gizlilik:** Kamera yalnızca elleri bulmak için kullanılır. Kamera görüntüsü telefondan çıkmaz ve kaydedilmez. Ağ izni yalnızca izin verdiğin bilgisayara ev ağı içinden bağlanmak içindir; aktarım şifrelidir, sunucumuz yoktur. Sorun arama kaydı (İndirilenler/avuc_kayit) yalnızca sayı içerir: sensör değerleri ve nokta koordinatları.

## Kurallar

1. **İçine dokunamadığımız bir şeye bağlı olmayız.**
2. **Kaldırılması herkesi yıkacak şeylerin üstüne kurarız** (OpenGL ES 3, jiroskop, Camera2, H.264, UDP, OpenXR).
3. **Sürüm değil, özellik sorarız.** Varsa kullanır, yoksa yedek yola geçeriz.

## Klasörler

| Klasör | Ne var? |
|---|---|
| `cekirdek/` | Evin kendisi. Android'i de Windows'u da bilmez, yalnızca C++ ve OpenGL ES 3 |
| `android/` | İnce Android katmanı: ekran, sensör ve dosya adaptörleri |
| `varliklar/` | Hazır dosyalar: oda, ışık haritası, yazı atlası (`araclar/` üretir) |
| `araclar/` | Odayı kuran ve ışığı hesaplayan bilgisayar araçları |
| `testler/` | Her derlemede çalışan testler ve ekransız deneme çizimi |
| `notlar/` | Nasıl çalıştığını anlatan notlar ve yol haritası |

## Bir şeyi değiştirmek

- **Menü, renkler, ışık:** `cekirdek/ev.cpp`
- **Odadaki eşyalar:** `araclar/sahne.cpp`. Sonra ışığı yeniden hesapla (birkaç dakika sürer):
  ```
  g++ -std=c++17 -O3 -pthread araclar/pisir.cpp araclar/sahne.cpp -o pisir && ./pisir varliklar 100
  ```
- **Yazı tipi:** `python araclar/yazi.py font.ttf`

GitHub'a her gönderimde APK kendiliğinden derlenir ve **Releases** sayfasındaki `avuc-son` sürümüne konur.

`android/app/gelistirme.jks` herkese açık bir deneme anahtarıdır. Uygulama geniş kitleye duyurulmadan önce gizli bir anahtara geçilmelidir.

El modelleri (`varliklar/*.tflite`): Google MediaPipe Hands, Apache 2.0.

El biçimi (`araclar/kaynak/el.glb`): WebXR Input Profiles, MIT (`notlar/el-modeli-MIT.txt`).

Kişiye özel parmak kuralı (`cekirdek/el_kural.h`): yöntemi [Arboris](https://github.com/Sojo-JustHuman/Arboris) projesinin koşul keşfinden uyarlandı.

Şifreleme: Monocypher (BSD-2/CC0, `ucuncu/monocypher`).

Yazı tipi: Fira Sans (SIL Open Font License, `notlar/FiraSans-OFL.txt`).
