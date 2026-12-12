/*
 * kisi2_stub.c
 * Kisi 2'nin gercek modulu gelene kadar test amacli gecici dosya.
 */

#include <stdlib.h>
#include "kisi2_sozlesme.h"

/* --- Min-Heap (gecici dizi surumu) --- */

static int en_erken_indeks(const MinHeap* heap) {
    int en_iyi = 0;
    int i;
    for (i = 1; i < heap->size; i++) {
        if (heap->data[i].end_min < heap->data[en_iyi].end_min ||
            (heap->data[i].end_min == heap->data[en_iyi].end_min &&
             heap->data[i].id < heap->data[en_iyi].id)) {
            en_iyi = i;
        }
    }
    return en_iyi;
}

bool heap_init(MinHeap* heap, int initial_capacity) {
    if (initial_capacity < 1) initial_capacity = 1;
    heap->data = (Reservation*)malloc(sizeof(Reservation) * (size_t)initial_capacity);
    if (heap->data == NULL) return false;
    heap->size = 0;
    heap->capacity = initial_capacity;
    return true;
}

void heap_destroy(MinHeap* heap) {
    free(heap->data);
    heap->data = NULL;
    heap->size = 0;
    heap->capacity = 0;
}

bool heap_push(MinHeap* heap, Reservation res) {
    if (heap->size == heap->capacity) {
        int yeni_kap = heap->capacity * 2;
        Reservation* yeni_dizi = (Reservation*)realloc(heap->data, sizeof(Reservation) * (size_t)yeni_kap);
        if (yeni_dizi == NULL) return false;
        heap->data = yeni_dizi;
        heap->capacity = yeni_kap;
    }
    heap->data[heap->size++] = res;
    return true;
}

bool heap_peek(const MinHeap* heap, Reservation* out_res) {
    if (heap->size == 0) return false;
    if (out_res != NULL) *out_res = heap->data[en_erken_indeks(heap)];
    return true;
}

bool heap_pop(MinHeap* heap, Reservation* out_res) {
    int idx;
    if (heap->size == 0) return false;
    idx = en_erken_indeks(heap);
    if (out_res != NULL) *out_res = heap->data[idx];
    heap->data[idx] = heap->data[--heap->size];
    return true;
}

bool heap_remove_by_id(MinHeap* heap, int res_id) {
    int i;
    for (i = 0; i < heap->size; i++) {
        if (heap->data[i].id == res_id) {
            heap->data[i] = heap->data[--heap->size];
            return true;
        }
    }
    return false;
}

/* --- Oncelikli Bekleme Kuyrugu --- */

void wqueue_init(WaitQueue* q) {
    q->head = NULL;
    q->tail = NULL;
    q->count = 0;
}

void wqueue_destroy(WaitQueue* q) {
    WaitNode* curr = q->head;
    while (curr != NULL) {
        WaitNode* sil = curr;
        curr = curr->next;
        free(sil);
    }
    q->head = NULL;
    q->tail = NULL;
    q->count = 0;
}

bool wqueue_enqueue(WaitQueue* q, Reservation res) {
    WaitNode* prev = NULL;
    WaitNode* curr = q->head;
    WaitNode* yeni = (WaitNode*)malloc(sizeof(WaitNode));
    if (yeni == NULL) return false;

    yeni->res = res;
    yeni->next = NULL;

    while (curr != NULL && curr->res.priority >= res.priority) {
        prev = curr;
        curr = curr->next;
    }

    yeni->next = curr;
    if (prev == NULL) q->head = yeni;
    else prev->next = yeni;

    if (curr == NULL) q->tail = yeni;
    q->count++;
    return true;
}

bool wqueue_dequeue(WaitQueue* q, Reservation* out_res) {
    WaitNode* ilk = q->head;
    if (ilk == NULL) return false;
    if (out_res != NULL) *out_res = ilk->res;
    q->head = ilk->next;
    if (q->head == NULL) q->tail = NULL;
    q->count--;
    free(ilk);
    return true;
}

bool wqueue_remove_by_id(WaitQueue* q, int res_id) {
    WaitNode* prev = NULL;
    WaitNode* curr = q->head;
    while (curr != NULL) {
        if (curr->res.id == res_id) {
            if (prev == NULL) q->head = curr->next;
            else prev->next = curr->next;
            if (q->tail == curr) q->tail = prev;
            q->count--;
            free(curr);
            return true;
        }
        prev = curr;
        curr = curr->next;
    }
    return false;
}

bool wqueue_pop_fitting(WaitQueue* q, int room_id, int window_start, int window_end,
                        Reservation* out_res) {
    WaitNode* prev = NULL;
    WaitNode* curr = q->head;
    while (curr != NULL) {
        if (curr->res.room_id == room_id &&
            window_start <= curr->res.start_min &&
            curr->res.end_min <= window_end) {
            if (out_res != NULL) *out_res = curr->res;
            if (prev == NULL) q->head = curr->next;
            else prev->next = curr->next;
            if (q->tail == curr) q->tail = prev;
            q->count--;
            free(curr);
            return true;
        }
        prev = curr;
        curr = curr->next;
    }
    return false;
}

