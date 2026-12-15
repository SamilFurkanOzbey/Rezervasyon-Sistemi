/*
 * ============================================================================
 *  KISI 2 MODULU  -  kisi2_modul.c   (surum 2)
 *  Randevu / Salon Rezervasyon Sistemi (BIL203 Final Projesi)
 * ============================================================================
 *
 *  Bu dosyada 4 veri yapisi / algoritma var:
 *
 *    1) MIN-HEAP          : "Hangi rezervasyon EN ERKEN bitiyor?" sorusuna aninda cevap.
 *    2) BEKLEME KUYRUGU   : Cakisma yuzunden yer bulamayan talepler burada sira bekler.
 *                           (Bagli liste ile yapilmis, oncelige gore sirali kuyruk)
 *    3) STACK (YIGIN)     : Undo / Redo (geri al / yinele) icin islem gecmisi.
 *    4) DIJKSTRA          : Bir salon doluysa, ona yuruyerek EN YAKIN salonu bulmak.
 *
 *  Kurallar (common.h'den):
 *    - Zamanlar "gun ici dakika": 09:30 -> 9*60+30 = 570
 *    - Aralik yari acik: [baslangic, bitis)  ->  10:00'da biten ile 10:00'da baslayan cakismaz
 *    - Rezervasyonun durumunu (status) bu dosya DEGISTIRMEZ; o is Kisi 3'te.
 *
 *  Surum 2'de neler degisti?
 *    - Tasma korumalari: dizi buyutme ve Dijkstra toplamasi cok buyuk sayilarda bozulmaz.
 *    - Bekleme kuyrugu: sona eklenecek talep O(1)'de eklenir (once sona bakilir).
 *    - Bekleme kuyrugu: esit oncelikte kucuk id once. Boylece geri alinan talep
 *      kuyrukta ESKI YERINE doner.
 *    - Yol geri kurma: bozuk prev[] dizisinde bile program cokmez.
 *    - Testler: 31 elle yazilmis kontrol + 4 buyuk rastgele "stres testi" (toplam 35).
 *    - Hiz olcumu: rapordaki karmasiklik tablosu icin gercek sureler.
 *
 *  Tek basina test etmek icin:
 *    gcc -Wall -Wextra -std=c11 -g -DTEST_KISI2 kisi2_modul.c -o test_kisi2
 *    ./test_kisi2
 *
 *  Hiz olcumu icin:
 *    gcc -Wall -Wextra -std=c11 -O2 -DHIZ_KISI2 kisi2_modul.c -o hiz_kisi2
 *    ./hiz_kisi2
 * ============================================================================
 */

#include <stdlib.h>   /* malloc, realloc, free */
#include <limits.h>   /* INT_MAX (tasma korumasi icin) */
#include "kisi2_sozlesme.h"


/* ############################################################################
 *  BOLUM 1: MIN-HEAP
 * ############################################################################
 *
 *  FIKIR:
 *    Heap, "en kucuk eleman HER ZAMAN en ustte" kuralini koruyan bir agactir.
 *    Bizde "kucuk" = bitis saati (end_min) erken olan.
 *    Yani heap'in tepesine bakan, "ilk bosalacak salon hangisi?" sorusunu O(1)'de cevaplar.
 *
 *  AGAC AMA DIZIDE SAKLANIR:
 *    Dugum i'nin
 *       ebeveyni   : (i - 1) / 2
 *       sol cocugu : 2*i + 1
 *       sag cocugu : 2*i + 2
 *    Isaretci (pointer) gerekmez, sadece indeks hesabi.
 *
 *          [0]            <- en erken biten
 *        /     \
 *      [1]     [2]
 *     /  \    /
 *   [3] [4] [5]
 */

/* a, b'den "once" mi gelmeli? (once biten once; esitse kucuk id once) */
static bool heap_less(const Reservation* a, const Reservation* b)
{
    if (a->end_min != b->end_min)
        return a->end_min < b->end_min;
    return a->id < b->id;   /* beraberlik bozucu: sonuc hep ayni sirada olsun */
}

/* Iki elemanin yerini degistir */
static void heap_swap(Reservation* x, Reservation* y)
{
    Reservation tmp = *x;
    *x = *y;
    *y = tmp;
}

/* SIFT UP (yukari kaydir):
 * Yeni eklenen eleman en alta konur. Ebeveyninden kucukse yer degistirir,
 * kucuk olmayana ya da koke (tepeye) ulasana kadar devam eder.
 * En fazla agac yuksekligi kadar adim -> O(log n) */
static void heap_sift_up(MinHeap* heap, int i)
{
    while (i > 0) {
        int parent = (i - 1) / 2;
        if (heap_less(&heap->data[i], &heap->data[parent])) {
            heap_swap(&heap->data[i], &heap->data[parent]);
            i = parent;                 /* bir kat yukari cik */
        } else {
            break;                      /* yerine oturdu */
        }
    }
}

/* SIFT DOWN (asagi kaydir):
 * Tepeye konan eleman, iki cocugundan KUCUK olanla yer degistirerek
 * asagi iner; cocuklarindan kucuk ya da esitse durur. O(log n) */
static void heap_sift_down(MinHeap* heap, int i)
{
    while (true) {
        int left  = 2 * i + 1;
        int right = 2 * i + 2;
        int smallest = i;

        if (left < heap->size && heap_less(&heap->data[left], &heap->data[smallest]))
            smallest = left;
        if (right < heap->size && heap_less(&heap->data[right], &heap->data[smallest]))
            smallest = right;

        if (smallest == i)
            break;                      /* iki cocuktan da kucuk: yerine oturdu */

        heap_swap(&heap->data[i], &heap->data[smallest]);
        i = smallest;                   /* bir kat asagi in */
    }
}

