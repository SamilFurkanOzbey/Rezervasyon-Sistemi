# Günlük Salon Rezervasyon ve Çizelgeleme Sistemi — Proje Raporu

**Hazırlayan:** Sevban Kurban  
**Programlama Dili ve Standart:** C (ISO C99)  
**Tarih:** Aralık 2026  

---

## 1. Proje Özeti ve Problem Tanımı

Bu projede, çok salonlu bir yerleşkede **tek günlük (`00:00 - 24:00`)** salon rezervasyon taleplerini yöneten, çakışmaları tespit edip alternatif saat ve yakın salon önerileri üreten, iptal durumunda bekleme kuyruğundan otomatik yerleştirme yapan ve tüm kullanıcı işlemlerini geri/ileri alabilen (**Undo/Redo**) modüler bir **Salon Rezervasyon ve Çizelgeleme Sistemi** geliştirilmiştir.

Sistem, farklı veri yapılarını ve algoritmaları tek bir orkestrasyon motoru altında birleştirerek her bir sorgu ve güncelleme işlemini kendi problemine en uygun veri yapısı üzerinde çalıştırır:

* **Zaman Temsili (Günlük Program):** Gün içerisindeki tüm saatler `0` ile `1440` arasında dakika cinsinden tam sayı olarak tutulur (örneğin `09:30` -> `570`).
* **Yarı Açık Zaman Aralığı:** Rezervasyonlar `[start_min, end_min)` yarı açık aralığı olarak modellenir (`0 <= start_min < end_min <= 1440`). Bu sayede `09:00 - 10:00` ile `10:00 - 11:00` gibi uç uca bitişik toplantılar çakışma oluşturmaz; iki aralığın çakışma koşulu `a.start_min < b.end_min && b.start_min < a.end_min` olarak tanımlanmıştır (`common.h`).

**Tek Doğru Kayıt (Single Source of Truth) Prensibi:** Sistemde onaylanmış, tamamlanmış ve iptal edilmiş tüm rezervasyonların asıl kaydı yalnızca **AVL Ağacı** (`avl_index`) üzerinde tutulur. `IntervalTree`, `MinHeap`, `WaitQueue` ve `ActionStack` yapılarındaki kayıtlar yalnızca ilgili veri yapısının sıralama/arama ihtiyacına hizmet eden değer kopyalarıdır. Bekleme kuyruğundaki (`STATUS_PENDING`) talepler ise kuyruktan çıkana kadar yalnızca `WaitQueue` içinde yer alır.

---

## 2. Sistem Mimarisi ve Modüler Yapı

Proje, başlık dosyalarıyla tanımlanmış net arayüz sözleşmeleri üzerinden üç katmanlı modüler bir mimariye ayrılmıştır:

1. **Ağaç, Sıralama ve Arama Modülü (`kisi1_sozlesme.h`):** Çakışma sorguları için `IntervalTree`, birincil kayıt deposu olarak ID tabanlı `AVLTree`, sıralama için `MergeSort` ve `QuickSort`, hızlı ID doğrulaması için `Binary Search`.
2. **Çizelgeleme, Kuyruk, Yığın ve Graf Modülü (`kisi2_sozlesme.h`):** Bitiş zamanı takibi için `MinHeap`, öncelikli bekleme listesi için bağlı liste tabanlı `WaitQueue`, işlem geçmişi için `ActionStack` ve salonlar arası mesafe hesabı için komşuluk matrisi tabanlı `RoomGraph` (`Dijkstra`).
3. **Rezervasyon Motoru, Dosya G/Ç ve Kullanıcı Arayüzü (`kisi3_sozlesme.h`, `booking_engine.c`, `main.c` — Sevban Kurban):** Tüm veri yapılarının senkronizasyonu, durum geçişleri, çakışma çözüm önerileri, otomatik yeniden çizelgeleme, gruplu Undo/Redo, CSV/JSON kalıcılığı ve etkileşimli menü/CLI arayüzü.