int wqueue_drop_expired(WaitQueue* q, int current_min, Reservation* out_dropped, int max_out) {
    int atilan = 0;
    WaitNode* prev = NULL;
    WaitNode* curr = q->head;

    while (curr != NULL) {
        if (curr->res.start_min < current_min) {
            WaitNode* sil = curr;
            if (out_dropped != NULL && atilan < max_out) {
                out_dropped[atilan] = sil->res;
            }
            atilan++;
            curr = curr->next;
            if (prev == NULL) q->head = curr;
            else prev->next = curr;
            if (q->tail == sil) q->tail = prev;
            q->count--;
            free(sil);
        } else {
            prev = curr;
            curr = curr->next;
        }
    }
    return atilan;
}

/* --- Undo / Redo Stack --- */

bool stack_init(ActionStack* stack, int capacity) {
    if (capacity < 1) capacity = 1;
    stack->items = (HistoryAction*)malloc(sizeof(HistoryAction) * (size_t)capacity);
    if (stack->items == NULL) return false;
    stack->top = -1;
    stack->capacity = capacity;
    return true;
}

void stack_destroy(ActionStack* stack) {
    free(stack->items);
    stack->items = NULL;
    stack->top = -1;
    stack->capacity = 0;
}

bool stack_push(ActionStack* stack, HistoryAction action) {
    if (stack->top + 1 == stack->capacity) {
        int yeni_kap = stack->capacity * 2;
        HistoryAction* yeni = (HistoryAction*)realloc(stack->items, sizeof(HistoryAction) * (size_t)yeni_kap);
        if (yeni == NULL) return false;
        stack->items = yeni;
        stack->capacity = yeni_kap;
    }
    stack->items[++stack->top] = action;
    return true;
}

bool stack_pop(ActionStack* stack, HistoryAction* out_action) {
    if (stack->top < 0) return false;
    if (out_action != NULL) *out_action = stack->items[stack->top];
    stack->top--;
    return true;
}

bool stack_peek(const ActionStack* stack, HistoryAction* out_action) {
    if (stack->top < 0) return false;
    if (out_action != NULL) *out_action = stack->items[stack->top];
    return true;
}

bool stack_is_empty(const ActionStack* stack) {
    return stack->top < 0;
}

void stack_clear(ActionStack* stack) {
    stack->top = -1;
}

/* --- Salon Grafi ve Dijkstra --- */

bool graph_init(RoomGraph* g, int room_count) {
    int i, j;
    if (room_count < 1 || room_count > MAX_ROOMS) return false;
    g->room_count = room_count;
    for (i = 0; i < MAX_ROOMS; i++) {
        for (j = 0; j < MAX_ROOMS; j++) {
            g->adj_weight[i][j] = 0;
        }
    }
    return true;
}

bool graph_add_edge(RoomGraph* g, int room_a, int room_b, int weight) {
    if (room_a < 0 || room_a >= g->room_count) return false;
    if (room_b < 0 || room_b >= g->room_count) return false;
    if (room_a == room_b || weight <= 0) return false;

    g->adj_weight[room_a][room_b] = weight;
    g->adj_weight[room_b][room_a] = weight;
    return true;
}

bool graph_dijkstra(const RoomGraph* g, int source_room,
                    int out_dist[MAX_ROOMS], int out_prev[MAX_ROOMS]) {
    bool ziyaret[MAX_ROOMS];
    int i, adim, v;

    if (source_room < 0 || source_room >= g->room_count) return false;

    for (i = 0; i < g->room_count; i++) {
        out_dist[i] = GRAPH_INF;
        out_prev[i] = -1;
        ziyaret[i] = false;
    }
    out_dist[source_room] = 0;

    for (adim = 0; adim < g->room_count; adim++) {
        int u = -1;
        for (i = 0; i < g->room_count; i++) {
            if (!ziyaret[i] && out_dist[i] < GRAPH_INF &&
                (u == -1 || out_dist[i] < out_dist[u])) {
                u = i;
            }
        }
        if (u == -1) break;
        ziyaret[u] = true;

        for (v = 0; v < g->room_count; v++) {
            int agirlik = g->adj_weight[u][v];
            if (agirlik > 0 && !ziyaret[v] && out_dist[u] + agirlik < out_dist[v]) {
                out_dist[v] = out_dist[u] + agirlik;
                out_prev[v] = u;
            }
        }
    }
    return true;
}

int graph_reconstruct_path(const int prev[MAX_ROOMS], int source_room, int target_room,
                           int* out_path, int max_steps) {
    int ters[MAX_ROOMS];
    int uzunluk = 0;
    int dugum = target_room;
    int i;

    if (source_room < 0 || source_room >= MAX_ROOMS) return 0;
    if (target_room < 0 || target_room >= MAX_ROOMS) return 0;

    while (dugum != -1 && uzunluk < MAX_ROOMS) {
        ters[uzunluk++] = dugum;
        if (dugum == source_room) break;
        dugum = prev[dugum];
    }

    if (uzunluk == 0 || ters[uzunluk - 1] != source_room || uzunluk > max_steps) {
        return 0;
    }

    for (i = 0; i < uzunluk; i++) {
        out_path[i] = ters[uzunluk - 1 - i];
    }
    return uzunluk;
}