bool heap_init(MinHeap* heap, int initial_capacity)
{
    if (heap == NULL) return false;
    if (initial_capacity < 1) initial_capacity = 4;

    heap->data = malloc(sizeof(Reservation) * (size_t)initial_capacity);
    if (heap->data == NULL) {           /* bellek alinamadi */
        heap->size = heap->capacity = 0;
        return false;
    }
    heap->size = 0;
    heap->capacity = initial_capacity;
    return true;
}

void heap_destroy(MinHeap* heap)
{
    if (heap == NULL) return;
    free(heap->data);                   /* malloc ile aldigimizi geri ver */
    heap->data = NULL;
    heap->size = heap->capacity = 0;
}

/* EKLEME: en sona koy, sonra yukari kaydir. O(log n) */
bool heap_push(MinHeap* heap, Reservation res)
{
    if (heap == NULL || heap->data == NULL) return false;

    /* Dizi doluysa kapasiteyi IKI KATINA cikar (realloc).
     * Yeni adresi once gecici degiskene aliyoruz: realloc basarisiz olursa
     * eski dizi kaybolmasin. */
    if (heap->size == heap->capacity) {
        if (heap->capacity > INT_MAX / 2) return false;   /* tasma korumasi */
        int new_cap = heap->capacity * 2;
        Reservation* bigger = realloc(heap->data, sizeof(Reservation) * (size_t)new_cap);
        if (bigger == NULL) return false;
        heap->data = bigger;
        heap->capacity = new_cap;
    }

    heap->data[heap->size] = res;       /* en sona koy */
    heap->size++;
    heap_sift_up(heap, heap->size - 1); /* yerine kadar yukari tasi */
    return true;
}

/* TEPEYE BAK (cikarmadan): O(1) */
bool heap_peek(const MinHeap* heap, Reservation* out_res)
{
    if (heap == NULL || heap->size == 0) return false;
    if (out_res != NULL) *out_res = heap->data[0];
    return true;
}

/* TEPEYI CIKAR: en son elemani tepeye al, sonra asagi kaydir. O(log n) */
bool heap_pop(MinHeap* heap, Reservation* out_res)
{
    if (heap == NULL || heap->size == 0) return false;

    if (out_res != NULL) *out_res = heap->data[0];
    heap->size--;
    if (heap->size > 0) {
        heap->data[0] = heap->data[heap->size]; /* son eleman tepeye */
        heap_sift_down(heap, 0);
    }
    return true;
}

/* ORTADAN SILME (erken iptal icin):
 *  1) id'yi dizide tek tek ara          -> O(n)   (heap id'ye gore sirali degil)
 *  2) bulunan yere son elemani koy
 *  3) yeni eleman ya yukari ya asagi gitmeli; ikisini de dene -> O(log n)
 *  Toplam: O(n) */
bool heap_remove_by_id(MinHeap* heap, int res_id)
{
    if (heap == NULL) return false;

    for (int i = 0; i < heap->size; i++) {
        if (heap->data[i].id == res_id) {
            heap->size--;
            if (i < heap->size) {              /* silinen son eleman degilse */
                heap->data[i] = heap->data[heap->size];
                heap_sift_up(heap, i);         /* gerekirse yukari  */
                heap_sift_down(heap, i);       /* gerekirse asagi   */
            }
            return true;
        }
    }
    return false;                              /* bulunamadi */
}


/* ############################################################################
 *  BOLUM 2: BEKLEME KUYRUGU (BAGLI LISTE)
 * ############################################################################
 *
 *  FIKIR:
 *    Her talep bir "dugum" (WaitNode). Her dugum bir sonrakini gosterir (next).
 *
 *      head -> [#11 p=2] -> [#12 p=2] -> [#13 p=1] -> [#10 p=0] -> NULL
 *                                                        ^ tail
 *
 *  SIRA KURALI:
 *    Yuksek oncelik (priority) once. Esit oncelikte KUCUK ID once.
 *    id'ler basvuru sirasiyla verildigi icin bu "once gelen once" (FIFO) demek.
 *    Ayrica geri alinan (undo) bir talep kuyruga donunce eski yerine oturur.
 */

/* a, kuyrukta b'den ONCE mi durmali? */
static bool wqueue_before(const Reservation* a, const Reservation* b)
{
    if (a->priority != b->priority)
        return a->priority > b->priority;   /* yuksek oncelik once */
    return a->id < b->id;                   /* esitse once basvuran once */
}

/* Dugumu listeden kopar ve bellegini geri ver.
 * prev: node'dan onceki dugum (node ilkse NULL) */
static void wqueue_unlink(WaitQueue* q, WaitNode* prev, WaitNode* node)
{
    if (prev == NULL) q->head = node->next;   /* ilk dugum siliniyor */
    else              prev->next = node->next; /* aradan ya da sondan */

    if (q->tail == node) q->tail = prev;       /* son dugum silindiyse tail geri gelir */

    free(node);
    q->count--;
}

void wqueue_init(WaitQueue* q)
{
    if (q == NULL) return;
    q->head = q->tail = NULL;
    q->count = 0;
}

void wqueue_destroy(WaitQueue* q)
{
    if (q == NULL) return;
    WaitNode* cur = q->head;
    while (cur != NULL) {
        WaitNode* next = cur->next;  /* free'den ONCE sonrakini kaydet */
        free(cur);
        cur = next;
    }
    q->head = q->tail = NULL;
    q->count = 0;
}

/* EKLEME (sira kuralina gore dogru yere):
 *   Hizli yol : yeni talep sondakinden sonra geliyorsa dogrudan sona -> O(1)
 *   Yavas yol : bastan yuru, kendisinden sonra gelmesi gereken ilk dugumun onune gir -> O(n) */