```mermaid
flowchart TD
    CLI["Kullanici Arayuzu (main.c)"] --> Engine["Rezervasyon Motoru (booking_engine.c)"]
    Engine --> AVL["AVL Tree (ID Bazli Ana Kayit Deposu)"]
    Engine --> ITree["Interval Tree (Aralik Cakisma Kontrolu)"]
    Engine --> Heap["Min-Heap (En Erken Biten Aktif Kayit)"]
    Engine --> WQueue["WaitQueue (Oncelikli Bekleme Kuyrugu)"]
    Engine --> Stacks["Undo / Redo Stack (Gruplu Islem Gecmisi)"]
    Engine --> Graph["RoomGraph & Dijkstra (Salon Mesafeleri)"]
    Engine --> Sort["MergeSort, QuickSort & Binary Search"]
    Engine --> IO["CSV & JSON Dosya Girdi / Cikti"]
```

### Rezervasyon Yaşam Döngüsü (Durum Geçişleri)

Durum (`ReservationStatus`) güncellemeleri veri tutarlılığını korumak amacıyla yalnızca `booking_engine.c` tarafından gerçekleştirilir:

* Yeni talep çakışmasız ise doğrudan **`ACTIVE`** olur (`AVLTree`, `IntervalTree` ve `MinHeap`'e eklenir).
* Yeni talep dolu bir saat dilimine denk gelirse **`PENDING`** durumuyla öncelik sırasına göre `WaitQueue`'ya alınır.
* Aktif bir rezervasyon iptal edildiğinde durumu **`CANCELLED`** olur; boşalan aralığa sığan en yüksek öncelikli `PENDING` talep varsa otomatik olarak **`ACTIVE`** durumuna yükseltilir.
* Zaman ilerletildiğinde (`system_advance_time`) bitiş saati gelen aktif kayıtlar **`COMPLETED`**, başlangıç saati geçmiş bekleyen kayıtlar **`CANCELLED`** durumuna geçer.

---

## 3. Kullanılan Veri Yapıları ve Algoritmalar

| Veri Yapısı / Algoritma | Sistemdeki Görevi | Tasarım Tercihi ve Gerekçesi |
| :--- | :--- | :--- |
| **AVL Tree** | Tüm kayıtların `id` anahtarına göre saklanması ve güncellenmesi | Kendi kendini dengeleyen yapısı sayesinde her durumda garantili `O(log n)` arama, ekleme ve silme sağlar. |
| **Interval Tree** | Belirli bir salonda `[start_min, end_min)` aralığında çakışma tespiti | Her düğümde alt ağacın maksimum bitiş değeri (`max_end`) tutularak gereksiz dallar budanır. *(Not: Düz BST tabanlı olduğu için sıralı eklemelerde en kötü durum `O(n)`'dir.)* |
| **Min-Heap** | Aktif rezervasyonlar arasından bitiş saati (`end_min`) en yakın olanın takibi | Zaman ilerletildiğinde (`system_advance_time`) süresi dolan toplantıları `O(1)` sürede tespit edip `O(log n)` sürede çıkarmayı sağlar. |
| **Öncelikli Bekleme Kuyruğu (`WaitQueue`)** | Dolu salon taleplerinin öncelik (`priority`) ve başvuru sırasına (FIFO) göre bekletilmesi | Yüksek öncelikli talepler öne yerleştirilir (`O(w)` ekleme); iptal anında boşalan aralığa tamamen sığan ilk talep `wqueue_pop_fitting` ile seçilir. |
| **Yığın (`ActionStack`)** | Undo ve Redo geçmişinin tutulması | Dinamik büyüyen dizi üzerinde `group_id` etiketiyle birden fazla alt adımı (ör. iptal + otomatik yerleştirme) tek bir kullanıcı işlemi olarak geri/ileri alır. |
| **Graf & Dijkstra (`RoomGraph`)** | Dolu salona en yakın boş alternatif salonların bulunması ve yol tarifi | Salon sayısı üst sınırı sabit (`MAX_ROOMS = 32`) olduğundan komşuluk matrisi ve dizi tabanlı Dijkstra `O(V^2)` zamanda önbellek dostu çalışır. |
| **MergeSort** | Aynı salonda boş saat ararken ve kayıt listelerken başlangıç saatine göre sıralama | Kararlı (stable) ve her durumda `O(n log n)` garantili olduğu için zaman dilimi taramasında tercih edilmiştir. |
| **QuickSort & Binary Search** | CSV yükleme ve dışa aktarma sırasında ID sıralaması ve mükerrer ID kontrolü | Mevcut kayıtlar `QuickSort` ile ID'ye göre sıralanır, yeni okunan satırların ID çakışması `Binary Search` ile `O(log n)` sürede denetlenir. |

---

## 4. Rezervasyon Motoru İş Akışları (Sevban Kurban)

### 4.1. Rezervasyon Talebi ve Çakışma Çözüm Önerileri
`booking_engine.c` içindeki `system_request_booking` fonksiyonu çağrıldığında önce salon numarası, zaman aralığının geçerliliği ve başlangıç saatinin mevcut simülasyon zamanından (`current_min`) küçük olup olmadığı denetlenir. Çakışma yoksa kayıt onaylanır; çakışma varsa talep bekleme kuyruğuna alınır ve iki aşamalı öneri algoritması çalıştırılır:

1. **Aynı Salonda En Yakın Boş Zaman Aralığı (`ayni_salon_saat_oner`):** İlgili salondaki aktif rezervasyonlar dışa aktarılıp `MergeSort` ile başlangıç saatine göre sıralanır. `current_min` ile `1440` (gün sonu) arasındaki tüm boşluklar taranarak istenen toplantı süresinin (`end_min - start_min`) sığabildiği ve talep edilen başlangıç saatine mutlak farkı en küçük olan zaman dilimi hesaplanır.
2. **Aynı Saatte En Yakın Boş Salonlar (`diger_salonlari_oner`):** `graph_dijkstra` ile talep edilen salondan diğer tüm ulaşılabilir salonlara en kısa geçiş maliyetleri hesaplanır. Salonlar mesafeye göre küçükten büyüğe sıralanır ve `itree_has_conflict` ile kontrol edilerek istenen saatte boş olan en yakın salonlar öneri listesine eklenir.

### 4.2. İptal ve Otomatik Yeniden Planlama
`system_cancel_reservation` hem aktif hem de bekleme kuyruğundaki kayıtları iptal edebilir:
* **Aktif Kayıt İptali:** Kayıt `IntervalTree` ve `MinHeap` yapılarından çıkarılır, `AVLTree` üzerindeki durumu `STATUS_CANCELLED` yapılır. Ardından boşalan zaman penceresinin geçmişte kalmayan kısmı `[max(start_min, current_min), end_min)` hesaplanarak `wqueue_pop_fitting` çağrılır. Kuyrukta bu pencereye tamamen sığan en yüksek öncelikli talep varsa otomatik olarak aktifleştirilir.
* **Bekleyen Kayıt İptali:** Kayıt `WaitQueue`'dan çıkarılır ve geçmiş izlenebilirliği için `STATUS_CANCELLED` durumuyla `AVLTree`'ye eklenir.

### 4.3. Atomik (Gruplu) Undo / Redo Tasarımı
Bir aktif rezervasyon iptal edildiğinde aynı anda bekleme kuyruğundan başka bir rezervasyon otomatik yerleşebilmektedir. Bu iki değişiklik kullanıcı açısından **tek bir komuttan** doğduğu için her ikisine aynı `group_id` atanır (`ACTION_CANCEL` + `ACTION_AUTO_RESCHEDULE`). `system_undo` ve `system_redo`, yığının tepesindeki aynı `group_id` değerine sahip tüm adımları tek seferde geri veya ileri alarak sistemin tutarsız bir ara durumda kalmasını engeller.

### 4.4. Simüle Zaman İlerletme (`system_advance_time`)
Zaman `current_min` değerine ilerletildiğinde:
1. `MinHeap` tepesindeki `end_min <= current_min` koşulunu sağlayan tüm aktif kayıtlar yığından ve `IntervalTree`'den çıkarılır; `AVLTree`'deki durumları `STATUS_COMPLETED` olarak işaretlenir.
2. `WaitQueue` içinde başlangıç saati geçmiş (`start_min < current_min`) bekleyen talepler `wqueue_drop_expired` ile düşürülür ve `STATUS_CANCELLED` olarak `AVLTree`'ye kaydedilir.
3. Geçmiş zamana dönük işlem geri alma anomalilerini önlemek için zaman ilerlediğinde `undo_stack` ve `redo_stack` temizlenir.

### 4.5. CSV ve JSON Veri Kalıcılığı
* `io_load_rooms_csv`: İlk satırdan salon sayısını, takip eden `room_a,room_b,weight` satırlarından komşuluk grafını oluşturur.
* `io_load_reservations_csv`: Bozuk formatlı, geçersiz aralıklı veya çakışan satırları uyarı vererek atlar; hem `09:30` hem de `570` biçimindeki saatleri destekler. Mevcut kayıtları `QuickSort` ile sıralayıp `Binary Search` kullanarak tekrar eden ID girişlerini engeller.
* `io_save_reservations_csv` ve `io_save_reservations_json`: `AVLTree` ve `WaitQueue` içindeki tüm kayıtları tek dizide toplayıp `QuickSort` ile ID sırasına dizerek hem CSV hem de okunabilir saat etiketleri içeren JSON formatında dışa aktarır.

---

## 5. Zaman ve Bellek Karmaşıklığı Analizi

Aşağıdaki tabloda `n` toplam/aktif rezervasyon sayısını, `w` bekleme kuyruğundaki talep sayısını ve `V` salon sayısını (`V <= 32`) ifade etmektedir.

| İşlem / Fonksiyon | Ortalama Zaman | En Kötü Zaman | Ek Bellek | Açıklama |
| :--- | :--- | :--- | :--- | :--- |
| `avl_insert` / `avl_find` / `avl_delete` | `O(log n)` | `O(log n)` | `O(1)` | Dengeli AVL ağacı rotasyonları |
| `itree_insert` / `itree_remove` / `itree_has_conflict` | `O(log n)` | `O(n)` | `O(log n)` .. `O(n)` | Düz BST tabanlı Interval Tree; saat sırasıyla eklemede en kötü durum `O(n)` |
| `heap_push` / `heap_pop` | `O(log n)` | `O(log n)` | `O(1)` | İkili Min-Heap yukarı/aşağı eleme |
| `heap_remove_by_id` | `O(n)` | `O(n)` | `O(1)` | Dizide doğrusal ID araması `O(n)` + heap onarımı `O(log n)` |
| `wqueue_enqueue` / `wqueue_pop_fitting` | `O(w)` | `O(w)` | `O(1)` | Öncelik sırasına göre bağlı listede gezinme |
| `graph_dijkstra` | `O(V^2)` | `O(V^2)` | `O(V)` | Komşuluk matrisi üzerinde dizi tabanlı Dijkstra |
| `system_request_booking` *(Onay)* | `O(log n)` | `O(n)` | `O(1)` | IntervalTree kontrol/ekleme + AVL ekleme + MinHeap ekleme |
| `system_request_booking` *(Çakışma + Öneri)* | `O(n log n + w + V^2 log n)` | `O(n log n + w + V * n)` | `O(n + V)` | WaitQueue ekleme + MergeSort ile boşluk tarama + Dijkstra ve komşu salon çakışma testi |
| `system_cancel_reservation` | `O(n + w)` | `O(n + w)` | `O(1)` | `heap_remove_by_id` `O(n)` + IntervalTree silme + `wqueue_pop_fitting` `O(w)` |
| `system_advance_time` | `O(k log n + w)` | `O(k * n + w)` | `O(w)` | Biten `k` adet aktif kayıt için heap/itree çıkarma + süresi geçen bekleyenleri düşürme |
| `system_undo` / `system_redo` | `O(n + w)` | `O(n + w)` | `O(1)` | Grup içindeki (en fazla 2) işlemin tersine çevrilmesi |
| `io_save_reservations_csv` / `json` | `O((n+w) log(n+w))` | `O((n+w)^2)` | `O(n + w)` | Kayıtların toplanıp QuickSort ile ID'ye göre sıralanması ve dosyaya yazılması |

---

## 6. Kullanıcı Arayüzü, Derleme ve Doğrulama Testleri

### 6.1. Etkileşimli Menü ve CLI (`main.c`)
Kullanıcı deneyimini sadeleştirmek amacıyla `main.c` içerisinde hem **numaralı etkileşimli menü (`0-8`)** hem de betik/otomasyon uyumlu **metin komutları** (`book`, `cancel`, `advance`, `undo`, `redo`, `list`, `find`, `path`, `save`) bir arada sunulmuştur:
* Açılışta çalışma dizinindeki `rooms.csv` ve `reservations.csv` dosyaları otomatik yüklenir.
* Adım adım rezervasyon sihirbazı kullanıcıdan salon ve saat aralığını alır; salon doluysa üretilen alternatif önerileri numaralandırarak **tek tuşla alternatif öneriyi onaylama** imkânı tanır.

### 6.2. Birim ve Senaryo Testleri (`test_engine.c`)
Rezervasyon motorunun doğruluğu 6 bağımsız test paketiyle uçtan uca doğrulanmıştır:
1. **Temel Rezervasyon ve Yarı Açık Aralık Testi:** Geçersiz salon/saat reddi ve `[09:00, 10:00)` ile `[10:00, 11:00)` bitişik aralıklarının çakışmadan onaylanması.
2. **Çakışma, Bekleme Kuyruğu ve Öneri Testi:** Aynı salonda `MergeSort` ile en yakın boş saatin (`11:00 - 11:30`) ve `Dijkstra` maliyetine göre en yakın boş salonların doğru sırada önerilmesi; yüksek öncelikli talebin kuyruk başına geçmesi.
3. **İptal ve Otomatik Yerleştirme Testi:** İptal edilen `09:00 - 11:00` aralığına sığmayan yüksek öncelikli talebin atlanıp, aralığa tam sığan talebin otomatik `ACTIVE` edilmesi.
4. **Gruplu Undo / Redo Testi:** İptal ve otomatik yerleştirmenin tek `system_undo` çağrısıyla birlikte geri alınıp tek `system_redo` çağrısıyla birlikte yeniden uygulanması.
5. **Zaman İlerletme Testi:** Bitiş saati gelen aktif kayıtların `COMPLETED`, başlangıç saati geçen bekleyen kayıtların `CANCELLED` durumuna geçmesi ve geçmiş yığınlarının sıfırlanması.
6. **CSV ve JSON Kalıcılık Testi:** Salon grafının ve rezervasyonların dosyaya kaydedilip yeni bir sistem örneğine kayıpsız geri yüklenmesi.

### 6.3. Derleme ve Çalıştırma
```powershell
# Uygulamayi derleme ve baslatma
gcc -std=c99 -Wall -Wextra -g main.c booking_engine.c kisi1_stub.c kisi2_stub.c -o rezervasyon.exe
.\rezervasyon.exe

# Birim testlerini derleme ve calistirma
gcc -std=c99 -Wall -Wextra -g test_engine.c booking_engine.c kisi1_stub.c kisi2_stub.c -o test_engine.exe
.\test_engine.exe
```
*(Grup entegrasyonunda `kisi1_stub.c` ve `kisi2_stub.c` yerine `kisi1_modul.c` ve `kisi2_modul.c` kullanılarak ya da `mingw32-make STUBS=0` komutuyla gerçek modüllerle derlenir.)*
