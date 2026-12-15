# Günlük Salon Rezervasyon Sistemi: Kişi 2 Modül Raporu

**Hazırlayan:** Şamil Furkan Özbey (Kişi 2)
**Sorumlu Modül:** `kisi2_modul.c` (`kisi2_sozlesme.h`)
**Programlama Dili ve Standart:** C (ISO C99, `gcc -std=c99 -Wall -Wextra -g`)
**Tarih:** Aralık 2026

---

## 1. Modül Özeti

Kişi 2 modülü, rezervasyon sisteminin **çizelgeleme ve geçmiş** katmanını oluşturur. Modülde dört bileşen vardır:

| Bileşen | Sistemdeki sorusu |
| :--- | :--- |
| **Min-Heap** | "Aktif rezervasyonlardan hangisi en erken bitiyor?" |
| **Öncelikli Bekleme Kuyruğu** (bağlı liste) | "Salon doluysa talep hangi sırayla bekler, boşalınca kim girer?" |
| **Undo / Redo Yığını** (stack) | "Son yapılan işlem nasıl geri alınır ya da yinelenir?" |
| **Salon Grafı ve Dijkstra** | "İstenen salon doluysa en yakın salon hangisi, oraya hangi yoldan gidilir?" |

Modül `common.h` ve `kisi2_sozlesme.h` sözleşmelerine birebir uyar ve global değişken kullanmaz. Ayırdığı bütün belleği kendi `*_destroy` fonksiyonlarında geri verir. Veri yapılarındaki kayıtlar **değer kopyasıdır**: rezervasyonun tek doğru kaynağı Kişi 1'in AVL ağacıdır. Durum (`status`) değişikliklerini bu modül yapmaz, onları Kişi 3'ün motoru (`booking_engine.c`) yönetir. Böylece her modülün sorumluluğu net bir şekilde ayrılmıştır.

---

## 2. Veri Yapıları ve Algoritmalar

### 2.1. Min-Heap (En Erken Biten Aktif Rezervasyon)

Aktif rezervasyonlar **bitiş dakikasına** (`end_min`) göre bir ikili min-heap içinde tutulur. Bitiş dakikaları eşitse küçük `id` önce gelir. Bu beraberlik kuralı sayesinde sonuç her çalıştırmada aynı sırada çıkar.

* **Dizi ile ağaç:** Heap ağaç olarak düşünülür ama dizide saklanır. `i` indeksindeki düğümün ebeveyni `(i-1)/2`, çocukları ise `2i+1` ve `2i+2` indekslerindedir. İşaretçi kullanılmadığı için bellek dostudur.
* **`heap_push`:** Eleman dizinin sonuna konur ve ebeveyninden küçük olduğu sürece yukarı kaydırılır (*sift up*). Süresi `O(log n)`.
* **`heap_peek`:** Tepedeki (en erken biten) kayda `O(1)` sürede bakar.
* **`heap_pop`:** Tepe alınır, son eleman tepeye konur ve iki çocuğundan küçüğüyle yer değiştirerek aşağı iner (*sift down*). Süresi `O(log n)`.
* **`heap_remove_by_id`:** Bu fonksiyon erken iptal için kullanılır. Heap `id`'ye göre sıralı olmadığı için kayıt doğrusal olarak aranır (`O(n)`). Bulunan yere son eleman konur, sonra hem yukarı hem aşağı kaydırma denenir (`O(log n)`).
* **Dinamik büyüme:** Dizi dolunca `realloc` ile iki katına çıkarılır. Ekleme bu yüzden ortalamada `O(log n)` kalır. `realloc`'un dönüşü önce geçici bir değişkene alınır, böylece bellek alınamazsa eski dizi kaybolmaz. Kapasite `INT_MAX/2` sınırını aşacaksa taşma koruması devreye girer.

**Sistemde kullanımı:** Zaman ilerletildiğinde (`system_advance_time`), motor `heap_peek` ile tepeye bakar ve `end_min <= şimdiki zaman` olan kayıtları `heap_pop` ile tek tek çıkarıp `COMPLETED` yapar. Böylece süresi dolan kayıtları bulmak için bütün listeyi taramak gerekmez.

