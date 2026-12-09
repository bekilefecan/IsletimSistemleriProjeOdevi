# İşletim Sistemleri dönem projesi

## Derleme ve yapılandırma kontrolü

Linux ortamında C11 derleyicisi, POSIX iş parçacıkları ve make kullanılır. Proje kökünde çalıştırın.

```sh
make
./sistem --kontrol deneyler/deney1.conf
./sistem --kontrol deneyler/deney2.conf
```

Kontrol çıktısında ilk dosya için A kapasitesi 6 ve dört iş parçacığı, ikinci dosya için A kapasitesi 20 ve yirmi iş parçacığı görünür. İki yapılandırmada da süre 60 saniye, işçi zamanlamaları 10 ms'dir. Kontrol modu yapılandırmayı okur ve hemen biter. Deney ölçümleri üretmez.

## Yapılandırmanın okunması

Süre saniye, her iş parçacığının zamanlaması milisaniye olarak ayrı alanlarda tutulur. A ve B tamponları kullanıldıkları dosyada tanımlanır. A tek başına da kullanılabilir. Bir tüketiciye ikinci bir tampon bağlanırsa işçi kaydında hem giriş hem çıkış bulunur. Boş satırlar ve çift eğik çizgiden sonraki açıklamalar atlanır. Bağlantı ve zamanlama satırları farklı sırada yazılabilir. Belirsiz çift tanımlar ve eksik başvurular program başlamadan bildirilir.

## Melih ve Fatih ile birleştirme

`src/config.h` içindeki Worker her işçinin rolünü, numarasını, girişini, çıkışını ve zamanlamasını içerir. Tampon dizilerinde A'nın indisi 0, B'nin indisi 1'dir. Kullanılmayan bağlantı ucu -1'dir.

`src/team.h` ortak çalışma arayüzüdür. Melih ve Fatih'in modüllerini bağlayan `src/team.c` eklendiğinde Makefile aynı yürütülebilir dosyada normal çalışma yolunu açar. Ek C dosyaları src/ veya src/common/ altında derlemeye alınır.

1. Başlatma işlevi, Melih'in tamponları ile Fatih'in izleme durumunu işçiler başlamadan oluşturur.
2. Her işçi çağrısı ayrı bir pthread içinde yürür. Üretim, tüketim ve tampon beklemeleri bu noktadan Melih'in modülüne yönlendirilir. Fatih'in olay kayıtları gerçek kilit ve tampon işlemlerinde alınır.
3. Süre dolunca durdurma isteği yayınlanır. Tampon koşulunda, süre bekleyişinde veya yapay kilitlenmede bekleyen işçinin bu isteğe yanıt verebilmesi gerekir. Kapanış işlevi işçilerin tuttuğu kilitlerde süresiz beklerse Deney 3 tamamlanamaz.
4. Başlatılan işçiler birleştirilir. Son kapatma çağrısı izleyicinin bitmesini sağlar, sayaçları sonuçlandırır ve kaynakları bırakır.

## İlk iki deneyin çalıştırılması

Ortak modüller bağlandıktan sonra proje kökünde aşağıdaki komutları sırayla çalıştırın. Logların etkisini karşılaştırılabilir tutmak için iki koşuda da aynı loglama ayarını kullanın.

```sh
make
./sistem deneyler/deney1.conf > deney1-terminal.txt 2>&1
./sistem deneyler/deney2.conf > deney2-terminal.txt 2>&1
```

Çıkış durumunu ve kayıtların sonundaki ölçümleri kontrol edin. Verimi, ortalama beklemeyi, işçi bazında bloke sürelerini ve kilitlenme sıklığını gerçek koşulardan rapora aktarın. Bu iki deneyde tampon kapasitesi ile işçi sayısı birlikte değişir.

## Ekip teslimi

Tam ekip sürümünde rapor docs/REPORT.pdf konumuna yerleştirilir. ZIP'e gerçek terminal çıktısı, yapılandırmalar, Makefile, README ve tüm kaynaklar eklenir. Örnek iç dizin öğrenci numarasıyla, yüklenen proje grup adıyla adlandırılır. GitHub'da temsilci yüklemeyi yapar, diğer iki üye kendi katkılarını commit eder ve ders ekibine salt okunur erişim verilir.
