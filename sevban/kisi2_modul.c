/*
 * kisi2_modul.c
 * Kisi 2 - Min-Heap, Oncelikli Bekleme Kuyrugu, Undo/Redo Stack ve Dijkstra
 */

#include <stdlib.h>
#include <limits.h>
#include "kisi2_sozlesme.h"

/* --- 1. Min-Heap (Bitis saatine gore) --- */

/* Bitis saati kucuk olan once gelir; esitlikte kucuk ID secilir */
static bool heap_less(const Reservation* a, const Reservation* b)
{
    if (a->end_min != b->end_min)
        return a->end_min < b->end_min;
    return a->id < b->id;
}

static void heap_swap(Reservation* x, Reservation* y)
{
    Reservation tmp = *x;
    *x = *y;
    *y = tmp;
}

static void heap_sift_up(MinHeap* heap, int i)
{
    while (i > 0) {
        int parent = (i - 1) / 2;
        if (heap_less(&heap->data[i], &heap->data[parent])) {
            heap_swap(&heap->data[i], &heap->data[parent]);
            i = parent;
        } else {
            break;
        }
    }
}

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
            break;

        heap_swap(&heap->data[i], &heap->data[smallest]);
        i = smallest;
    }
}

bool heap_init(MinHeap* heap, int initial_capacity)
{
    if (heap == NULL) return false;
    if (initial_capacity < 1) initial_capacity = 4;

    heap->data = (Reservation*)malloc(sizeof(Reservation) * (size_t)initial_capacity);
    if (heap->data == NULL) {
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
    free(heap->data);
    heap->data = NULL;
    heap->size = heap->capacity = 0;
}

bool heap_push(MinHeap* heap, Reservation res)
{
    if (heap == NULL || heap->data == NULL) return false;

    if (heap->size == heap->capacity) {
        if (heap->capacity > INT_MAX / 2) return false;
        int new_cap = heap->capacity * 2;
        Reservation* bigger = (Reservation*)realloc(heap->data, sizeof(Reservation) * (size_t)new_cap);
        if (bigger == NULL) return false;
        heap->data = bigger;
        heap->capacity = new_cap;
    }

    heap->data[heap->size] = res;
    heap->size++;
    heap_sift_up(heap, heap->size - 1);
    return true;
}

bool heap_peek(const MinHeap* heap, Reservation* out_res)
{
    if (heap == NULL || heap->size == 0) return false;
    if (out_res != NULL) *out_res = heap->data[0];
    return true;
}

bool heap_pop(MinHeap* heap, Reservation* out_res)
{
    if (heap == NULL || heap->size == 0) return false;

    if (out_res != NULL) *out_res = heap->data[0];
    heap->size--;
    if (heap->size > 0) {
        heap->data[0] = heap->data[heap->size];
        heap_sift_down(heap, 0);
    }
    return true;
}

bool heap_remove_by_id(MinHeap* heap, int res_id)
{
    if (heap == NULL) return false;

    for (int i = 0; i < heap->size; i++) {
        if (heap->data[i].id == res_id) {
            heap->size--;
            if (i < heap->size) {
                heap->data[i] = heap->data[heap->size];
                heap_sift_up(heap, i);
                heap_sift_down(heap, i);
            }
            return true;
        }
    }
    return false;
}

/* --- 2. Oncelikli Bekleme Kuyrugu (Bagli Liste) --- */

/* Yuksek oncelik once; esit oncelikte kucuk ID (once gelen) once */
static bool wqueue_before(const Reservation* a, const Reservation* b)
{
    if (a->priority != b->priority)
        return a->priority > b->priority;
    return a->id < b->id;
}

static void wqueue_unlink(WaitQueue* q, WaitNode* prev, WaitNode* node)
{
    if (prev == NULL) q->head = node->next;
    else              prev->next = node->next;

    if (q->tail == node) q->tail = prev;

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
        WaitNode* next = cur->next;
        free(cur);
        cur = next;
    }
    q->head = q->tail = NULL;
    q->count = 0;
}

