# Günlük Salon Rezervasyon Sistemi - Proje Raporu

**Ekip Üyeleri:**
- Mehmet Ali Toros (Kişi 1 - `kisi1_modul.c`)
- Şamil Furkan Özbey (Kişi 2 - `kisi2_modul.c`)
- Sevban Kurban (Kişi 3 - `booking_engine.c`, `main.c`)

**Dil ve Derleyici:** C (C99, GCC)  
**Tarih:** Aralık 2026

---

## 1. Projenin Amacı

Bu projede birden fazla salonun bulunduğu bir binada tek günlük (`00:00 - 24:00`) salon rezervasyonlarını yöneten bir C uygulaması geliştirilmiştir. Program; gelen taleplerde saat çakışması olup olmadığını kontrol eder, salon doluysa bekleme sırasına alır, aynı salonda boş saat ve en yakın alternatif boş salon önerisi sunar. Ayrıca aktif bir rezervasyon iptal edildiğinde bekleme kuyruğundan uygun talebi otomatik yerleştirir ve yapılan işlemleri geri/ileri (**Undo / Redo**) alabilir.

Zaman ve kayıt kuralları `common.h` içerisinde ortak olarak tanımlanmıştır:
- **Saat Temsili:** Gün içindeki saatler `0` ile `1440` arasında dakika olarak tutulur (örneğin `09:30` = `570`).
- **Yarı Açık Aralık:** Toplantı saatleri `[start_min, end_min)` şeklinde yarı açık aralık olarak kabul edilir. Böylece `09:00 - 10:00` bitişi ile `10:00 - 11:00` başlangıcı birbiriyle çakışmaz. İki aralığın çakışma koşulu `a.start_min < b.end_min && b.start_min < a.end_min` şeklindedir.
- **Kayıtların Tutulması:** Onaylanan, tamamlanan ve iptal edilen rezervasyonların ana kaydı ve güncel `status` bilgisi **AVL ağacında** tutulur. `IntervalTree`, `MinHeap` ve `ActionStack` içinde tutulan kopyalar sadece kendi işlemlerini yürütmek için kullanılır. Bekleme sırasındaki (`PENDING`) talepler ise sıra gelip aktifleşene kadar yalnızca `WaitQueue` bağlı listesinde durur.

---

## 2. Modül Dağılımı

Proje üç modüle bölünmüş ve modüller arası bağlantı `.h` başlık dosyaları üzerinden sağlanmıştır:

1. **Kişi 1 - Ağaç, Sıralama ve Arama (`kisi1_sozlesme.h`, `kisi1_modul.c` - Mehmet Ali Toros):** Saat aralığı çakışma kontrolü için `IntervalTree`, ID'ye göre kayıt saklamak için `AVLTree`, listeleme ve dosya işlemlerinde kullanılan `MergeSort`, `QuickSort` ve `Binary Search`.
2. **Kişi 2 - Heap, Kuyruk, Yığın ve Graf (`kisi2_sozlesme.h`, `kisi2_modul.c` - Şamil Furkan Özbey):** En erken bitecek toplantıyı bulmak için `MinHeap`, öncelikli bekleme sırası için bağlı liste tabanlı `WaitQueue`, Undo/Redo için `ActionStack` ve salonlar arası en kısa mesafe hesabı için `RoomGraph` (`Dijkstra`).
3. **Kişi 3 - Rezervasyon Motoru ve Arayüz (`kisi3_sozlesme.h`, `booking_engine.c`, `main.c` - Sevban Kurban):** Veri yapılarının birlikte çalıştırılması, durum geçişleri, alternatif saat/salon önerisi, iptal sonrası otomatik yerleştirme, gruplu Undo/Redo, CSV/JSON dosya okuma-yazma ve konsol menüsü.

### Rezervasyon Durumları (`ReservationStatus`)
- **`ACTIVE`:** Salon müsaitse talep onaylanır ve `AVLTree`, `IntervalTree`, `MinHeap` yapılarına eklenir.
- **`PENDING`:** İstenen saatte salonda başka toplantı varsa talep öncelik sırasına göre `WaitQueue`'ya eklenir.
- **`CANCELLED`:** Kullanıcı kaydı iptal ettiğinde veya bekleyen bir talebin başlangıç saati geçtiğinde durumu `CANCELLED` yapılır.
- **`COMPLETED`:** Simülasyon saati ilerletildiğinde bitiş saati gelen aktif toplantılar `COMPLETED` durumuna çekilir.

---

## 3. Kullanılan Veri Yapıları ve Seçim Nedenleri

