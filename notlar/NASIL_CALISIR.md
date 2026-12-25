# Nasıl çalışır?

**Kafa takibi (`kafa.cpp`)** Jiroskop ne kadar döndüğünü söyler; hızlıdır ama zamanla kayar. İvme ölçer yukarının neresi olduğunu bilir ama titrer. Jiroskopla dönüp ivme ölçerle yavaşça düzeltiriz. Telefon dururken jiroskobun kendi hatasını da öğreniriz. Karenin ekrana çıkması zaman aldığı için yönü 30 ms ileriye tahmin ederiz. Telefon ters takılırsa görüntü kendini çevirir.

**Mercek düzeltmesi (`gozluk.h`)** Mercek görüntünün kenarlarını şişirir. Biz görüntüyü önceden ters yönde büzeriz, ikisi birbirini götürür. Her gözlük dört sayıyla anlatılır: mercek aralığı, ekran uzaklığı, eğrilik, dikey yer.

**Işık (`araclar/pisir.cpp`)** Odanın her noktasına düşen ışık bilgisayarda bir kez hesaplanıp resme yazılır. Pencere, lamba ve şömine ayrı renk kanallarında durduğu için telefon bunları ucuza karıştırıp gündüzü geceye çevirebilir.

**Eller (`el.cpp`)** İki küçük yapay zekâ modeli çalışır: biri görüntüde avucu arar, öbürü bulunan elin 21 eklemini çıkarır. El bir kez bulununca arama durur, bir sonraki karede aynı yere bakılır. Uzaklık, boyu bilinen elin görüntüde ne kadar büyük göründüğünden hesaplanır. Kare çekildiği andaki kafa yönü hatırlandığı için kafan dönse de el dünyada yerinde kalır. Telefon yavaş kalırsa hafif modele kendiliğinden geçer.

**Sağ el, sol el** Tek kamerada sağ elin avcu ile sol elin tersi neredeyse aynı görünür ve model bazen karıştırır. Motor, takip boyunca kanıt biriktirir: el taraf değiştiremez, yanlış okunan karede parmak derinliği geri çevrilir.

**İşaret ışını** Gözün biraz altındaki sabit bir noktadan avucun ortasına doğru gider. Omuzdan çıkarsa paneli göstermek için eli kameranın göremediği yere indirmek gerekiyordu. Nokta başa değil gövdeye bağlıdır, baş oynayınca işaret oynamaz. Elin uzaklığındaki titreme ışına karışmaz. Parmaklar birleşirken işaret, birleşme başlamadan önceki yerinde tutulur.

**Bakarak seçme (`ev.cpp`)** Bakışın panele değdiği yer hesaplanır. Bir düğmede 1,1 saniye kalırsa seçilir. Ekrana dokunmak ya da kumandada A'ya basmak beklemeden seçer.
