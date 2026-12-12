# Günlük Salon Rezervasyon Sistemi — Kişi 1 Modül Raporu

**Hazırlayan:** Mehmet Ali Toros (Kişi 1)  
**Sorumlu Modül:** `kisi1_modul.c` (`kisi1_sozlesme.h`)  
**Programlama Dili ve Standart:** C (ISO C99 — `gcc -std=c99 -Wall -Wextra -g`)  
**Tarih:** Aralık 2026  

---

## 1. Modül Özeti ve Kullanılan Araçlar

Kişi 1 modülü; rezervasyon sisteminin temel veri kayıt deposunu, zaman aralığı çakışma denetimini ve listeleme/arama algoritmalarını üstlenir. Modül, `common.h` ve `kisi1_sozlesme.h` ortak sözleşmelerine uyumlu şekilde, global değişken kullanmadan ve kendi ayırdığı tüm bellekleri kendi `destroy` fonksiyonlarında serbest bırakacak biçimde geliştirilmiştir.

* **Geliştirme Ortamı:** Visual Studio Code
* **Derleyici ve Standart:** MinGW GCC (`-std=c99 -Wall -Wextra -g`)
* **Sürüm Kontrolü ve Derleme:** Git, GitHub Desktop, Makefile

---

## 2. Veri Yapıları ve Algoritmalar

### 2.1. AVL Ağacı (ID Bazlı Gerçek Kayıt Deposu)
Sistemde onaylanmış (`STATUS_ACTIVE`), tamamlanmış (`STATUS_COMPLETED`) ve iptal edilmiş (`STATUS_CANCELLED`) tüm rezervasyon kayıtlarının **tek doğru kaynağı (*Single Source of Truth*)** olarak rezervasyon kimlik numarasına (`id`) göre indekslenen bir **AVL Ağacı** kullanılmıştır. Bekleme kuyruğundaki (`STATUS_PENDING`) talepler kuyruktan çıkana kadar yalnızca `WaitQueue` içinde tutulurken, diğer veri yapıları (`IntervalTree`, `MinHeap`, `ActionStack`) kayıtların yalnızca değer kopyalarını saklar. Durum (`status`) güncellemeleri doğrudan AVL ağacındaki düğüm adresi (`avl_find`) üzerinden yerinde yapılır.

* **Dengeleme (`avl_insert`, `avl_delete_by_id`):** Her ekleme ve silme sonrası düğümlerin yükseklikleri güncellenir ve denge faktörü (`sol yükseklik - sağ yükseklik`) kontrol edilir. Denge faktörü `[-1, 1]` dışına çıktığında tekli (`LL`, `RR`) veya çiftli (`LR`, `RL`) rotasyonlar uygulanarak ağaç yüksekliğinin her durumda `O(log n)` kalması garanti edilir. Mükerrer ID eklemeleri `false` dönerek engellenir.
* **Arama (`avl_search_by_id`, `avl_find`):** Yinelemeli (*iterative*) olarak `O(log n)` zamanda ve `O(1)` ek bellekle çalışır. `avl_search_by_id` kaydın kopyasını döndürürken, `avl_find` durum güncellemesi için düğüm içindeki `Reservation*` adresini döndürür.
* **Dışa Aktarma (`avl_export_inorder`):** In-order gezinme ile tüm kayıtları ID sırasına göre `O(n)` zamanda çıktı dizisine aktarır.

### 2.2. Interval Tree (Çakışma ve Aralık Sorguları)
Rezervasyonların `[start_min, end_min)` yarı açık zaman aralıklarında çakışıp çakışmadığını denetlemek için ikili arama ağacı (BST) tabanlı bir **Interval Tree** gerçeklenmiştir. İki aralığın çakışma koşulu `a.start_min < b.end_min && b.start_min < a.end_min` olarak değerlendirilir; böylece örneğin `09:00–10:00` ve `10:00–11:00` gibi uç uca bitişik kayıtlar çakışma oluşturmaz.