bool wqueue_enqueue(WaitQueue* q, Reservation res)
{
    if (q == NULL) return false;

    WaitNode* node = malloc(sizeof(WaitNode));
    if (node == NULL) return false;
    node->res = res;
    node->next = NULL;

    /* Hizli yol: kuyruk bos ya da sondaki yeni talepten once geliyor */
    if (q->tail == NULL || wqueue_before(&q->tail->res, &res)) {
        if (q->tail == NULL) q->head = node;   /* ilk eleman */
        else                 q->tail->next = node;
        q->tail = node;
        q->count++;
        return true;
    }

    /* Yavas yol: yeni talepten once gelenleri gec */
    WaitNode* prev = NULL;
    WaitNode* cur  = q->head;
    while (cur != NULL && wqueue_before(&cur->res, &res)) {
        prev = cur;
        cur  = cur->next;
    }

    node->next = cur;                    /* cur NULL olamaz: sondaki yeni talepten sonra geliyor */
    if (prev == NULL) q->head = node;    /* en basa */
    else              prev->next = node; /* araya */

    q->count++;
    return true;
}

/* BASTAN CIKAR (siradaki): O(1) */
bool wqueue_dequeue(WaitQueue* q, Reservation* out_res)
{
    if (q == NULL || q->head == NULL) return false;
    if (out_res != NULL) *out_res = q->head->res;
    wqueue_unlink(q, NULL, q->head);
    return true;
}

/* ID ILE SIL (talep sahibi vazgecti): O(n) */
bool wqueue_remove_by_id(WaitQueue* q, int res_id)
{
    if (q == NULL) return false;
    WaitNode* prev = NULL;
    for (WaitNode* cur = q->head; cur != NULL; prev = cur, cur = cur->next) {
        if (cur->res.id == res_id) {
            wqueue_unlink(q, prev, cur);
            return true;
        }
    }
    return false;
}

/* BOSALAN PENCEREYE SIGAN ILK TALEBI CEK: O(n)
 * Ornek: Salon 2'de 10:00-12:00 iptal edildi -> pencere [600, 720)
 *        Kuyrukta Salon 2 icin 10:30-11:30 isteyen varsa O sigar, cekilir. */
bool wqueue_pop_fitting(WaitQueue* q, int room_id, int window_start, int window_end,
                        Reservation* out_res)
{
    if (q == NULL) return false;
    WaitNode* prev = NULL;
    for (WaitNode* cur = q->head; cur != NULL; prev = cur, cur = cur->next) {
        const Reservation* r = &cur->res;
        if (r->room_id == room_id &&
            window_start <= r->start_min &&
            r->end_min <= window_end) {
            if (out_res != NULL) *out_res = *r;
            wqueue_unlink(q, prev, cur);
            return true;
        }
    }
    return false;
}

/* SAATI GECMIS TALEPLERI AT: O(n)
 * Saat 11:00 olduysa, 10:00'da baslamak isteyen talep artik anlamsizdir. */
int wqueue_drop_expired(WaitQueue* q, int current_min, Reservation* out_dropped, int max_out)
{
    if (q == NULL) return 0;
    int dropped = 0;
    WaitNode* prev = NULL;
    WaitNode* cur  = q->head;

    while (cur != NULL) {
        WaitNode* next = cur->next;            /* silmeden once sonrakini kaydet */
        if (cur->res.start_min < current_min) {
            if (out_dropped != NULL && dropped < max_out)
                out_dropped[dropped] = cur->res;
            dropped++;
            wqueue_unlink(q, prev, cur);       /* prev ayni kalir */
        } else {
            prev = cur;
        }
        cur = next;
    }
    return dropped;   /* max_out'tan fazla atilmis olabilir; hepsini sayariz */
}


/* ############################################################################
 *  BOLUM 3: STACK (YIGIN) - UNDO / REDO
 * ############################################################################
 *
 *  FIKIR: Ust uste konmus tabaklar. Son konan ilk alinir (LIFO).
 *    Undo yigini : yapilan her islem buraya konur. "Geri al" deyince tepeden alinir.
 *    Redo yigini : geri alinan islem buraya konur. "Yinele" deyince tepeden alinir.
 *    Kisi 3 iki ayri ActionStack kullanir; ikisi de bu fonksiyonlarla calisir.
 *
 *  Dizi ile yapildi:  top = en ustteki elemanin indeksi,  bos yigin: top == -1
 */

bool stack_init(ActionStack* stack, int capacity)
{
    if (stack == NULL) return false;
    if (capacity < 1) capacity = 8;
    stack->items = malloc(sizeof(HistoryAction) * (size_t)capacity);
    if (stack->items == NULL) {
        stack->top = -1;
        stack->capacity = 0;
        return false;
    }
    stack->top = -1;
    stack->capacity = capacity;
    return true;
}

void stack_destroy(ActionStack* stack)
{
    if (stack == NULL) return;
    free(stack->items);
    stack->items = NULL;
    stack->top = -1;
    stack->capacity = 0;
}

/* PUSH: tepeye koy. Doluysa iki katina buyut. O(1) (buyutme nadiren olur) */
bool stack_push(ActionStack* stack, HistoryAction action)
{
    if (stack == NULL || stack->items == NULL) return false;
    if (stack->top + 1 == stack->capacity) {
        if (stack->capacity > INT_MAX / 2) return false;  /* tasma korumasi */
        int new_cap = stack->capacity * 2;
        HistoryAction* bigger = realloc(stack->items, sizeof(HistoryAction) * (size_t)new_cap);
        if (bigger == NULL) return false;
        stack->items = bigger;
        stack->capacity = new_cap;
    }
    stack->top++;
    stack->items[stack->top] = action;
    return true;
}