bool wqueue_enqueue(WaitQueue* q, Reservation res)
{
    if (q == NULL) return false;

    WaitNode* node = (WaitNode*)malloc(sizeof(WaitNode));
    if (node == NULL) return false;
    node->res = res;
    node->next = NULL;

    /* Kuyruk bossa veya yeni eleman en sona dusuyorsa dogrudan tail'e ekle */
    if (q->tail == NULL || wqueue_before(&q->tail->res, &res)) {
        if (q->tail == NULL) q->head = node;
        else                 q->tail->next = node;
        q->tail = node;
        q->count++;
        return true;
    }

    /* Oncelik sirasina gore uygun konumu bul */
    WaitNode* prev = NULL;
    WaitNode* cur  = q->head;
    while (cur != NULL && wqueue_before(&cur->res, &res)) {
        prev = cur;
        cur  = cur->next;
    }

    node->next = cur;
    if (prev == NULL) q->head = node;
    else              prev->next = node;

    q->count++;
    return true;
}

bool wqueue_dequeue(WaitQueue* q, Reservation* out_res)
{
    if (q == NULL || q->head == NULL) return false;
    if (out_res != NULL) *out_res = q->head->res;
    wqueue_unlink(q, NULL, q->head);
    return true;
}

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

int wqueue_drop_expired(WaitQueue* q, int current_min, Reservation* out_dropped, int max_out)
{
    if (q == NULL) return 0;
    int dropped = 0;
    WaitNode* prev = NULL;
    WaitNode* cur  = q->head;

    while (cur != NULL) {
        WaitNode* next = cur->next;
        if (cur->res.start_min < current_min) {
            if (out_dropped != NULL && dropped < max_out)
                out_dropped[dropped] = cur->res;
            dropped++;
            wqueue_unlink(q, prev, cur);
        } else {
            prev = cur;
        }
        cur = next;
    }
    return dropped;
}

/* --- 3. Stack (Undo / Redo) --- */

bool stack_init(ActionStack* stack, int capacity)
{
    if (stack == NULL) return false;
    if (capacity < 1) capacity = 8;
    stack->items = (HistoryAction*)malloc(sizeof(HistoryAction) * (size_t)capacity);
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

bool stack_push(ActionStack* stack, HistoryAction action)
{
    if (stack == NULL || stack->items == NULL) return false;
    if (stack->top + 1 == stack->capacity) {
        if (stack->capacity > INT_MAX / 2) return false;
        int new_cap = stack->capacity * 2;
        HistoryAction* bigger = (HistoryAction*)realloc(stack->items, sizeof(HistoryAction) * (size_t)new_cap);
        if (bigger == NULL) return false;
        stack->items = bigger;
        stack->capacity = new_cap;
    }
    stack->top++;
    stack->items[stack->top] = action;
    return true;
}

bool stack_pop(ActionStack* stack, HistoryAction* out_action)
{
    if (stack == NULL || stack->top < 0) return false;
    if (out_action != NULL) *out_action = stack->items[stack->top];
    stack->top--;
    return true;
}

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

void stack_clear(ActionStack* stack)
{
    if (stack != NULL) stack->top = -1;
}

/* --- 4. Salon Grafi ve Dijkstra --- */

bool graph_init(RoomGraph* g, int room_count)
{
    if (g == NULL || room_count < 1 || room_count > MAX_ROOMS) return false;
    g->room_count = room_count;
    for (int a = 0; a < MAX_ROOMS; a++)
        for (int b = 0; b < MAX_ROOMS; b++)
            g->adj_weight[a][b] = 0;
    return true;
}

bool graph_add_edge(RoomGraph* g, int room_a, int room_b, int weight)
{
    if (g == NULL) return false;
    if (room_a < 0 || room_a >= g->room_count) return false;
    if (room_b < 0 || room_b >= g->room_count) return false;
    if (room_a == room_b) return false;
    if (weight <= 0 || weight >= GRAPH_INF) return false;

    g->adj_weight[room_a][room_b] = weight;
    g->adj_weight[room_b][room_a] = weight;
    return true;
}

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

    for (int v = 0; v < MAX_ROOMS; v++) {
        out_dist[v] = GRAPH_INF;
        out_prev[v] = -1;
        visited[v]  = false;
    }
    out_dist[source_room] = 0;

    for (int count = 0; count < g->room_count; count++) {
        int u = graph_min_distance(out_dist, visited, g->room_count);
        if (u == -1) break;
        visited[u] = true;

        for (int v = 0; v < g->room_count; v++) {
            int w = g->adj_weight[u][v];
            if (w > 0 && !visited[v]) {
                long long new_dist = (long long)out_dist[u] + w;
                if (new_dist < out_dist[v]) {
                    out_dist[v] = (int)new_dist;
                    out_prev[v] = u;
                }
            }
        }
    }
    return true;
}

