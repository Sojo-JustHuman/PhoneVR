# Nasıl çalışır?

**Kafa takibi (`kafa.cpp`)** Jiroskop ne kadar döndüğünü söyler; hızlıdır ama zamanla kayar. İvme ölçer yukarının neresi olduğunu bilir ama titrer. Jiroskopla dönüp ivme ölçerle yavaşça düzeltiriz. Telefon dururken jiroskobun kendi hatasını da öğreniriz. Karenin ekrana çıkması zaman aldığı için yönü 30 ms ileriye tahmin ederiz. Telefon ters takılırsa görüntü kendini çevirir.

**Mercek düzeltmesi (`gozluk.h`)** Mercek görüntünün kenarlarını şişirir. Biz görüntüyü önceden ters yönde büzeriz, ikisi birbirini götürür. Her gözlük dört sayıyla anlatılır: mercek aralığı, ekran uzaklığı, eğrilik, dikey yer.

**Işık (`araclar/pisir.cpp`)** Odanın her noktasına düşen ışık bilgisayarda bir kez hesaplanıp resme yazılır. Pencere, lamba ve şömine ayrı renk kanallarında durduğu için telefon bunları ucuza karıştırıp gündüzü geceye çevirebilir.

**Bakarak seçme (`ev.cpp`)** Bakışın panele değdiği yer hesaplanır. Bir düğmede 1,1 saniye kalırsa seçilir. Ekrana dokunmak ya da kumandada A'ya basmak beklemeden seçer.