### 2.2. Öncelikli Bekleme Kuyruğu (Bağlı Liste)

Çakışma nedeniyle yer bulamayan `PENDING` talepler tek yönlü bir bağlı listede bekler (`head`, `tail`, `count`).

* **Sıra kuralı (`wqueue_before`):** Yüksek `priority` öne geçer. Öncelikler eşitse **küçük `id`** önde durur. `id`'ler başvuru sırasıyla verildiği için bu kural "önce gelen önce" (FIFO) anlamına gelir. Kural tek bir fonksiyonda yazıldığı için bütün kuyruk işlemleri aynı sırayı kullanır.
* **`wqueue_enqueue` (iki yollu ekleme):**
  * *Hızlı yol:* Yeni talep sondaki talepten sonra gelmesi gerekiyorsa doğrudan `tail`'e eklenir. Süresi `O(1)`. Talepler çoğunlukla aynı öncelikle ve artan `id` ile geldiğinden en sık çalışan yol budur.
  * *Yavaş yol:* Talep araya girecekse listenin başından yürünür ve kendisinden sonra gelmesi gereken ilk düğümün önüne yerleştirilir. Süresi `O(w)`.
* **`wqueue_dequeue`:** Baştaki talebi `O(1)` sürede çıkarır.
* **`wqueue_pop_fitting`:** Bir iptal sonrasında boşalan `[pencere_başı, pencere_sonu)` aralığına **tamamen sığan** ve aynı salonu isteyen ilk talebi sıra kuralına göre bulup çıkarır. Süresi `O(w)`. Sığmayan yüksek öncelikli talepler atlanır ama kuyruktaki yerlerini korur.
* **`wqueue_remove_by_id`:** Kullanıcı bekleyen talebinden vazgeçerse kaydı siler. Süresi `O(w)`.
* **`wqueue_drop_expired`:** Başlangıç saati geçmiş talepleri tek geçişte atar ve atılanları motora bildirir. Motor da bu kayıtları `CANCELLED` yapar. Süresi `O(w)`.
* **Silmenin inceliği (`wqueue_unlink`):** Silinen düğüm ilk düğümse `head`, son düğümse `tail` güncellenir. Böylece kuyruğun iki ucu her zaman tutarlı kalır.

### 2.3. Undo / Redo Yığını (Stack)

İşlem geçmişi, dinamik dizi üzerine kurulmuş bir yığında tutulur (`top == -1` boş yığın demektir). Motor iki ayrı `ActionStack` kullanır: biri **undo**, biri **redo** için.

* **`stack_push` / `stack_pop` / `stack_peek`:** Hepsi `O(1)`. Push için bu süre amortize süredir, çünkü dizi dolunca iki katına büyütülür.
* **`stack_clear`:** `top = -1` yapar ve belleği yeniden kullanır. Süresi `O(1)`. Yeni bir işlem yapıldığında redo yığını bu fonksiyonla temizlenir.
* **`HistoryAction` kaydı:** İşlem türünü (`CREATE`, `CANCEL`, `AUTO_RESCHEDULE`), kaydın önceki ve sonraki hâlini (`before_state`, `after_state`) ve bir `group_id` taşır.
* **Gruplu geri alma (`group_id`):** Bir aktif kaydın iptal edilmesi, kuyruktaki başka bir talebin otomatik yerleşmesini tetikleyebilir. İki adım da kullanıcının **tek komutundan** doğduğu için aynı `group_id`'yi taşır. Motor `stack_peek` ile tepedeki kaydın aynı gruptan olup olmadığına bakar ve gruptaki tüm adımları birlikte geri alır. Böylece sistem hiçbir zaman "iptal geri alındı ama yerleştirme duruyor" gibi yarım bir durumda kalmaz.
* **Kuyruk ile uyum:** Geri alınan bir otomatik yerleştirmede talep yeniden kuyruğa girer. Sıra kuralı `id`'ye dayandığı için talep **eski yerine** oturur, kuyruğun sonuna atılmaz.

### 2.4. Salon Grafı ve Dijkstra (En Yakın Salon Önerisi)

