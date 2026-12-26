# Nasıl çalışır?

**Kafa takibi (`kafa.cpp`)** Jiroskop ne kadar döndüğünü söyler; hızlıdır ama zamanla kayar. İvme ölçer yukarının neresi olduğunu bilir ama titrer. Jiroskopla dönüp ivme ölçerle yavaşça düzeltiriz. Telefon dururken jiroskobun kendi hatasını da öğreniriz. Karenin ekrana çıkması zaman aldığı için yönü 30 ms ileriye tahmin ederiz. Telefon ters takılırsa görüntü kendini çevirir.

**Mercek düzeltmesi (`gozluk.h`)** Mercek görüntünün kenarlarını şişirir. Biz görüntüyü önceden ters yönde büzeriz, ikisi birbirini götürür. Her gözlük dört sayıyla anlatılır: mercek aralığı, ekran uzaklığı, eğrilik, dikey yer.

**Işık (`araclar/pisir.cpp`)** Odanın her noktasına düşen ışık bilgisayarda bir kez hesaplanıp resme yazılır. Pencere, lamba ve şömine ayrı renk kanallarında durduğu için telefon bunları ucuza karıştırıp gündüzü geceye çevirebilir.

**Eller (`el.cpp`)** İki küçük yapay zekâ modeli çalışır: biri görüntüde avucu arar, öbürü bulunan elin 21 eklemini çıkarır. El bir kez bulununca arama durur, bir sonraki karede aynı yere bakılır. Uzaklık, boyu bilinen elin görüntüde ne kadar büyük göründüğünden hesaplanır. Kare çekildiği andaki kafa yönü hatırlandığı için kafan dönse de el dünyada yerinde kalır. Telefon yavaş kalırsa hafif modele kendiliğinden geçer.

**Sağ el, sol el** Tek kamerada sağ elin avcu ile sol elin tersi neredeyse aynı görünür ve model bazen karıştırır. Motor, takip boyunca kanıt biriktirir: el taraf değiştiremez, yanlış okunan karede parmak derinliği geri çevrilir.

**İşaret ışını** Gözün biraz altındaki sabit bir noktadan avucun ortasına doğru gider. Omuzdan çıkarsa paneli göstermek için eli kameranın göremediği yere indirmek gerekiyordu. Nokta başa değil gövdeye bağlıdır, baş oynayınca işaret oynamaz. Elin uzaklığındaki titreme ışına karışmaz. Parmaklar birleşirken işaret, birleşme başlamadan önceki yerinde tutulur.

**Parmak boyları (`el_iskelet.h`)** Görüntüden gelen 21 nokta, kemik boyları sabit bir el iskeletine oturtulur. Uzaklık yanlış tahmin edilse de parmaklar uzamaz. Çizilen el modeli de aynı iskelete bağlıdır.

**Odada hareket, 6DoF (`konum.cpp`)** Kamera görüntüsündeki köşe gibi belirgin noktalar kareden kareye izlenir. Aynı nokta başın birkaç farklı yerinden görülünce hem noktanın hem başın yeri hesaplanır, gerçek ölçek ivme ölçerden gelir (yöntemin adı MSCKF). İzlenen noktalar en geç 0,3 saniyede bir düzeltmede kullanılır; uzaklığı bulunamayan noktaya oda ölçeğinde bir uzaklık varsayılır ("sonsuzda" demek her sürüklenmeyi haklı çıkarırdı). Yeri kesinleşen noktalar haritaya girer ve geri görülünce birikmiş kaymayı siler. Dış kütüphane yoktur. Görüntü yerinde duruyorsa baş da duruyor sayılır; yerinde dönen kişinin boynu sabit sayılır. İki kare arasını sensörler doldurur (`hareket.cpp`).