/* POP: tepeden al. O(1) */
bool stack_pop(ActionStack* stack, HistoryAction* out_action)
{
    if (stack == NULL || stack->top < 0) return false;
    if (out_action != NULL) *out_action = stack->items[stack->top];
    stack->top--;
    return true;
}

/* PEEK: tepeye bak, alma. O(1)
 * Kisi 3 bunu "tepedeki islem de ayni gruptan mi?" diye bakmak icin kullanir. */
bool stack_peek(const ActionStack* stack, HistoryAction* out_action)
{
    if (stack == NULL || stack->top < 0) return false;
    if (out_action != NULL) *out_action = stack->items[stack->top];
    return true;
}

bool stack_is_empty(const ActionStack* stack)
{
    return stack == NULL || stack->top < 0;
}

/* CLEAR: hepsini unut (bellegi tutmaya devam et). O(1)
 * Yeni bir islem yapilinca redo yigini temizlenir. */
void stack_clear(ActionStack* stack)
{
    if (stack != NULL) stack->top = -1;
}


/* ############################################################################
 *  BOLUM 4: SALON GRAFI + DIJKSTRA
 * ############################################################################
 *
 *  FIKIR:
 *    Salonlar = dugum, koridorlar = kenar, agirlik = yurume mesafesi (metre).
 *    adj_weight[a][b] = 0  -> a ile b arasinda koridor yok
 *    adj_weight[a][b] = 40 -> a'dan b'ye 40 metre
 *
 *  Istenen salon doluysa: o salondan Dijkstra calistirilir, salonlar mesafeye
 *  gore siralanir, ilk BOS olan onerilir. (Bos mu kontrolunu Kisi 3 yapar.)
 *
 *  Bu, hocanin derste gosterdigi dizi tabanli Dijkstra ile ayni mantik:
 *  dist[], visited[], minDistance, O(V^2).
 */

bool graph_init(RoomGraph* g, int room_count)
{
    if (g == NULL || room_count < 1 || room_count > MAX_ROOMS) return false;
    g->room_count = room_count;
    for (int a = 0; a < MAX_ROOMS; a++)
        for (int b = 0; b < MAX_ROOMS; b++)
            g->adj_weight[a][b] = 0;          /* baslangicta hic koridor yok */
    return true;
}

/* Yonsuz kenar: a->b ve b->a ayni mesafe */
bool graph_add_edge(RoomGraph* g, int room_a, int room_b, int weight)
{
    if (g == NULL) return false;
    if (room_a < 0 || room_a >= g->room_count) return false;
    if (room_b < 0 || room_b >= g->room_count) return false;
    if (room_a == room_b) return false;                     /* kendine koridor olmaz */
    if (weight <= 0 || weight >= GRAPH_INF) return false;   /* mesafe pozitif ve makul */

    g->adj_weight[room_a][room_b] = weight;
    g->adj_weight[room_b][room_a] = weight;
    return true;
}

/* Henuz kesinlesmemis salonlar icinde mesafesi EN KUCUK olani bul.
 * Hic kalmadiysa ya da kalanlara ulasilamiyorsa -1. (Hocanin minDistance'i) */
static int graph_min_distance(const int dist[], const bool visited[], int n)
{
    int min_value = GRAPH_INF;
    int min_index = -1;
    for (int v = 0; v < n; v++) {
        if (!visited[v] && dist[v] < min_value) {
            min_value = dist[v];
            min_index = v;
        }
    }
    return min_index;
}

bool graph_dijkstra(const RoomGraph* g, int source_room,
                    int out_dist[MAX_ROOMS], int out_prev[MAX_ROOMS])
{
    if (g == NULL || out_dist == NULL || out_prev == NULL) return false;
    if (source_room < 0 || source_room >= g->room_count)   return false;

    bool visited[MAX_ROOMS];

    /* 1) Herkes "sonsuz uzakta", kimse ziyaret edilmedi, kimsenin oncesi yok */
    for (int v = 0; v < MAX_ROOMS; v++) {
        out_dist[v] = GRAPH_INF;
        out_prev[v] = -1;
        visited[v]  = false;
    }
    out_dist[source_room] = 0;           /* kaynagin kendine uzakligi 0 */

    /* 2) Her turda en yakin kesinlesmemis salonu sec ve kesinlestir */
    for (int count = 0; count < g->room_count; count++) {
        int u = graph_min_distance(out_dist, visited, g->room_count);
        if (u == -1) break;              /* kalanlara ulasilamiyor */
        visited[u] = true;

        /* 3) u'nun komsularini guncelle (relaxation / gevsetme) */
        for (int v = 0; v < g->room_count; v++) {
            int w = g->adj_weight[u][v];
            if (w > 0 && !visited[v]) {
                /* long long: iki buyuk sayi toplaninca int tasmasin diye */
                long long new_dist = (long long)out_dist[u] + w;
                if (new_dist < out_dist[v]) {
                    out_dist[v] = (int)new_dist;   /* daha kisa yol bulundu */
                    out_prev[v] = u;               /* v'ye u uzerinden gelindi */
                }
            }
        }
    }
    return true;
}

/* Yolu geri kur: hedeften prev[] ile kaynaga kadar geri yuru, sonra ters cevir.
 * Ornek: prev = {-1, 0, 1}  hedef 2  ->  2 <- 1 <- 0  ->  yol: 0, 1, 2  (3 dugum) */