Salonlar **düğüm**, koridorlar **kenar**, yürüme mesafeleri de **ağırlık** olarak modellenmiştir. Graf yönsüzdür ve **komşuluk matrisi** (`adj_weight[MAX_ROOMS][MAX_ROOMS]`, `MAX_ROOMS = 32`) ile tutulur. `0` değeri "koridor yok" demektir.

* **`graph_init` / `graph_add_edge`:** Geçersiz girdileri `false` döndürerek reddeder: salon sayısı sınır dışındaysa, salon numarası geçersizse, salon kendine bağlanmak isteniyorsa ya da ağırlık pozitif değilse.
* **`graph_dijkstra`:** Derste gösterilen **dizi tabanlı Dijkstra** ile aynı adımları izler (`dist[]`, `visited[]`, `minDistance`):
  1. Bütün salonların uzaklığı sonsuz (`GRAPH_INF`), kaynağın uzaklığı 0 yapılır.
  2. Her turda henüz kesinleşmemiş salonlar içinden uzaklığı en küçük olan seçilir ve kesinleştirilir.
  3. Seçilen salonun komşuları gevşetilir (*relaxation*): daha kısa bir yol bulunursa `dist[v]` ve `prev[v]` güncellenir.
  4. Kalan salonlara ulaşılamıyorsa döngü erken biter. Bu salonların uzaklığı `GRAPH_INF` olarak kalır.
* **Taşma güvenliği:** Gevşetmedeki toplama `long long` türünde yapılır. Böylece iki büyük sayının toplamı `int` sınırını aşmaz.
* **`graph_reconstruct_path`:** Hedef salondan `prev[]` zinciriyle kaynağa geri yürür, sonra diziyi ters çevirerek yolu "kaynaktan hedefe" verir. Zincir koparsa ya da kaynağa varılamazsa `0` döndürür. Döngü en fazla `MAX_ROOMS` adım sürdüğü için bozuk bir `prev[]` dizisinde bile sonsuz döngüye girmez.

**Sistemde kullanımı:** İstenen salon doluysa motor, o salondan Dijkstra çalıştırır. Salonları mesafeye göre sıralar ve istenen saatte boş olanları "en yakın alternatif salon" olarak önerir. Menüdeki `path` komutu da bu fonksiyonlarla yol tarifi verir, örneğin `Salon 0 -> Salon 2 -> Salon 1 -> Salon 3 (maliyet 8)`.

---

## 3. Zaman ve Bellek Karmaşıklığı

`n`: heap'teki aktif kayıt sayısı, `w`: bekleme kuyruğundaki talep sayısı, `V`: salon sayısı (`V <= 32`).

| Fonksiyon | Ortalama Zaman | En Kötü Zaman | Ek Bellek | Açıklama |
| :--- | :--- | :--- | :--- | :--- |
| `heap_push` | `O(log n)` | `O(log n)`* | `O(1)` | Sona ekle + sift up. *Büyütme anında `O(n)` kopya olur, amortize `O(log n)` |
| `heap_peek` | `O(1)` | `O(1)` | `O(1)` | Tepe = dizinin 0. elemanı |
| `heap_pop` | `O(log n)` | `O(log n)` | `O(1)` | Son elemanı tepeye al + sift down |
| `heap_remove_by_id` | `O(n)` | `O(n)` | `O(1)` | Doğrusal arama `O(n)` + onarım `O(log n)` |
| `wqueue_enqueue` | `O(1)` (sona ekleme) | `O(w)` (araya ekleme) | `O(1)` | Hızlı yol / yavaş yol |
| `wqueue_dequeue` | `O(1)` | `O(1)` | `O(1)` | Baştan çıkar |
| `wqueue_remove_by_id` | `O(w)` | `O(w)` | `O(1)` | Listede gezinme |
| `wqueue_pop_fitting` | `O(w)` | `O(w)` | `O(1)` | Sığan ilk talebi bul ve çıkar |
| `wqueue_drop_expired` | `O(w)` | `O(w)` | `O(1)` | Tek geçişte süresi geçenleri at |
| `stack_push` | `O(1)` amortize | `O(k)` (büyütme anı) | `O(1)` | `k` = yığındaki kayıt sayısı |
| `stack_pop` / `stack_peek` / `stack_clear` | `O(1)` | `O(1)` | `O(1)` | Dizi indeksi |
| `graph_init` | `O(V²)` | `O(V²)` | `O(1)` | Matrisi sıfırlama |
| `graph_add_edge` | `O(1)` | `O(1)` | `O(1)` | Matrise iki hücre yazma |
| `graph_dijkstra` | `O(V²)` | `O(V²)` | `O(V)` | Dizi tabanlı seçim + matris tarama |
| `graph_reconstruct_path` | `O(V)` | `O(V)` | `O(V)` | Geri yürü + ters çevir |