**Kamera-sensör uyumu (`ayarla.cpp`)** 6DoF açılmadan önce kişi başını sağa sola çevirir. Görüntünün kayışı ile jiroskobun söylediği dönüş karşılaştırılır; kameranın saat farkı, gerçek odağı, yönü ve görüntüye giren gözlük kenarı ölçülür. Telefonun bildirdiği değerlere güvenilmez.

**Sürüklenme koruması (`hareket.cpp`)** Kamera susarsa sensörle en çok 0,2 saniye idare edilir. Konum insan başının yapamayacağı bir şey söylerse (1,7 metreden uzak, çok hızlı) motor durdurulur, kişi başlangıca döner. Motor yalnızca baş bir saniye durunca başlar. Üç kez bozulursa 6DoF kapanır.

**Telefon ölçümü (`olcum.h`)** 6DoF açılmadan önce uygulama kapalı ve açık hâldeki akıcılığı ölçer. Tam ayar yetmezse hafif ayarı dener, o da yetmezse sebebini yazar ve 3DoF'ta kalır. Kullanırken de 10 saniyede bir bakar: telefon ısınırsa önce hafife iner. Oda karanlık ya da karşı taraf boşsa bunu telefonun eksiği saymaz.

**6DoF nasıl sınanıyor** `testler/konum_cek.cpp` evin odasını satır satır çeken, bulanıklaşan, gürültülü bir telefon kamerası gibi kaydeder; `hareket_dene.cpp` bütün zinciri bilinen yolla karşılaştırır. Bu, gerçek telefonun yerini tutmaz ama bozulan bir şeyi hemen gösterir.

**Bakarak seçme (`ev.cpp`)** Bakışın panele değdiği yer hesaplanır. Bir düğmede 1,1 saniye kalırsa seçilir. Ekrana dokunmak ya da kumandada A'ya basmak beklemeden seçer.

**Bilgisayar bağlantısı (`baglanti/`, `bilgisayar/`, `cekirdek/bilgisayar.cpp`)** Bilgisayar programı ekranı Desktop Duplication ile yakalar, ekran kartında H.264'e sıkıştırır ve UDP ile yollar. Telefon ağdaki sırayı ölçer: paketler beklemeye başlarsa hız hemen düşer, yetişmeyen kare hiç yollanmaz, böylece gecikme birikmez. Kaybolan paket birkaç milisaniyede yeniden istenir. Bağlantı kuralları soket bilmez; `testler/ag_dene.cpp` onları yavaş, kayıplı ve donan ağ taklitlerinde sınar.

**Güvenlik** İlk bağlanışta bilgisayar sorar ve iki ekranda aynı dört haneli kod görünür; araya giren biri aynı kodu tutturamaz (telefon anahtarını önceden taahhüt eder). Sonrası X25519 + XChaCha20-Poly1305 ile şifrelidir. İzinler bilgisayardaki pencereden silinebilir.

**Elle fare** Baş gösterir, parmaklar tıklar: baş takibi elden çok daha kesindir. Baş ve işaret parmağı birleşince imleç, parmaklar kapanmaya başlamadan önceki yerinde donar; eli oynatınca sürükler. Sağ tık düğmesi bir sonraki tıkı sağ tık yapar, ekranın yanındaki şerit kaydırır. İstenirse "İşaret: el" ile eski ışına dönülür.

**Yanlış okunan el (`el.cpp`)** Model yanıldığında çoğunlukla kendi güven puanı düşer ya da el bir karede imkânsız biçimde değişir. Öyle karelerde yer izlenir ama elin biçimi son doğru hâlinde kalır. Tıklama en az iki emin kare ister.

**Elini tanıt (`el_kural.h`)** Kişi altı kez parmaklarını açıp birleştirir. Arboris'in koşul keşfinden uyarlanan arama, iki grubu ayıran okunabilir eşikleri bulur. Kural, öğrenmede kullanılmamış turlarda sınanır; Wilson alt sınırı yetmezse ya da hazır kuraldan iyi değilse kullanılmaz.
