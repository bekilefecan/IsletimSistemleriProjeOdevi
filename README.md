# İşletim Sistemleri Proje Ödevi

Sakarya Üniversitesi Bilgisayar Mühendisliği, 2026–2027 Güz dönemi.

[GitHub proje deposu](https://github.com/bekilefecan/IsletimSistemleriProjeOdevi)

## Derleme

Linux ortamında C11 destekli derleyici, POSIX iş parçacıkları ve make gerekir. Proje kökünde çalıştırın.

```sh
make
./sistem --kontrol deneyler/deney1.conf
```

Kontrol seçeneği dosyayı doğrular ve işçi bağlantılarını gösterir. Deney başlatmak için yalnızca yapılandırma dosyasını argüman olarak verin.

## Beş deneyin çalıştırılması

Aşağıdaki komutları sırayla çalıştırıp her birinin tamamlanmasını bekleyin. Tüm dosyalarda çalışma süresi 60 saniyedir. `LOG=2` üretim, tüketim, aktarım ve senkronizasyon olaylarını kaydeder. Kilitlenme bildirimi ve ölçüm özeti program tarafından ayrıca yazılır. `DENEY3=1` yalnızca üçüncü koşuda iki tüketiciye tampon kilitlerini zıt sırada isteme davranışı verir.

```sh
mkdir -p ciktilar
LOG=2 DENEY3=0 ./sistem deneyler/deney1.conf > ciktilar/deney1.txt 2>&1
LOG=2 DENEY3=0 ./sistem deneyler/deney2.conf > ciktilar/deney2.txt 2>&1
LOG=2 DENEY3=1 ./sistem deneyler/deney3.conf > ciktilar/deney3.txt 2>&1
LOG=2 DENEY3=0 ./sistem deneyler/deney4.conf > ciktilar/deney4.txt 2>&1
LOG=2 DENEY3=0 ./sistem deneyler/deney5.conf > ciktilar/deney5.txt 2>&1
```

| Deney | Üreticiler | Tüketiciler | Tamponlar |
|---|---|---|---|
| 1. Düşük yük | 2 × 10 ms | 2 × 10 ms | A[6] |
| 2. Yüksek yük | 10 × 10 ms | 10 × 10 ms | A[20] |
| 3. Kilitlenme | 4 × 10 ms | 5 × 10 ms | A[5], B[5] |
| 4. Darboğaz | 4 × 50 ms | 10 × 10 ms | A[5] |
| 5. Döngüsel bağımlılık | 2 × 100 ms | 10 × 10 ms | A[5], B[5] |

Beşinci deneyde iki üretici de A’ya yazar. İki tüketici A’dan B’ye, altı tüketici B’den A’ya aktarır. Diğer iki tüketici A’dan öğe alır.

## Yapılandırma ve ölçüm

Tamponlar A ve B ile adlandırılır. Örneğin `A[6]` altı öğelik tampon tanımlar. `P1>A` bir üreticiyi A’ya bağlar. `A>C1>B`, C1’in A’dan alıp işledikten sonra B’ye yazmasını sağlar. `t:60` saniye, `P1:10` milisaniye cinsindendir. Boş satırlar ve çift eğik çizgiden sonraki açıklamalar atlanır. Bir yapılandırmada en az üç işçi olmalıdır.

Ana iş parçacığı toplam süreyi `sleep()` ile bekler. İşçiler milisaniyelik süreler için `nanosleep()` kullanır. Tampon erişimi mutex ve koşul değişkenleriyle düzenlenir. Olay izleyicisi kilit sahipliğini, tampon beklemelerini ve öğe işlemlerini kaydeder.

Tüketim verimi, tamamlanan tampon çıkarma işlemlerinin ölçüm süresine bölünmesiyle hesaplanır. Aktarım yapan bir tüketicinin kaynak tampondan çıkarması da bu sayıya girer. Çıkışa yazması aktarım sütununda ayrıca gösterilir. İşçi bazındaki bloke süresi, kilit, boş tampon ve dolu tampon beklemelerinin toplamıdır.

Teslim paketindeki `docs/REPORT.pdf` beş koşuyu değerlendirir. `ciktilar/` dizini tam terminal kayıtlarını içerir.