int graph_reconstruct_path(const int prev[MAX_ROOMS], int source_room, int target_room,
                           int* out_path, int max_steps)
{
    if (prev == NULL || out_path == NULL || max_steps < 1) return 0;
    if (source_room < 0 || source_room >= MAX_ROOMS) return 0;
    if (target_room < 0 || target_room >= MAX_ROOMS) return 0;

    int reversed[MAX_ROOMS];
    int len = 0;
    int cur = target_room;

    while (len < MAX_ROOMS) {
        if (cur < 0 || cur >= MAX_ROOMS) return 0;
        reversed[len++] = cur;
        if (cur == source_room) break;
        cur = prev[cur];
    }

    if (reversed[len - 1] != source_room) return 0;
    if (len > max_steps) return 0;

    for (int i = 0; i < len; i++)
        out_path[i] = reversed[len - 1 - i];
    return len;
}

/* --- Birim Testleri (-DTEST_KISI2 ile derlenir) --- */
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

static void test_heap(void)
{
    printf("\n--- Min-Heap Testi ---\n");
    MinHeap h;
    CHECK(heap_init(&h, 2), "heap_init");

    heap_push(&h, make_res(1, 0, 600, 700, 0));
    heap_push(&h, make_res(2, 0, 540, 600, 0));
    heap_push(&h, make_res(3, 1, 600, 650, 0));
    heap_push(&h, make_res(4, 2, 480, 570, 0));
    heap_push(&h, make_res(5, 3, 660, 720, 0));
    CHECK(h.size == 5 && h.capacity >= 5, "5 ekleme ve kapasite buyumesi");

    Reservation r;
    heap_peek(&h, &r);
    CHECK(r.id == 4, "peek en erken biteni verir (id 4)");

    CHECK(heap_remove_by_id(&h, 3), "aradan silme (id 3)");
    CHECK(!heap_remove_by_id(&h, 99), "olmayan id silme false doner");

    int expected[] = {4, 2, 1, 5};
    bool order_ok = true;
    for (int i = 0; i < 4; i++) {
        heap_pop(&h, &r);
        if (r.id != expected[i]) order_ok = false;
    }
    CHECK(order_ok, "pop sirasi dogru: 4, 2, 1, 5");
    CHECK(!heap_pop(&h, &r), "bos heap pop false doner");
    heap_destroy(&h);
}

