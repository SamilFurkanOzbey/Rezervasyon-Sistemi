#ifndef KISI2_SOZLESME_H
#define KISI2_SOZLESME_H

#include "common.h"

/*
 * KISI 2 SOZLESMESI:
 * - Min-Heap (en erken biten aktif rezervasyon)
 * - Queue / Bagli Liste (oncelikli bekleme kuyrugu)
 * - Stack (Undo / Redo islem gecmisi)
 * - Kisa Yol (Dijkstra, komsuluk matrisi ile O(V^2))
 *
 * Sorumlu Dosya: kisi2_modul.c (veya scheduler_queues.c)
 */

/* --- 1. MIN-HEAP (En erken bitis zamani ustte; esitlikte kucuk id) --- */
typedef struct {
    Reservation* data;
    int size;
    int capacity;     /* dolunca realloc ile iki katina cikar */
} MinHeap;

bool heap_init(MinHeap* heap, int initial_capacity);
void heap_destroy(MinHeap* heap);
bool heap_push(MinHeap* heap, Reservation res);            /* O(log n) */
bool heap_peek(const MinHeap* heap, Reservation* out_res); /* O(1)     */
bool heap_pop(MinHeap* heap, Reservation* out_res);        /* O(log n) */
bool heap_remove_by_id(MinHeap* heap, int res_id);         /* O(n) arama + O(log n) onarim */

/* --- 2. QUEUE / BAGLI LISTE (Oncelikli Bekleme Kuyrugu) ---
 * [GUNCELLEME] Sira kurali: yuksek priority once; esit priority'de once gelen once (FIFO).
 * Bu yuzden enqueue O(n) (dogru yere ekleme), dequeue O(1).
 */
typedef struct WaitNode {
    Reservation res;
    struct WaitNode* next;
} WaitNode;

typedef struct {
    WaitNode* head;
    WaitNode* tail;
    int count;
} WaitQueue;

void wqueue_init(WaitQueue* q);
void wqueue_destroy(WaitQueue* q);
bool wqueue_enqueue(WaitQueue* q, Reservation res);
bool wqueue_dequeue(WaitQueue* q, Reservation* out_res);
bool wqueue_remove_by_id(WaitQueue* q, int res_id);

/* Kuyruk sirasina gore, room_id eslesen VE [window_start, window_end) penceresine
 * TAMAMEN sigan (window_start <= start_min && end_min <= window_end) ilk talebi cikarir. */
bool wqueue_pop_fitting(WaitQueue* q, int room_id, int window_start, int window_end,
                        Reservation* out_res);

/* [YENI] Baslangic saati gecmis (start_min < current_min) talepleri kuyruktan atar.
 * Atilan talepleri (varsa) out_dropped'a yazar; atilan sayisini dondurur. */
int  wqueue_drop_expired(WaitQueue* q, int current_min, Reservation* out_dropped, int max_out);

/* --- 3. STACK (UNDO / REDO) --- */
typedef enum {
    ACTION_CREATE = 0,
    ACTION_CANCEL,
    ACTION_AUTO_RESCHEDULE
} ActionType;

typedef struct {
    ActionType type;
    Reservation before_state;
    Reservation after_state;
    int group_id;  /* [YENI] Ayni kullanici isleminden dogan kayitlar ayni group_id'yi tasir.
                      Orn: iptal + ardindan gelen otomatik yerlestirme. Undo/Redo, ust ustteki
                      ayni group_id'li tum kayitlari BIRLIKTE geri alir / tekrar uygular. */
} HistoryAction;

typedef struct {
    HistoryAction* items;
    int top;       /* bos yigin: top == -1 */
    int capacity;  /* [GUNCELLEME] dolunca realloc ile buyur */
} ActionStack;

bool stack_init(ActionStack* stack, int capacity);
void stack_destroy(ActionStack* stack);
bool stack_push(ActionStack* stack, HistoryAction action);
bool stack_pop(ActionStack* stack, HistoryAction* out_action);
bool stack_peek(const ActionStack* stack, HistoryAction* out_action); /* [YENI] group_id kontrolu icin */
bool stack_is_empty(const ActionStack* stack);
void stack_clear(ActionStack* stack);  /* [YENI] yeni islem gelince redo yigini temizlenir */

/* --- 4. KISA YOL (DIJKSTRA - Salon Gecis Maliyeti) ---
 * Komsuluk matrisi: adj_weight[a][b] == 0 baglanti yok, > 0 mesafe. Yonsuz graf.
 * Dijkstra dizi tabanli surumdur: O(V^2) zaman, O(V) ek bellek.
 */
#define GRAPH_INF 1000000000   /* [YENI] ulasilamayan salonun mesafesi */

typedef struct {
    int room_count;
    int adj_weight[MAX_ROOMS][MAX_ROOMS];
} RoomGraph;

bool graph_init(RoomGraph* g, int room_count);  /* [GUNCELLEME] room_count > MAX_ROOMS ise false */
bool graph_add_edge(RoomGraph* g, int room_a, int room_b, int weight); /* [GUNCELLEME] gecersizse false */

/* source_room'dan tum salonlara en kisa mesafeleri (ulasilamazsa GRAPH_INF)
 * ve onceki dugumleri (kaynak ve ulasilamayanlar icin -1) hesaplar. */
bool graph_dijkstra(const RoomGraph* g, int source_room,
                    int out_dist[MAX_ROOMS], int out_prev[MAX_ROOMS]);

/* Hedef salona giden en kisa yolu (kaynaktan hedefe) out_path'e yazar;
 * dugum sayisini, yol yoksa 0 dondurur. */
int  graph_reconstruct_path(const int prev[MAX_ROOMS], int source_room, int target_room,
                            int* out_path, int max_steps);

#endif /* KISI2_SOZLESME_H */