| Veri Yapısı / Algoritma | Kullanıldığı Yer | Neden Seçildi? |
| :--- | :--- | :--- |
| **AVL Ağacı** | Tüm kayıtların `id` değerine göre tutulması ve aranması | Dengeleme rotasyonları sayesinde ekleme, silme ve ID araması her durumda `O(log n)` sürede çalışır. |
| **Interval Tree** | Bir salonda verilen saat aralığında çakışma kontrolü | Her düğümde alt ağacın en büyük bitiş saati (`max_end`) tutulduğu için alakasız dallara inilmeden arama budanır. (Düz BST üzerine kurulduğu için sıralı eklemede en kötü durum `O(n)` olur.) |
| **Min-Heap** | Aktif toplantılar içinden en erken bitecek olanın takibi | Zaman ilerletildiğinde (`system_advance_time`) süresi dolan kayıtları tepeden `O(1)`'de görüp `O(log n)`'de çıkarmayı sağlar. |
| **Bekleme Kuyruğu (`WaitQueue`)** | Dolu salona gelen taleplerin önceliğe göre bekletilmesi | Bağlı liste üzerinde yüksek `priority` öne gelecek (eşitlikte önce başvuran önde olacak) şekilde tutulur. Boşalan aralığa sığan ilk kayıt `wqueue_pop_fitting` ile çekilir. |
| **Yığın (`ActionStack`)** | Undo ve Redo işlemlerinin tutulması | Dinamik büyüyen dizi üzerinde son yapılan işlemi LIFO mantığıyla geri alır. `group_id` alanı sayesinde birbirine bağlı adımlar tek seferde geri alınır. |
| **Graf ve Dijkstra (`RoomGraph`)** | Dolu salona en yakın boş salonun bulunması ve yol tarifi | Salon sayısı en fazla `32` (`MAX_ROOMS`) olduğu için komşuluk matrisi ve dizi tabanlı Dijkstra (`O(V^2)`) hem sade hem yeterince hızlıdır. |
| **MergeSort** | Kayıtları başlangıç saatine (`start_min`) göre sıralama | Kararlı bir sıralama olduğu ve her durumda `O(n log n)` çalıştığı için boş saat aralığı bulurken ve listelemede kullanılmıştır. |
| **QuickSort ve Binary Search** | Kayıtları ID'ye göre sıralama ve tekrar eden ID kontrolü | CSV yükleme ve kaydetme sırasında kayıtlar `QuickSort` ile ID sırasına dizilir, aynı ID'nin varlığı `Binary Search` ile `O(log n)` sürede kontrol edilir. |

---

## 4. Sistemin Çalışma Mantığı

### 4.1. Rezervasyon Talebi ve Alternatif Öneriler
`system_request_booking` çağrıldığında önce salon numarası ve saat aralığının geçerli olup olmadığı kontrol edilir. Salonda çakışma yoksa kayıt doğrudan onaylanır. Çakışma varsa talep bekleme kuyruğuna eklenir ve kullanıcıya iki tip öneri üretilir:
1. **Aynı Salonda En Yakın Boş Saat:** O salondaki aktif kayıtlar alınıp `MergeSort` ile başlangıç saatine göre sıralanır. Şu anki saatten gün sonuna (`1440`) kadar olan boşluklara bakılır; toplantı süresinin sığdığı ve istenen saate en yakın olan aralık önerilir.
2. **Aynı Saatte En Yakın Boş Salonlar:** `graph_dijkstra` çalıştırılarak dolu salondan diğer salonlara olan mesafeler hesaplanır. Salonlar yakından uzağa sıralanır ve `itree_has_conflict` ile kontrol edilerek o saatte boş olanlar öneri listesine eklenir.

### 4.2. İptal ve Kuyruktan Otomatik Yerleştirme
Aktif bir kayıt iptal edildiğinde `IntervalTree` ve `MinHeap` içinden silinir, `AVLTree` üzerindeki durumu `CANCELLED` yapılır. Ardından boşalan zaman aralığı için `wqueue_pop_fitting` çağrılır. Bekleme kuyruğunda aynı salonu isteyen ve boşalan aralığa tamamen sığan bir talep varsa kuyruktan çıkarılıp otomatik olarak `ACTIVE` yapılır.

### 4.3. Gruplu Undo / Redo
Bir iptal işlemi sırasında peşinden otomatik yerleştirme de gerçekleşirse iki ayrı değişiklik oluşur (`ACTION_CANCEL` ve `ACTION_AUTO_RESCHEDULE`). Kullanıcı tek bir iptal komutu verdiği için bu iki kayda aynı `group_id` verilir. `system_undo` veya `system_redo` çağrıldığında yığının tepesindeki aynı `group_id`'ye sahip kayıtlar birlikte geri veya ileri alınır.