int graph_reconstruct_path(const int prev[MAX_ROOMS], int source_room, int target_room,
                           int* out_path, int max_steps)
{
    if (prev == NULL || out_path == NULL || max_steps < 1) return 0;
    if (source_room < 0 || source_room >= MAX_ROOMS) return 0;
    if (target_room < 0 || target_room >= MAX_ROOMS) return 0;

    int reversed[MAX_ROOMS];
    int len = 0;
    int cur = target_room;

    /* hedeften geriye yuru (en fazla MAX_ROOMS adim: dongu olsa bile takilmayiz) */
    while (len < MAX_ROOMS) {
        if (cur < 0 || cur >= MAX_ROOMS) return 0;  /* zincir koptu: yol yok */
        reversed[len++] = cur;
        if (cur == source_room) break;               /* kaynaga vardik */
        cur = prev[cur];
    }

    if (reversed[len - 1] != source_room) return 0; /* kaynaga varilamadi */
    if (len > max_steps) return 0;                  /* cikti dizisi kucuk */

    /* ters cevirerek kaynaktan hedefe sirala */
    for (int i = 0; i < len; i++)
        out_path[i] = reversed[len - 1 - i];
    return len;
}


/* ############################################################################
 *  TESTLER  (sadece -DTEST_KISI2 ile derlenince calisir)
 * ############################################################################
 *
 *  Iki tur test var:
 *   A) ELLE YAZILMIS TESTLER: kucuk, elle hesaplanabilen ornekler.
 *   B) STRES TESTLERI: binlerce rastgele islem yapilir ve sonuclar, yavas ama
 *      "kesin dogru" olan basit bir referans ile karsilastirilir.
 *      Rastgele sayilar sabit bir tohumdan uretilir: her calistirmada ayni.
 */
#ifdef TEST_KISI2
#include <stdio.h>

static int passed = 0, failed = 0;
#define CHECK(cond, msg) do {                                   \
        if (cond) { passed++; printf("  [OK]   %s\n", msg); }   \
        else      { failed++; printf("  [HATA] %s\n", msg); }   \
    } while (0)

static Reservation make_res(int id, int room, int start, int end, int prio)
{
    Reservation r = {0};
    r.id = id; r.room_id = room; r.user_id = 100 + id;
    r.start_min = start; r.end_min = end; r.priority = prio;
    r.status = STATUS_ACTIVE;
    return r;
}

/* Tekrarlanabilir rastgele sayi: 0 .. n-1 */
static unsigned int seed = 12345u;
static int rnd(int n)
{
    seed = seed * 1103515245u + 12345u;
    return (int)((seed >> 16) % (unsigned int)n);
}

/* ---------------- A) ELLE YAZILMIS TESTLER ---------------- */

static void test_heap(void)
{
    printf("\n--- MIN-HEAP ---\n");
    MinHeap h;
    CHECK(heap_init(&h, 2), "heap_init (kapasite 2)");

    /* bitis saatleri: 11:40, 10:00, 10:50, 09:30, 12:00 */
    heap_push(&h, make_res(1, 0, 600, 700, 0));
    heap_push(&h, make_res(2, 0, 540, 600, 0));
    heap_push(&h, make_res(3, 1, 600, 650, 0));
    heap_push(&h, make_res(4, 2, 480, 570, 0));
    heap_push(&h, make_res(5, 3, 660, 720, 0));
    CHECK(h.size == 5 && h.capacity >= 5, "5 ekleme + realloc ile buyume");

    Reservation r;
    heap_peek(&h, &r);
    CHECK(r.id == 4, "peek: en erken biten (09:30, id 4)");

    CHECK(heap_remove_by_id(&h, 3), "ortadan silme (id 3)");
    CHECK(!heap_remove_by_id(&h, 99), "olmayan id silinemez");

    int expected[] = {4, 2, 1, 5};   /* 570, 600, 700, 720 */
    bool order_ok = true;
    for (int i = 0; i < 4; i++) {
        heap_pop(&h, &r);
        if (r.id != expected[i]) order_ok = false;
    }
    CHECK(order_ok, "pop sirasi bitis saatine gore: 4, 2, 1, 5");
    CHECK(!heap_pop(&h, &r), "bos heap'ten pop false doner");
    heap_destroy(&h);
}

static void test_queue(void)
{
    printf("\n--- BEKLEME KUYRUGU ---\n");
    WaitQueue q;
    wqueue_init(&q);
    wqueue_enqueue(&q, make_res(10, 2, 600, 660, 0));  /* p=0 */
    wqueue_enqueue(&q, make_res(11, 2, 630, 690, 2));  /* p=2 */
    wqueue_enqueue(&q, make_res(12, 1, 540, 600, 2));  /* p=2 */
    wqueue_enqueue(&q, make_res(13, 2, 700, 760, 1));  /* p=1 */
    /* beklenen sira: 11 (p2), 12 (p2, numarasi buyuk), 13 (p1), 10 (p0) */
    CHECK(q.count == 4 && q.head->res.id == 11 && q.tail->res.id == 10,
          "oncelik sirasi: bas 11, son 10");

    Reservation r;
    /* Salon 2'de [600, 700) bosaldi: 11 (630-690) sigar, once o gelmeli */
    CHECK(wqueue_pop_fitting(&q, 2, 600, 700, &r) && r.id == 11,
          "pop_fitting: salon 2, [600,700) -> id 11");
    CHECK(!wqueue_pop_fitting(&q, 3, 0, 1440, &r), "salon 3 icin talep yok");

    /* geri alma senaryosu: 11 kuyruga geri donunce yine en basa oturmali */
    wqueue_enqueue(&q, make_res(11, 2, 630, 690, 2));
    CHECK(q.head->res.id == 11, "geri donen talep eski yerine (en basa) oturdu");
    wqueue_remove_by_id(&q, 11);

    CHECK(wqueue_remove_by_id(&q, 10) && q.tail->res.id == 13,
          "sondan silme sonrasi tail dogru (13)");

    /* saat 10:00 (600) oldu: 09:00'da baslamak isteyen 12 atilmali */
    int dropped = wqueue_drop_expired(&q, 600, &r, 1);
    CHECK(dropped == 1 && r.id == 12 && q.count == 1, "drop_expired: id 12 atildi");

    CHECK(wqueue_dequeue(&q, &r) && r.id == 13 && q.head == NULL && q.tail == NULL,
          "son eleman cikinca kuyruk tamamen bos");
    wqueue_destroy(&q);
}