**Kalıcı bellek:** Heap `O(n)`, kuyruk `O(w)`, yığınlar `O(k)`, graf `O(V²)` yer kaplar (`32×32` sabit matris).

### 3.1. Ölçülen Hızlar (`-DHIZ_KISI2`)

Modül, `-DHIZ_KISI2` bayrağıyla derlenince kendi hızını ölçer. Değerler işlem başına ortalama nanosaniyedir (Linux, `gcc -O2`). Mutlak değerler makineye göre değişir. Önemli olan, sürelerin `n` ile nasıl büyüdüğüdür.

| n | `heap_push` | `heap_pop` | `wqueue_enqueue` (rastgele öncelik) |
| ---: | ---: | ---: | ---: |
| 1.000 | 35 | 68 | 326 |
| 10.000 | 42 | 100 | 8.256 |
| 100.000 | 42 | 183 | çok yavaş, ölçülmedi |
| 1.000.000 | 44 | 681 | çok yavaş, ölçülmedi |

Dijkstra (32 salon, tam bağlı graf) bir çalıştırmada yaklaşık **5.700 ns** sürer.

**Yorum:** `heap_pop`'un süresi `log n` ile yavaşça artıyor, `heap_push` neredeyse sabit kalıyor (yeni eleman genelde 1-2 kat yukarı çıkıyor). Araya eklemeli kuyruk ise `n` ile doğrusal büyüyor. Ölçüm teoriyi doğruluyor ve sona eklemeyi `O(1)` yapan hızlı yolun neden önemli olduğunu gösteriyor.

---

## 4. Tasarım Kararları ve Gerekçeleri

1. **Heap anahtarı `end_min`:** Sistemin heap'e sorduğu tek soru "ilk kim bitiyor?" sorusudur. Sıralı bir dizi ya da liste ile ekleme `O(n)` sürerdi. Heap'te hem ekleme hem çıkarma `O(log n)` sürer.
2. **Kuyruk için bağlı liste:** Talepler sık sık ortadan çıkarılır (`pop_fitting`, `remove_by_id`, `drop_expired`). Bağlı listede bir düğümü koparmak `O(1)` sürer, dizide ise elemanları kaydırmak gerekirdi.
3. **Beraberlikte `id` kuralı:** Bu kural hem FIFO'yu sağlar hem de undo ile geri dönen bir talebin eski yerine oturmasını garanti eder.
4. **Yığın için dinamik dizi:** Yığına yalnızca tepeden erişildiği için dizi en basit ve en hızlı çözümdür. Kapasite iki katına büyütülerek undo geçmişine sabit bir sınır konmamıştır.
5. **Komşuluk matrisi ve `O(V²)` Dijkstra:** Salon sayısı en fazla 32 olduğu için matris küçüktür (`32×32`). Ders kapsamındaki dizi tabanlı Dijkstra burada heap tabanlı sürümden hem daha basit hem de yeterince hızlıdır.
6. **Değer kopyası:** Yapılar `Reservation` kayıtlarını işaretçi olarak değil değer olarak saklar. Bu yüzden başka bir modül belleği serbest bıraktığında burada geçersiz bir işaretçi (*dangling pointer*) kalmaz.

---

## 5. Birim Testleri ve Entegrasyon Doğrulaması

### 5.1. Bağımsız Birim Testleri (`-DTEST_KISI2`)