### 4.4. Zaman İlerletme ve Dosya İşlemleri
- `system_advance_time` ile saat ileri alındığında `MinHeap` tepesindeki `end_min <= current_min` olan kayıtlar çıkarılıp `COMPLETED` yapılır. Bekleme kuyruğunda başlangıç saati geçmiş talepler ise `wqueue_drop_expired` ile çıkarılıp `CANCELLED` olarak kaydedilir. Saat ilerlediği için eski işlemlerin geri alınmaması adına Undo/Redo yığınları sıfırlanır.
- `rooms.csv` dosyasından salon sayısı ve salonlar arası mesafeler, `reservations.csv` dosyasından ise mevcut rezervasyonlar yüklenir. Kayıtlar istendiğinde CSV ve JSON formatında dışa aktarılabilir.

---

## 5. Karmaşıklık Analizi

Tabloda `n` sistemdeki kayıt sayısını, `w` bekleme kuyruğundaki talep sayısını ve `V` salon sayısını (`V <= 32`) göstermektedir.

| Fonksiyon / İşlem | Ortalama Zaman | En Kötü Zaman | Ek Bellek | Açıklama |
| :--- | :--- | :--- | :--- | :--- |
| `avl_insert` / `avl_find` / `avl_delete_by_id` | `O(log n)` | `O(log n)` | `O(1)` | Dengeli AVL ağacı işlemleri |
| `itree_insert` / `itree_remove` / `itree_has_conflict` | `O(log n)` | `O(n)` | `O(log n)` .. `O(n)` | Düz BST tabanlı Interval Tree (sıralı eklemede `O(n)`) |
| `heap_push` / `heap_pop` | `O(log n)` | `O(log n)` | `O(1)` | Dizi tabanlı Min-Heap |
| `heap_remove_by_id` | `O(n)` | `O(n)` | `O(1)` | Dizide ID arama `O(n)` + heap düzenleme `O(log n)` |
| `wqueue_enqueue` / `wqueue_pop_fitting` | `O(w)` | `O(w)` | `O(1)` | Bağlı listede önceliğe göre gezinme (sona eklemede `O(1)`) |
| `graph_dijkstra` | `O(V^2)` | `O(V^2)` | `O(V)` | Komşuluk matrisi üzerinde dizi tabanlı Dijkstra |
| `system_request_booking` (Onay) | `O(log n)` | `O(n)` | `O(1)` | IntervalTree + AVL + MinHeap ekleme |
| `system_request_booking` (Çakışma + Öneri) | `O(n log n + w + V^2)` | `O(n log n + w + V * n)` | `O(n + V)` | Kuyruğa ekleme + MergeSort ile boşluk arama + Dijkstra |
| `system_cancel_reservation` | `O(n + w)` | `O(n + w)` | `O(1)` | Heap/IntervalTree silme + kuyruktan uygun talep arama |
| `system_advance_time` | `O(k log n + w)` | `O(k * n + w)` | `O(w)` | Biten `k` kaydı tamamlama + saati geçen bekleyenleri çıkarma |
| `system_undo` / `system_redo` | `O(n + w)` | `O(n + w)` | `O(1)` | Aynı gruptaki işlemlerin geri/ileri alınması |

---

## 6. Derleme ve Test

`main.c` içerisinde hem `0-9` arası numaralı konsol menüsü (günlük görsel salon takvimi ve canlı veri yapısı görünümü dahil) hem de `book`, `cancel`, `list`, `takvim`, `yapilar`, `undo`, `redo`, `advance`, `path`, `save` gibi metin komutları desteklenmektedir. Program açılışta aynı klasördeki `rooms.csv` ve `reservations.csv` dosyalarını otomatik yükler.

`test_engine.c` dosyasında temel rezervasyon/yarı açık aralık, çakışma ve Dijkstra önerileri, iptal sonrası otomatik yerleştirme, gruplu Undo/Redo, zaman ilerletme ve CSV/JSON kaydetme-yükleme senaryolarını kontrol eden testler yer almaktadır. Ayrıca `kisi1_modul.c` (`-DTEST_KISI1`) ve `kisi2_modul.c` (`-DTEST_KISI2`) kendi birim testlerine sahiptir.

```powershell
# Programi derleme ve calistirma
gcc -std=c99 -Wall -Wextra -g -I. main.c booking_engine.c kisi1_modul.c kisi2_modul.c -o rezervasyon.exe
.\rezervasyon.exe

# Senaryo testlerini derleme ve calistirma
gcc -std=c99 -Wall -Wextra -g -I. test_engine.c booking_engine.c kisi1_modul.c kisi2_modul.c -o test_engine.exe
.\test_engine.exe

# Makefile ile derleme ve tum modul testlerini calistirma
mingw32-make
mingw32-make test
```
