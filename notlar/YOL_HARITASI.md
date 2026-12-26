# Yol haritası

- [x] **1. Ev** (telefonda, bilgisayarsız)
- [x] **2. Eller:** telefonda, bilgisayarsız
- [x] **3. Odada hareket (6DoF):** kendi konum motorumuz, telefon ölçümü, güvenli alan kafesi
- [ ] **4. Bilgisayarla bağlantı:** kendi görüntü aktarımımız. Telefon geç kalan kareyi atar, hep en yenisini gösterir. Hedef gecikme 100 ms altı
- [ ] **4. Kendi VR sistemimiz:** OpenXR oyunları (`bilgisayar/xr`, kendi kodumuz) ilk sürüm hazır; sırada Vulkan, sonra eski OpenVR oyunları (OpenComposite temelli)
- [ ] **5. SteamVR:** yalnızca bizde açılmayan oyunlar için yedek

**Fikirler:** sanal klavye, dış dünyayı görme penceresi, yerinde yürüme, kol sallayarak yürüme, uygulama rafı, 3D model ve 360 video gösterici.

**Ölçülenler (Redmi Note 13 Pro 4G, Wi-Fi, ALVR):** ağda bekleme ortalama 525 ms, görüntü açma 19 ms. Darboğaz telefon değil, biriken görüntülerdi.