`kisi2_modul.c`, `#ifdef TEST_KISI2` bloğuyla diğer modüllerden bağımsız olarak test edilir. Toplam **35 test** vardır.

* **Elle yazılmış testler (31):** Elle hesaplanabilen küçük örneklerle sınanan durumlar:
  * Heap: sıralı çıkış, beraberlikte `id` kuralı, ortadan silme, büyüme.
  * Kuyruk: öncelik ve FIFO sırası, sığan talebin seçilmesi, sığmayanın atlanması, süresi geçenlerin atılması, `head`/`tail` tutarlılığı.
  * Yığın: LIFO sırası, `peek` ve `clear`.
  * Dijkstra: dolaylı yolun doğrudan yoldan kısa olduğu durum (mesafeler 0, 40, 50; doğrudan yol 100 olduğu hâlde), ulaşılamayan salon, yol geri kurma, geçersiz girdiler.
* **Stres testleri (4):** Sabit tohumlu rastgele işlemler yavaş ama kesin doğru bir referans ile her adımda karşılaştırılır:
  * Heap: 20.000 rastgele işlem, her adımda heap kuralı da denetlenir.
  * Kuyruk: 20.000 rastgele işlem, sıra, `count` ve `tail` doğrulanır.
  * Yığın: 20.000 rastgele işlem.
  * Dijkstra: 300 rastgele graf. Sonuçlar **Floyd–Warshall** algoritmasıyla karşılaştırılır ve bulunan yolların geçerli olduğu doğrulanır.

```bash
gcc -std=c99 -Wall -Wextra -g -I. -DTEST_KISI2 kisi2_modul.c -o test_kisi2
./test_kisi2
# Cikti: SONUC: 35 gecti, 0 hatali
```

Testler ayrıca **AddressSanitizer** ve **UndefinedBehaviorSanitizer** ile (`-fsanitize=address,undefined`) çalıştırıldı. Bellek sızıntısı, taşma ya da tanımsız davranış bulunmadı. Derleme `-Wall -Wextra` ile **0 uyarı** verdi.

### 5.2. Ekip Entegrasyon Testi

Modül, Kişi 1'in gerçek modülü (`kisi1_modul.c`) ve Kişi 3'ün motoruyla (`booking_engine.c`, `test_engine.c`) birlikte derlendi. Bu testte geçici sahte modüller (`*_stub.c`) kullanılmadı:

```bash
gcc -std=c99 -Wall -Wextra -g -I. test_engine.c booking_engine.c kisi1_modul.c kisi2_modul.c -o test_engine
./test_engine
# Cikti: Toplam: 37 basarili, 0 hatali
```

37 senaryo testinin tamamı geçti, sanitizer çıktısı temiz. Örnek veriyle (`rooms.csv`, `reservations.csv`) etkileşimli programda şu akış da elle doğrulandı:

1. #1 iptal edildi.
2. Bekleme kuyruğundaki #4 boşalan aralığa otomatik olarak yerleşti.
3. Tek bir `undo` komutu iki adımı birlikte geri aldı: #1 yeniden `ACTIVE`, #4 yeniden `PENDING` oldu.

Makefile ile gerçek modüllerle derlemek için: `mingw32-make STUBS=0`.

---

## 6. Sonuç

Kişi 2 modülü, projenin zorunlu tutulan **gerçek stack ve queue kullanımı** ile **Dijkstra** maddelerini karşılar. Buna ek olarak min-heap sayesinde zaman ilerletme işlemi verimli çalışır. Her bileşen kendi problemine uygun veri yapısıyla kurulmuştur:

* en erken biten kaydı bulmak için heap,
* sık sık ortadan silinen bekleme listesi için bağlı liste,
* geri alma işlemi için LIFO yığın,
* en yakın salon için graf ve Dijkstra.

Doğruluk elle yazılmış testler, referansla karşılaştırmalı stres testleri ve ekip entegrasyon testleriyle gösterilmiştir.

**Kaynaklar:** BIL203 ders notları (dizi tabanlı Dijkstra, heap ve yığın/kuyruk konuları); Cormen, Leiserson, Rivest, Stein, *Introduction to Algorithms* (Heap ve Dijkstra bölümleri).