* **Düğüm Yapısı ve `max_end` Budaması:** Düğümler başlangıç dakikasına (`start_min`), eşitlik durumunda ise `id` değerine göre sıralanır. Her düğümde kendi alt ağacındaki en büyük bitiş dakikasını tutan `max_end` değeri saklanır.
* **Sorgulama (`itree_has_conflict`, `itree_find_conflicts`):** Bir alt ağacın `max_end` değeri aranan aralığın `start_min` değerinden küçük veya ona eşitse o dal tamamen budanır; sağ alt ağaca ise yalnızca `node->res.start_min < end_min` ise inilir. Çakışma eşleştirmesi `room_id` filtresiyle birlikte yapılır.
* **Silme (`itree_remove`):** Fonksiyon `res_id` yanında `start_min` bilgisini de alarak ağacın tamamını taramadan doğrudan ilgili dala iner; silme sonrasında ata düğümlerin `max_end` değerlerini yukarı doğru yeniden hesaplar.
* **Denge Tasarımı Notu:** Zorunlu dengeli arama ağacı kriteri ayrı `AVLTree` ile karşılandığından `IntervalTree` yalın BST üzerine kurulmuştur. Ortalama durumda `O(log n)` çalışırken, saat sırasıyla ardışık eklemelerde en kötü durum `O(n)` karmaşıklığına ulaşabilmektedir.

### 2.3. Sıralama Algoritmaları ve İkili Arama
Rezervasyon listelerinin farklı kriterlere göre düzenlenmesi ve hızlı ID kontrolü için iki sıralama algoritması ile ikili arama uygulanmıştır:

* **MergeSort (`sort_reservations_mergesort_by_start`):** Rezervasyon dizisini başlangıç saatine (`start_min`) göre sıralar. Karşılaştırmada `<=` kullanılarak eşit başlangıç saatlerinde mevcut sırayı koruyan kararlı (*stable*) bir yapı sağlanmıştır. Her durumda `O(n log n)` zaman ve geçici dizi için `O(n)` ek bellek kullanır.
* **QuickSort (`sort_reservations_quicksort_by_id`):** Rezervasyon dizisini `id` değerine göre yerinde (*in-place*) sıralar. Zaten sıralı gelen dizilerde en kötü durum (`O(n^2)`) olasılığını azaltmak için orta eleman pivot olarak seçilmiştir; ortalama zaman karmaşıklığı `O(n log n)`'dir.
* **Binary Search (`bsearch_reservation_by_id`):** ID'ye göre sıralanmış dizide hedef kaydı yinelemeli ikili arama ile `O(log n)` zamanda ve `O(1)` ek bellekle bulur; kayıt yoksa `-1` döndürür.

---

## 3. Birim Testleri ve Entegrasyon Doğrulaması

### 3.1. Bağımsız Birim Testleri (`-DTEST_KISI1`)
`kisi1_modul.c` dosyası, diğer modüllerden bağımsız olarak `#ifdef TEST_KISI1` bloğu ile test edilmiştir:

* **AVL Denge ve Güncelleme Testi:** `1..100` arası sıralı ID eklemesi yapılmış; mükerrer ID reddi doğrulanmış, ağaç yüksekliğinin `<= 8` kaldığı kontrol edilmiş, `avl_find` ile yerinde durum güncellemesi, silme ve `avl_export_inorder` sıralı çıkışı doğrulanmıştır.
* **Interval Tree Sınır ve Budama Testi:** `[540, 600)`, `[570, 630)`, `[600, 660)` ve farklı salon kayıtlarıyla yarı açık aralık kuralları, çoklu çakışma tespiti ve `itree_remove` sonrası `max_end` güncelliği sınanmıştır.
* **Sıralama ve Arama Testi:** Eşit başlangıç saatli kayıtlarla `MergeSort` kararlılığı, `QuickSort` ID sıralaması ve `Binary Search` indeks/bulunamadı (`-1`) sonuçları doğrulanmıştır.

```powershell
# Bagimsiz birim testi (0 uyari, 0 hata)
gcc -std=c99 -Wall -Wextra -g -I. -DTEST_KISI1 kisi1_modul.c -o test_kisi1.exe
.\test_kisi1.exe
# Cikti: TUM KISI 1 BIRIM TESTLERI BASARIYLA GECTI!