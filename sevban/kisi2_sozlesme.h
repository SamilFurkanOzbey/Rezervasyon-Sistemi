#ifndef KISI2_SOZLESME_H
#define KISI2_SOZLESME_H

#include "common.h"

/*
 * Kisi 2 Modulu (kisi2_modul.c)
 * - Min-Heap (bitis saatine gore aktif rezervasyonlar)
 * - Oncelikli Bekleme Kuyrugu (bagli liste)
 * - Stack (Undo / Redo gecmisi)
 * - Salon Grafi ve Dijkstra en kisa yol algoritmasi
 */

/* --- 1. Min-Heap (en erken biten kayit ustte) --- */
typedef struct {
    Reservation* data;
    int size;
    int capacity;
} MinHeap;

bool heap_init(MinHeap* heap, int initial_capacity);
void heap_destroy(MinHeap* heap);
bool heap_push(MinHeap* heap, Reservation res);
bool heap_peek(const MinHeap* heap, Reservation* out_res);
bool heap_pop(MinHeap* heap, Reservation* out_res);
bool heap_remove_by_id(MinHeap* heap, int res_id);

/* --- 2. Oncelikli Bekleme Kuyrugu (Bagli Liste) ---
 * Yuksek priority degeri olan talep once gelir; esitlikte kucuk ID (once basvuran) oncedir.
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

/* Verilen salon ve [window_start, window_end) araligina tam sigan ilk talebi cikarir. */
bool wqueue_pop_fitting(WaitQueue* q, int room_id, int window_start, int window_end,
                        Reservation* out_res);

/* Baslangic saati gecmis (start_min < current_min) bekleyen talepleri kuyruktan cikarir. */
int  wqueue_drop_expired(WaitQueue* q, int current_min, Reservation* out_dropped, int max_out);

/* --- 3. Stack (Undo / Redo) --- */
typedef enum {
    ACTION_CREATE = 0,
    ACTION_CANCEL,
    ACTION_AUTO_RESCHEDULE
} ActionType;

typedef struct {
    ActionType type;
    Reservation before_state;
    Reservation after_state;
    int group_id;  /* Ayni komuttan olusan bagli adimlari (iptal + otomatik atama) gruplar */
} HistoryAction;

typedef struct {
    HistoryAction* items;
    int top;
    int capacity;
} ActionStack;

bool stack_init(ActionStack* stack, int capacity);
void stack_destroy(ActionStack* stack);
bool stack_push(ActionStack* stack, HistoryAction action);
bool stack_pop(ActionStack* stack, HistoryAction* out_action);
bool stack_peek(const ActionStack* stack, HistoryAction* out_action);
bool stack_is_empty(const ActionStack* stack);
void stack_clear(ActionStack* stack);

/* --- 4. Salon Grafi ve Dijkstra --- */
#define GRAPH_INF 1000000000

typedef struct {
    int room_count;
    int adj_weight[MAX_ROOMS][MAX_ROOMS];
} RoomGraph;

bool graph_init(RoomGraph* g, int room_count);
bool graph_add_edge(RoomGraph* g, int room_a, int room_b, int weight);

bool graph_dijkstra(const RoomGraph* g, int source_room,
                    int out_dist[MAX_ROOMS], int out_prev[MAX_ROOMS]);

int  graph_reconstruct_path(const int prev[MAX_ROOMS], int source_room, int target_room,
                            int* out_path, int max_steps);

#endif /* KISI2_SOZLESME_H */
