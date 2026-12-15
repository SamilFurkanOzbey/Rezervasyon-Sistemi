# Günlük Salon Rezervasyon Sistemi (C99)

Birden fazla salonun bulunduğu bir tesiste tek günlük (`00:00 – 24:00`) salon rezervasyonlarını yöneten, zaman çakışmalarını kontrol eden, dolu salonlar için alternatif saat ve komşu salon önerileri sunan, iptal edilen kayıtların yerine bekleme kuyruğundan otomatik atama yapan ve çok adımlı **Undo / Redo** destekleyen C99 tabanlı konsol uygulamasıdır.

---

## İçindekiler
- [Proje Ekibi ve Modül Dağılımı](#proje-ekibi-ve-modül-dağılımı)
- [Sistem Kuralları ve Mimari](#sistem-kuralları-ve-mimari)
- [Kullanılan Veri Yapıları ve Algoritmalar](#kullanılan-veri-yapıları-ve-algoritmalar)
- [Karmaşıklık Analizi](#karmaşıklık-analizi)
- [Dosya Yapısı](#dosya-yapısı)
- [Kurulum, Derleme ve Test](#kurulum-derleme-ve-test)
- [Kullanım ve Komutlar](#kullanım-ve-komutlar)
- [Girdi / Çıktı Dosya Formatları](#girdi--çıktı-dosya-formatları)

---

## Proje Ekibi ve Modül Dağılımı

Proje üç bağımsız modül halinde tasarlanmış ve modüller arası iletişim `.h` sözleşme dosyaları üzerinden sağlanmıştır:

| Rol | Geliştirici | Sorumlu Dosyalar | Sorumluluk Alanı |
| :--- | :--- | :--- | :--- |
| **Kişi 1** | Mehmet Ali Toros | `kisi1_sozlesme.h`, `kisi1_modul.c` | `IntervalTree` (çakışma kontrolü), `AVLTree` (ana kayıt deposu), `MergeSort`, `QuickSort` ve `Binary Search` |
| **Kişi 2** | Şamil Furkan Özbey | `kisi2_sozlesme.h`, `kisi2_modul.c` | `MinHeap` (bitiş saati takibi), `WaitQueue` (öncelikli bekleme kuyruğu), `ActionStack` (Undo/Redo), `RoomGraph` ve `Dijkstra` |
| **Kişi 3** | Sevban Kurban | `kisi3_sozlesme.h`, `booking_engine.c`, `main.c` | Merkezi rezervasyon motoru, alternatif saat/salon önerileri, otomatik yeniden yerleştirme, gruplu Undo/Redo, CSV/JSON I/O ve CLI arayüzü |

---

## Sistem Kuralları ve Mimari

* **Zaman Temsili:** Saatler gün içinde dakika cinsinden (`0` ile `1440` arası) tutulur (örneğin `09:30` $\rightarrow$ `570`).
* **Yarı Açık Zaman Aralığı:** Toplantı saatleri `[start_min, end_min)` olarak tanımlıdır. Bitişik toplantılar (`09:00–10:00` ve `10:00–11:00`) çakışmaz. Çakışma koşulu:
  $$\text{a.start\_min} < \text{b.end\_min} \;\land\; \text{b.start\_min} < \text{a.end\_min}$$
* **Veri Senkronizasyonu ve Yaşam Döngüsü (`ReservationStatus`):**
  * `ACTIVE`: Çakışma yoksa talep onaylanır; atomik olarak `AVLTree`, `IntervalTree` ve `MinHeap` içine eklenir.
  * `PENDING`: Salon doluysa talep yüksek öncelik (`priority`) öne gelecek şekilde yalnızca `WaitQueue` bağlı listesinde bekletilir.
  * `COMPLETED`: Simülasyon saati ilerletildiğinde bitiş saati gelen aktif toplantılar `MinHeap` tepesinden çekilerek tamamlandı durumuna geçirilir.
  * `CANCELLED`: Kullanıcı iptali veya başlangıç saati geçmiş bekleyen taleplerin düşürülmesi durumunda kayıt bu statüde `AVLTree` üzerinde saklanır.

---

## Kullanılan Veri Yapıları ve Algoritmalar

1. **AVL Ağacı (`AVLTree`):** Onaylanan, tamamlanan ve iptal edilen tüm kayıtların ID bazlı ana deposudur. Dengeleme rotasyonları ile her durumda $O(\log n)$ arama, ekleme ve silme sağlar.
2. **Interval Tree (`IntervalTree`):** Aktif rezervasyonların saat aralıklarını tutar. Her düğümde alt ağacın en büyük bitiş saati (`max_end`) saklanarak çakışma sorgularında gereksiz alt ağaçlar budanır.
3. **Min-Heap (`MinHeap`):** Aktif toplantıları bitiş saatine (`end_min`) göre sıralı tutar; zaman ilerletildiğinde süresi dolan kayıtların $O(1)$ sürede görülmesini sağlar.
4. **Öncelikli Bekleme Kuyruğu (`WaitQueue`):** Bağlı liste tabanlıdır; yüksek öncelikli (eşitlikte erken başvuran) talebi önde tutar ve iptal sonrası boşalan aralığa sığan ilk uygun talebi (`wqueue_pop_fitting`) otomatik olarak çeker.
5. **Yığın (`ActionStack`):** Dinamik dizi tabanlı Undo/Redo yığınlarıdır. `group_id` mekanizması sayesinde bir iptal ve onun tetiklediği otomatik atama işlemi tek adımda geri/ileri alınabilir.
6. **Salon Grafı ve Dijkstra (`RoomGraph`):** En fazla 32 salonluk (`MAX_ROOMS`) komşuluk matrisi üzerinde Dijkstra en kısa yol algoritması ile dolu salona en yakın müsait salonu bulur.
7. **MergeSort, QuickSort ve Binary Search:** Aynı salonda boş zaman dilimi ararken kararlı `MergeSort`, CSV yükleme/kaydetme sırasında ID sıralama ve tekrar kontrolünde `QuickSort` + `Binary Search` kullanılır.

---

## Karmaşıklık Analizi

Tabloda $n$ sistemdeki kayıt sayısını, $w$ bekleme kuyruğundaki talep sayısını ve $V$ salon sayısını ($V \le 32$) ifade eder:

| İşlem / Fonksiyon | Ortalama Zaman | En Kötü Zaman | Ek Bellek | Açıklama |
| :--- | :---: | :---: | :---: | :--- |
| `system_request_booking` (Onay) | $O(\log n)$ | $O(n)$ | $O(1)$ | `AVLTree` + `MinHeap` + düz BST tabanlı `IntervalTree` eklemesi |
| `system_request_booking` (Çakışma + Öneri) | $O(n \log n + w + V^2)$ | $O(n \log n + w + V \cdot n)$ | $O(n + V)$ | Kuyruğa ekleme + `MergeSort` boşluk taraması + `Dijkstra` |
| `system_cancel_reservation` | $O(n + w)$ | $O(n + w)$ | $O(1)$ | Yapılardan silme + kuyruktan aralığa sığan uygun talep arama |
| `system_advance_time` | $O(k \log n + w)$ | $O(k \cdot n + w)$ | $O(w)$ | Biten $k$ toplantıyı tamamlama + süresi geçen bekleyenleri düşürme |
| `system_undo` / `system_redo` | $O(n + w)$ | $O(n + w)$ | $O(1)$ | Aynı `group_id` altındaki bağlı adımların geri/ileri alınması |

---

## Dosya Yapısı

```text
Rezervasyon-Sistemi/
├── common.h             # Ortak veri tipleri, sabitler ve yarı açık aralık fonksiyonları
├── kisi1_sozlesme.h     # Kişi 1 modül arayüzü (IntervalTree, AVLTree, Sort/Search)
├── kisi1_modul.c        # Kişi 1 veri yapıları ve birim testleri (-DTEST_KISI1)
├── kisi2_sozlesme.h     # Kişi 2 modül arayüzü (MinHeap, WaitQueue, Stack, RoomGraph)
├── kisi2_modul.c        # Kişi 2 veri yapıları ve birim testleri (-DTEST_KISI2)
├── kisi3_sozlesme.h     # Kişi 3 rezervasyon motoru ve I/O arayüzü
├── booking_engine.c     # Ana iş mantığı, öneri algoritmaları, Undo/Redo, CSV/JSON I/O
├── main.c               # Numaralı menü ve komut satırı arayüzü (CLI), görsel takvim
├── test_engine.c        # Uçtan uca entegrasyon ve senaryo testleri
├── Makefile             # Derleme ve otomatik test kuralları
└── baslat.bat           # Windows için hızlı derleme ve çalıştırma betiği
```

---

## Kurulum, Derleme ve Test

Projeyi derlemek için **GCC (C99)** uyumlu bir derleyici (MinGW-w64, Clang veya GCC) yeterlidir.

### Makefile ile Derleme ve Test
```bash
# Ana uygulamayı ve entegrasyon testlerini derle
mingw32-make

# Tüm modül birim testlerini ve senaryo testlerini çalıştır
mingw32-make test

# Oluşan ikili dosyaları temizle
mingw32-make clean
```

### Manuel GCC Komutları
```bash
# Ana programı derleme ve çalıştırma
gcc -std=c99 -Wall -Wextra -g -I. main.c booking_engine.c kisi1_modul.c kisi2_modul.c -o rezervasyon.exe
./rezervasyon.exe

# Kişi 1 ve Kişi 2 birim testleri
gcc -std=c99 -Wall -Wextra -g -I. -DTEST_KISI1 kisi1_modul.c -o test_kisi1.exe && ./test_kisi1.exe
gcc -std=c99 -Wall -Wextra -g -I. -DTEST_KISI2 kisi2_modul.c -o test_kisi2.exe && ./test_kisi2.exe

# Sistem entegrasyon testi
gcc -std=c99 -Wall -Wextra -g -I. test_engine.c booking_engine.c kisi1_modul.c kisi2_modul.c -o test_engine.exe && ./test_engine.exe
```

> **Windows Kullanıcıları:** `baslat.bat` dosyasına çift tıklayarak projeyi otomatik derleyip başlatabilirsiniz.

---

## Kullanım ve Komutlar

Program başlatıldığında aynı dizinde `rooms.csv` ve `reservations.csv` dosyaları varsa otomatik olarak yüklenir. İsterseniz dosya yollarını argüman olarak da verebilirsiniz:
```bash
./rezervasyon.exe rooms.csv reservations.csv
```

Uygulama hem `0–9` arası numaralı etkileşimli menüyü hem de doğrudan komut satırı girişini destekler:

| Menü | Komut | Açıklama |
| :---: | :--- | :--- |
| `[1]` | `book <salon> <kul> <bas> <bit> [oncelik]` | Yeni rezervasyon oluşturur; doluysa kuyruğa alır ve alternatif önerir (`örn: book 0 101 09:30 11:00 2`) |
| `[2]` | `list [all \| active \| waitlist]` | Kayıtları başlangıç saatine göre sıralı listeler |
| `[3]` | `cancel <id>` | Rezervasyonu iptal eder; boşalan yere kuyruktan uygun talep varsa otomatik atar |
| `[4]` | `undo` | Son işlem grubunu geri alır |
| `[5]` | `redo` | Geri alınan işlem grubunu tekrar uygular |
| `[6]` | `advance <HH:MM>` | Simülasyon saatini ilerletir; bitenleri tamamlar, süresi geçen bekleyenleri düşürür |
| `[7]` | `find <id>` / `path <kaynak> <hedef>` | ID ile kayıt arar veya iki salon arasındaki en kısa yolu bulur |
| `[8]` | `save <csv\|json> <dosya>` / `load` / `rooms` | Kayıtları CSV/JSON olarak kaydeder veya dosyadan veri yükler |
| `[9]` | `takvim` / `yapilar` | 15 dakikalık bloklarla görsel salon takvimini ve bellekteki veri yapılarının canlı durumunu gösterir |
| `[0]` | `quit` / `exit` | Programdan çıkar |

---

## Girdi / Çıktı Dosya Formatları

### `rooms.csv` (Salon Grafı)
İlk veri satırı toplam salon sayısını, takip eden satırlar çift yönlü koridor/mesafe ağırlıklarını belirtir:
```csv
4
room_a,room_b,weight
0,1,15
1,2,20
0,3,35
2,3,10
```

### `reservations.csv` (Rezervasyon Kayıtları)
Saatler `HH:MM` veya dakika (`570`) formatında verilebilir. Durum sütunu isteğe bağlıdır:
```csv
id,room_id,user_id,start_min,end_min,priority,status
1,0,101,09:00,10:30,2,ACTIVE
2,0,102,10:00,11:00,3,PENDING
3,1,105,660,750,1,ACTIVE
```