static void test_stack(void)
{
    printf("\n--- STACK (UNDO/REDO) ---\n");
    ActionStack s;
    CHECK(stack_init(&s, 1), "stack_init (kapasite 1)");
    CHECK(stack_is_empty(&s), "baslangicta bos");

    HistoryAction a = {0};
    for (int i = 1; i <= 3; i++) {
        a.type = ACTION_CREATE;
        a.after_state = make_res(i, 0, 0, 10, 0);
        a.group_id = (i == 3) ? 2 : 1;
        stack_push(&s, a);
    }
    CHECK(s.top == 2 && s.capacity >= 3, "3 push + buyume");

    HistoryAction t;
    stack_peek(&s, &t);
    CHECK(t.after_state.id == 3 && t.group_id == 2, "peek: en son konan (id 3)");
    stack_pop(&s, &t);
    stack_pop(&s, &t);
    CHECK(t.after_state.id == 2, "LIFO: ikinci pop id 2");
    stack_clear(&s);
    CHECK(stack_is_empty(&s) && !stack_pop(&s, &t), "clear sonrasi bos");
    stack_destroy(&s);
}

static void test_dijkstra(void)
{
    printf("\n--- SALON GRAFI + DIJKSTRA ---\n");
    /*
     *   0 Amfi ---40--- 1 Lab ---10--- 2 Seminer
     *     |                              |
     *     +----------100-----------------+
     *     |
     *    25
     *     |
     *   3 Toplanti          4 Depo (koridor yok)
     */
    RoomGraph g;
    CHECK(graph_init(&g, 5), "graph_init (5 salon)");
    CHECK(!graph_init(&g, MAX_ROOMS + 1), "MAX_ROOMS'tan fazla salon reddedilir");
    graph_init(&g, 5);
    graph_add_edge(&g, 0, 1, 40);
    graph_add_edge(&g, 1, 2, 10);
    graph_add_edge(&g, 0, 2, 100);
    graph_add_edge(&g, 0, 3, 25);
    CHECK(!graph_add_edge(&g, 0, 9, 5), "gecersiz salona kenar eklenemez");
    CHECK(!graph_add_edge(&g, 0, 1, GRAPH_INF), "asiri buyuk mesafe reddedilir");

    int dist[MAX_ROOMS], prev[MAX_ROOMS];
    CHECK(graph_dijkstra(&g, 0, dist, prev), "dijkstra calisti (kaynak 0)");
    CHECK(dist[0] == 0 && dist[1] == 40 && dist[2] == 50 && dist[3] == 25,
          "mesafeler: 0, 40, 50 (100 degil!), 25");
    CHECK(dist[4] == GRAPH_INF && prev[4] == -1, "depoya ulasilamaz (INF)");

    int path[MAX_ROOMS];
    int n = graph_reconstruct_path(prev, 0, 2, path, MAX_ROOMS);
    CHECK(n == 3 && path[0] == 0 && path[1] == 1 && path[2] == 2,
          "yol 0 -> 2 : 0, 1, 2");
    CHECK(graph_reconstruct_path(prev, 0, 4, path, MAX_ROOMS) == 0,
          "ulasilamayan hedef icin yol 0 dugum");
    CHECK(graph_reconstruct_path(prev, 0, 0, path, MAX_ROOMS) == 1 && path[0] == 0,
          "kaynaktan kendine yol: tek dugum");

    int broken[MAX_ROOMS];
    for (int i = 0; i < MAX_ROOMS; i++) broken[i] = 999;   /* bozuk prev dizisi */
    CHECK(graph_reconstruct_path(broken, 0, 2, path, MAX_ROOMS) == 0,
          "bozuk prev dizisinde cokmeden 0 doner");
}

/* ---------------- B) STRES TESTLERI ---------------- */

/* Heap kurali: her dugum ebeveyninden once gelmemeli */
static bool heap_property_ok(const MinHeap* h)
{
    for (int i = 1; i < h->size; i++)
        if (heap_less(&h->data[i], &h->data[(i - 1) / 2])) return false;
    return true;
}

static void stress_heap(void)
{
    enum { MAXN = 3000 };
    static Reservation ref[MAXN];      /* referans: siralanmamis basit dizi */
    int ref_n = 0, next_id = 1;
    bool ok = true;
    MinHeap h;
    heap_init(&h, 1);

    for (int step = 0; step < 20000; step++) {
        int op = rnd(4);
        if (op <= 1 && ref_n < MAXN) {                       /* push */
            Reservation r = make_res(next_id++, rnd(6), 0, 1 + rnd(1440), 0);
            if (!heap_push(&h, r)) ok = false;
            ref[ref_n++] = r;
        } else if (op == 2) {                                /* pop */
            Reservation r;
            bool got = heap_pop(&h, &r);
            if (ref_n == 0) {
                if (got) ok = false;
            } else {
                int k = 0;                                   /* referansta en kucugu bul */
                for (int i = 1; i < ref_n; i++)
                    if (heap_less(&ref[i], &ref[k])) k = i;
                if (!got || r.id != ref[k].id) ok = false;
                ref[k] = ref[--ref_n];
            }
        } else {                                             /* remove_by_id */
            if (ref_n > 0 && rnd(4) != 0) {
                int k = rnd(ref_n);
                if (!heap_remove_by_id(&h, ref[k].id)) ok = false;
                ref[k] = ref[--ref_n];
            } else if (heap_remove_by_id(&h, -5)) {
                ok = false;                                  /* olmayan id silinmemeli */
            }
        }
        if (h.size != ref_n || !heap_property_ok(&h)) ok = false;
    }
    CHECK(ok, "heap: 20.000 rastgele islem, her adimda referansla ayni ve kurali saglam");
    heap_destroy(&h);
}