static void test_queue(void)
{
    printf("\n--- Bekleme Kuyrugu Testi ---\n");
    WaitQueue q;
    wqueue_init(&q);
    wqueue_enqueue(&q, make_res(10, 2, 600, 660, 0));
    wqueue_enqueue(&q, make_res(11, 2, 630, 690, 2));
    wqueue_enqueue(&q, make_res(12, 1, 540, 600, 2));
    wqueue_enqueue(&q, make_res(13, 2, 700, 760, 1));
    CHECK(q.count == 4 && q.head->res.id == 11 && q.tail->res.id == 10,
          "oncelik sirasi dogru");

    Reservation r;
    CHECK(wqueue_pop_fitting(&q, 2, 600, 700, &r) && r.id == 11,
          "pop_fitting uygun talebi buldu (id 11)");
    CHECK(!wqueue_pop_fitting(&q, 3, 0, 1440, &r), "eslesmeyen salon false doner");

    wqueue_enqueue(&q, make_res(11, 2, 630, 690, 2));
    CHECK(q.head->res.id == 11, "geri eklenen talep eski sirasina dondu");
    wqueue_remove_by_id(&q, 11);

    CHECK(wqueue_remove_by_id(&q, 10) && q.tail->res.id == 13,
          "sondan silme sonrasi tail guncellendi");

    int dropped = wqueue_drop_expired(&q, 600, &r, 1);
    CHECK(dropped == 1 && r.id == 12 && q.count == 1, "suresi gecen talep cikarildi");

    CHECK(wqueue_dequeue(&q, &r) && r.id == 13 && q.head == NULL && q.tail == NULL,
          "son eleman cikinca kuyruk bosaldi");
    wqueue_destroy(&q);
}

static void test_stack(void)
{
    printf("\n--- Stack Testi ---\n");
    ActionStack s;
    CHECK(stack_init(&s, 1), "stack_init");
    CHECK(stack_is_empty(&s), "baslangicta bos");

    HistoryAction a = {0};
    for (int i = 1; i <= 3; i++) {
        a.type = ACTION_CREATE;
        a.after_state = make_res(i, 0, 0, 10, 0);
        a.group_id = (i == 3) ? 2 : 1;
        stack_push(&s, a);
    }
    CHECK(s.top == 2 && s.capacity >= 3, "3 push ve kapasite buyumesi");

    HistoryAction t;
    stack_peek(&s, &t);
    CHECK(t.after_state.id == 3 && t.group_id == 2, "peek son elemani verir");
    stack_pop(&s, &t);
    stack_pop(&s, &t);
    CHECK(t.after_state.id == 2, "ikinci pop id 2");
    stack_clear(&s);
    CHECK(stack_is_empty(&s) && !stack_pop(&s, &t), "clear sonrasi yigin bos");
    stack_destroy(&s);
}

static void test_dijkstra(void)
{
    printf("\n--- Dijkstra Testi ---\n");
    RoomGraph g;
    CHECK(graph_init(&g, 5), "graph_init (5 salon)");
    CHECK(!graph_init(&g, MAX_ROOMS + 1), "fazla salon sayisi reddedilir");
    graph_init(&g, 5);
    graph_add_edge(&g, 0, 1, 40);
    graph_add_edge(&g, 1, 2, 10);
    graph_add_edge(&g, 0, 2, 100);
    graph_add_edge(&g, 0, 3, 25);

    int dist[MAX_ROOMS], prev[MAX_ROOMS];
    CHECK(graph_dijkstra(&g, 0, dist, prev), "dijkstra calisti");
    CHECK(dist[0] == 0 && dist[1] == 40 && dist[2] == 50 && dist[3] == 25,
          "en kisa mesafeler dogru hesaplandi");
    CHECK(dist[4] == GRAPH_INF && prev[4] == -1, "baglantisiz salon INF");

    int path[MAX_ROOMS];
    int n = graph_reconstruct_path(prev, 0, 2, path, MAX_ROOMS);
    CHECK(n == 3 && path[0] == 0 && path[1] == 1 && path[2] == 2,
          "yol 0 -> 1 -> 2 olarak kuruldu");
    CHECK(graph_reconstruct_path(prev, 0, 4, path, MAX_ROOMS) == 0,
          "ulasilamayan salon icin yol uzunlugu 0");
}

int main(void)
{
    printf("=== Kisi 2 Modul Testleri ===\n");
    test_heap();
    test_queue();
    test_stack();
    test_dijkstra();

    printf("\nToplam: %d basarili, %d hatali\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
#endif /* TEST_KISI2 */