/* Kuyrugu referans diziyle karsilastir: ayni sira, dogru count ve tail */
static bool queue_matches(const WaitQueue* q, const Reservation* ref, int n)
{
    if (q->count != n) return false;
    const WaitNode* cur = q->head;
    const WaitNode* last = NULL;
    for (int i = 0; i < n; i++) {
        if (cur == NULL || cur->res.id != ref[i].id) return false;
        last = cur;
        cur = cur->next;
    }
    return cur == NULL && q->tail == last;
}

static void stress_queue(void)
{
    enum { MAXN = 2000 };
    static Reservation ref[MAXN];      /* referans: sira kuralina gore sirali dizi */
    static Reservation pool[MAXN];     /* cikarilanlar: "geri alma" gibi tekrar eklenir */
    int n = 0, pool_n = 0, next_id = 1;
    bool ok = true;
    WaitQueue q;
    wqueue_init(&q);

    for (int step = 0; step < 20000; step++) {
        int op = rnd(7);
        if ((op <= 1 || (op == 6 && pool_n > 0)) && n < MAXN) {   /* enqueue */
            Reservation r;
            if (op == 6) {                                       /* eski talep geri donuyor */
                int k = rnd(pool_n);
                r = pool[k];
                pool[k] = pool[--pool_n];
            } else {
                int s = rnd(1300);
                r = make_res(next_id++, rnd(4), s, s + 10 + rnd(120), rnd(3));
            }
            if (!wqueue_enqueue(&q, r)) ok = false;
            int pos = 0;                                         /* referansta dogru yer */
            while (pos < n && wqueue_before(&ref[pos], &r)) pos++;
            for (int i = n; i > pos; i--) ref[i] = ref[i - 1];
            ref[pos] = r;
            n++;
        } else if (op == 2) {                                    /* dequeue */
            Reservation r;
            bool got = wqueue_dequeue(&q, &r);
            if (n == 0) { if (got) ok = false; }
            else {
                if (!got || r.id != ref[0].id) ok = false;
                if (pool_n < MAXN) pool[pool_n++] = ref[0];
                for (int i = 0; i + 1 < n; i++) ref[i] = ref[i + 1];
                n--;
            }
        } else if (op == 3) {                                    /* remove_by_id */
            int target = (n > 0 && rnd(4) != 0) ? ref[rnd(n)].id : -7;
            int k = -1;
            for (int i = 0; i < n; i++) if (ref[i].id == target) k = i;
            if (wqueue_remove_by_id(&q, target) != (k >= 0)) ok = false;
            if (k >= 0) {
                if (pool_n < MAXN) pool[pool_n++] = ref[k];
                for (int i = k; i + 1 < n; i++) ref[i] = ref[i + 1];
                n--;
            }
        } else if (op == 4) {                                    /* pop_fitting */
            int room = rnd(4), a = rnd(1300), b = a + rnd(400);
            int k = -1;
            for (int i = 0; i < n && k < 0; i++)
                if (ref[i].room_id == room && a <= ref[i].start_min && ref[i].end_min <= b) k = i;
            Reservation r;
            bool got = wqueue_pop_fitting(&q, room, a, b, &r);
            if (got != (k >= 0) || (got && r.id != ref[k].id)) ok = false;
            if (k >= 0) {
                for (int i = k; i + 1 < n; i++) ref[i] = ref[i + 1];
                n--;
            }
        } else if (op == 5 && rnd(20) == 0) {                    /* drop_expired (seyrek) */
            int t = rnd(150);
            int expected = 0, m = 0;
            for (int i = 0; i < n; i++) {
                if (ref[i].start_min < t) expected++;
                else ref[m++] = ref[i];
            }
            if (wqueue_drop_expired(&q, t, NULL, 0) != expected) ok = false;
            n = m;
        }
        if (!queue_matches(&q, ref, n)) ok = false;
    }
    CHECK(ok, "kuyruk: 20.000 rastgele islem, sira/count/tail her adimda referansla ayni");
    wqueue_destroy(&q);
}

static void stress_stack(void)
{
    enum { MAXN = 5000 };
    static int ref[MAXN];
    int n = 0;
    bool ok = true;
    ActionStack s;
    stack_init(&s, 1);

    for (int step = 0; step < 20000; step++) {
        int op = rnd(10);
        HistoryAction a = {0};
        if (op < 5 && n < MAXN) {                    /* push */
            a.group_id = rnd(100000);
            if (!stack_push(&s, a)) ok = false;
            ref[n++] = a.group_id;
        } else if (op < 8) {                         /* pop */
            bool got = stack_pop(&s, &a);
            if (got != (n > 0) || (got && a.group_id != ref[--n])) ok = false;
        } else if (op == 8) {                        /* peek */
            bool got = stack_peek(&s, &a);
            if (got != (n > 0) || (got && a.group_id != ref[n - 1])) ok = false;
        } else if (rnd(50) == 0) {                   /* clear (seyrek) */
            stack_clear(&s);
            n = 0;
        }
        if (s.top + 1 != n || stack_is_empty(&s) != (n == 0)) ok = false;
    }
    CHECK(ok, "stack: 20.000 rastgele islem, her adimda referansla ayni (LIFO)");
    stack_destroy(&s);
}

static void stress_dijkstra(void)
{
    bool ok = true;
    for (int trial = 0; trial < 300; trial++) {
        int n = 1 + rnd(MAX_ROOMS);
        RoomGraph g;
        graph_init(&g, n);
        int edges = rnd(n * 3 + 1);
        for (int k = 0; k < edges; k++) {
            int a = rnd(n), b = rnd(n);
            if (a != b) graph_add_edge(&g, a, b, 1 + rnd(100));
        }

        /* Referans: Floyd-Warshall (tum ciftler, O(V^3), yavas ama kesin) */
        static long long fw[MAX_ROOMS][MAX_ROOMS];
        const long long INF = (long long)GRAPH_INF;
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++)
                fw[i][j] = (i == j) ? 0 : (g.adj_weight[i][j] > 0 ? g.adj_weight[i][j] : INF);
        for (int k = 0; k < n; k++)
            for (int i = 0; i < n; i++)
                for (int j = 0; j < n; j++)
                    if (fw[i][k] + fw[k][j] < fw[i][j]) fw[i][j] = fw[i][k] + fw[k][j];

        int src = rnd(n);
        int dist[MAX_ROOMS], prev[MAX_ROOMS], path[MAX_ROOMS];
        if (!graph_dijkstra(&g, src, dist, prev)) ok = false;

        for (int v = 0; v < n; v++) {
            long long expected = fw[src][v] >= INF ? INF : fw[src][v];
            if (dist[v] != expected) ok = false;

            int len = graph_reconstruct_path(prev, src, v, path, MAX_ROOMS);
            if (dist[v] == GRAPH_INF) {
                if (len != 0) ok = false;            /* ulasilamayana yol olmamali */
            } else {
                /* yol kaynakta baslamali, hedefte bitmeli, kenarlarin toplami dist olmali */
                if (len < 1 || path[0] != src || path[len - 1] != v) { ok = false; continue; }
                long long sum = 0;
                for (int i = 0; i + 1 < len; i++) {
                    int w = g.adj_weight[path[i]][path[i + 1]];
                    if (w <= 0) ok = false;
                    sum += w;
                }
                if (sum != dist[v]) ok = false;
            }
        }
    }
    CHECK(ok, "dijkstra: 300 rastgele graf, Floyd-Warshall ile ayni mesafeler, yollar gecerli");
}

int main(void)
{
    printf("KISI 2 MODUL TESTLERI\n");
    test_heap();
    test_queue();
    test_stack();
    test_dijkstra();

    printf("\n--- STRES TESTLERI (rastgele, referansla karsilastirmali) ---\n");
    stress_heap();
    stress_queue();
    stress_stack();
    stress_dijkstra();

    printf("\nSONUC: %d gecti, %d hatali\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
#endif /* TEST_KISI2 */


/* ############################################################################
 *  HIZ OLCUMU  (sadece -DHIZ_KISI2 ile derlenince calisir)
 * ############################################################################
 *  Rapordaki karmasiklik tablosunu gercek olcumle desteklemek icin.
 *  Beklenti: heap islemleri n buyudukce COK YAVAS artar (log n);
 *  araya ekleme yapilan kuyruk islemi n ile DOGRUSAL artar (n).
 */
#ifdef HIZ_KISI2
#include <stdio.h>
#include <time.h>

static unsigned int hseed = 777u;
static int hrnd(int n)
{
    hseed = hseed * 1103515245u + 12345u;
    return (int)((hseed >> 16) % (unsigned int)n);
}

static double ns_since(clock_t start, long ops)
{
    return (double)(clock() - start) * 1e9 / CLOCKS_PER_SEC / (double)ops;
}

int main(void)
{
    printf("Islem basina ortalama sure (nanosaniye)\n\n");
    printf("%10s %12s %12s %16s\n", "n", "heap_push", "heap_pop", "wqueue_enqueue*");

    int sizes[] = {1000, 10000, 100000, 1000000};
    for (int s = 0; s < 4; s++) {
        int n = sizes[s];
        Reservation r = {0};

        MinHeap h;
        heap_init(&h, 16);
        clock_t t0 = clock();
        for (int i = 0; i < n; i++) {
            r.id = i;
            r.end_min = hrnd(1440);
            heap_push(&h, r);
        }
        double push_ns = ns_since(t0, n);
        t0 = clock();
        for (int i = 0; i < n; i++) heap_pop(&h, NULL);
        double pop_ns = ns_since(t0, n);
        heap_destroy(&h);

        if (n <= 10000) {
            WaitQueue q;
            wqueue_init(&q);
            t0 = clock();
            for (int i = 0; i < n; i++) {
                r.id = i;
                r.priority = hrnd(3);        /* bircogu araya girer: O(n) */
                wqueue_enqueue(&q, r);
            }
            double enq_ns = ns_since(t0, n);
            wqueue_destroy(&q);
            printf("%10d %12.1f %12.1f %16.1f\n", n, push_ns, pop_ns, enq_ns);
        } else {
            printf("%10d %12.1f %12.1f %16s\n", n, push_ns, pop_ns, "(cok yavas)");
        }
    }
    printf("\n* rastgele oncelikle; araya ekleme O(n) oldugu icin n ile dogrusal artar.\n");

    /* Dijkstra: 32 salon, her cift arasinda koridor (en kotu durum) */
    RoomGraph g;
    graph_init(&g, MAX_ROOMS);
    for (int a = 0; a < MAX_ROOMS; a++)
        for (int b = a + 1; b < MAX_ROOMS; b++)
            graph_add_edge(&g, a, b, 1 + hrnd(100));
    int dist[MAX_ROOMS], prev[MAX_ROOMS];
    long runs = 20000;
    clock_t t0 = clock();
    for (long i = 0; i < runs; i++) graph_dijkstra(&g, (int)(i % MAX_ROOMS), dist, prev);
    printf("\nDijkstra (32 salon, tam bagli graf): %.0f ns / calistirma\n", ns_since(t0, runs));
    return 0;
}
#endif /* HIZ_KISI2 */
