#include "kisi1_sozlesme.h"
#include <stdlib.h>

/* =========================================================================
 * YARDIMCI FONKSIYONLAR
 * ========================================================================= */

static int max_int(int a, int b) {
    return (a > b) ? a : b;
}

/* =========================================================================
 * 1. INTERVAL TREE (Duz BST, anahtar: start_min, esitlikte id)
 *    En kotu durum: O(n) (sirali eklemede); ortalama: O(log n)
 * ========================================================================= */

struct IntervalNode {
    Reservation res;
    int max_end;
    struct IntervalNode* left;
    struct IntervalNode* right;
};

static int itree_cmp_key(int a_start, int a_id, int b_start, int b_id) {
    if (a_start != b_start) {
        return (a_start < b_start) ? -1 : 1;
    }
    if (a_id != b_id) {
        return (a_id < b_id) ? -1 : 1;
    }
    return 0;
}

static void itree_update_max_end(IntervalNode* node) {
    if (node == NULL) {
        return;
    }
    int m = node->res.end_min;
    if (node->left != NULL && node->left->max_end > m) {
        m = node->left->max_end;
    }
    if (node->right != NULL && node->right->max_end > m) {
        m = node->right->max_end;
    }
    node->max_end = m;
}

static void itree_destroy_rec(IntervalNode* node) {
    if (node == NULL) {
        return;
    }
    itree_destroy_rec(node->left);
    itree_destroy_rec(node->right);
    free(node);
}

void itree_init(IntervalTree* tree) {
    if (tree == NULL) {
        return;
    }
    tree->root = NULL;
    tree->size = 0;
}

void itree_destroy(IntervalTree* tree) {
    if (tree == NULL) {
        return;
    }
    itree_destroy_rec(tree->root);
    tree->root = NULL;
    tree->size = 0;
}

static IntervalNode* itree_insert_rec(IntervalNode* node, Reservation res, bool* inserted) {
    if (node == NULL) {
        IntervalNode* n = (IntervalNode*)malloc(sizeof(IntervalNode));
        if (n == NULL) {
            *inserted = false;
            return NULL;
        }
        n->res = res;
        n->max_end = res.end_min;
        n->left = NULL;
        n->right = NULL;
        *inserted = true;
        return n;
    }

    int cmp = itree_cmp_key(res.start_min, res.id, node->res.start_min, node->res.id);
    if (cmp < 0) {
        node->left = itree_insert_rec(node->left, res, inserted);
    } else if (cmp > 0) {
        node->right = itree_insert_rec(node->right, res, inserted);
    } else {
        /* Ayni (start_min, id) zaten mevcut */
        *inserted = false;
        return node;
    }

    itree_update_max_end(node);
    return node;
}

bool itree_insert(IntervalTree* tree, Reservation res) {
    if (tree == NULL) {
        return false;
    }
    bool inserted = false;
    tree->root = itree_insert_rec(tree->root, res, &inserted);
    if (inserted) {
        tree->size++;
    }
    return inserted;
}

static IntervalNode* itree_find_min(IntervalNode* node) {
    IntervalNode* curr = node;
    while (curr != NULL && curr->left != NULL) {
        curr = curr->left;
    }
    return curr;
}

static IntervalNode* itree_remove_rec(IntervalNode* node, int res_id, int start_min, bool* removed) {
    if (node == NULL) {
        return NULL;
    }

    int cmp = itree_cmp_key(start_min, res_id, node->res.start_min, node->res.id);
    if (cmp < 0) {
        node->left = itree_remove_rec(node->left, res_id, start_min, removed);
    } else if (cmp > 0) {
        node->right = itree_remove_rec(node->right, res_id, start_min, removed);
    } else {
        /* Silinecek dugum bulundu */
        if (node->left == NULL) {
            IntervalNode* right_child = node->right;
            free(node);
            *removed = true;
            return right_child;
        } else if (node->right == NULL) {
            IntervalNode* left_child = node->left;
            free(node);
            *removed = true;
            return left_child;
        } else {
            IntervalNode* succ = itree_find_min(node->right);
            node->res = succ->res;
            node->right = itree_remove_rec(node->right, succ->res.id, succ->res.start_min, removed);
        }
    }

    itree_update_max_end(node);
    return node;
}

bool itree_remove(IntervalTree* tree, int res_id, int start_min) {
    if (tree == NULL) {
        return false;
    }
    bool removed = false;
    tree->root = itree_remove_rec(tree->root, res_id, start_min, &removed);
    if (removed) {
        tree->size--;
    }
    return removed;
}

static bool itree_has_conflict_rec(const IntervalNode* node, int room_id, int start_min, int end_min) {
    if (node == NULL || node->max_end <= start_min) {
        return false;
    }

    if (node->res.room_id == room_id &&
        intervals_overlap(node->res.start_min, node->res.end_min, start_min, end_min)) {
        return true;
    }

    if (node->left != NULL && node->left->max_end > start_min) {
        if (itree_has_conflict_rec(node->left, room_id, start_min, end_min)) {
            return true;
        }
    }

    if (node->right != NULL && node->res.start_min < end_min) {
        if (itree_has_conflict_rec(node->right, room_id, start_min, end_min)) {
            return true;
        }
    }

    return false;
}

bool itree_has_conflict(const IntervalTree* tree, int room_id, int start_min, int end_min) {
    if (tree == NULL || !interval_is_valid(start_min, end_min)) {
        return false;
    }
    return itree_has_conflict_rec(tree->root, room_id, start_min, end_min);
}

static void itree_find_conflicts_rec(const IntervalNode* node, int room_id,
                                     int start_min, int end_min,
                                     int* out_ids, int max_out, int* found) {
    if (node == NULL || *found >= max_out || node->max_end <= start_min) {
        return;
    }

    if (node->left != NULL && node->left->max_end > start_min) {
        itree_find_conflicts_rec(node->left, room_id, start_min, end_min, out_ids, max_out, found);
    }

    if (*found < max_out &&
        node->res.room_id == room_id &&
        intervals_overlap(node->res.start_min, node->res.end_min, start_min, end_min)) {
        out_ids[*found] = node->res.id;
        (*found)++;
    }

    if (*found < max_out && node->right != NULL && node->res.start_min < end_min) {
        itree_find_conflicts_rec(node->right, room_id, start_min, end_min, out_ids, max_out, found);
    }
}

int itree_find_conflicts(const IntervalTree* tree, int room_id, int start_min, int end_min,
                         int* out_ids, int max_out) {
    if (tree == NULL || out_ids == NULL || max_out <= 0 || !interval_is_valid(start_min, end_min)) {
        return 0;
    }
    int found = 0;
    itree_find_conflicts_rec(tree->root, room_id, start_min, end_min, out_ids, max_out, &found);
    return found;
}

/* =========================================================================
 * 2. AVL AGACI (ID Bazli - Sistemin GERCEK Kayit Deposu)
 *    Ekleme / Arama / Silme: Garanti O(log n)
 * ========================================================================= */

struct AVLNode {
    Reservation res;
    int height;
    struct AVLNode* left;
    struct AVLNode* right;
};

static int avl_height(const AVLNode* node) {
    return (node != NULL) ? node->height : 0;
}

static void avl_update_height(AVLNode* node) {
    if (node != NULL) {
        node->height = 1 + max_int(avl_height(node->left), avl_height(node->right));
    }
}

static int avl_balance_factor(const AVLNode* node) {
    if (node == NULL) {
        return 0;
    }
    return avl_height(node->left) - avl_height(node->right);
}

static AVLNode* avl_rotate_right(AVLNode* y) {
    AVLNode* x = y->left;
    AVLNode* t2 = x->right;

    x->right = y;
    y->left = t2;

    avl_update_height(y);
    avl_update_height(x);
    return x;
}

static AVLNode* avl_rotate_left(AVLNode* x) {
    AVLNode* y = x->right;
    AVLNode* t2 = y->left;

    y->left = x;
    x->right = t2;

    avl_update_height(x);
    avl_update_height(y);
    return y;
}

static AVLNode* avl_rebalance(AVLNode* node) {
    avl_update_height(node);
    int bf = avl_balance_factor(node);

    /* Sol agirlikli (LL veya LR) */
    if (bf > 1) {
        if (avl_balance_factor(node->left) < 0) {
            node->left = avl_rotate_left(node->left);
        }
        return avl_rotate_right(node);
    }

    /* Sag agirlikli (RR veya RL) */
    if (bf < -1) {
        if (avl_balance_factor(node->right) > 0) {
            node->right = avl_rotate_right(node->right);
        }
        return avl_rotate_left(node);
    }

    return node;
}

static void avl_destroy_rec(AVLNode* node) {
    if (node == NULL) {
        return;
    }
    avl_destroy_rec(node->left);
    avl_destroy_rec(node->right);
    free(node);
}

void avl_init(AVLTree* tree) {
    if (tree == NULL) {
        return;
    }
    tree->root = NULL;
    tree->count = 0;
}

void avl_destroy(AVLTree* tree) {
    if (tree == NULL) {
        return;
    }
    avl_destroy_rec(tree->root);
    tree->root = NULL;
    tree->count = 0;
}

static AVLNode* avl_insert_rec(AVLNode* node, Reservation res, bool* inserted) {
    if (node == NULL) {
        AVLNode* n = (AVLNode*)malloc(sizeof(AVLNode));
        if (n == NULL) {
            *inserted = false;
            return NULL;
        }
        n->res = res;
        n->height = 1;
        n->left = NULL;
        n->right = NULL;
        *inserted = true;
        return n;
    }

    if (res.id < node->res.id) {
        node->left = avl_insert_rec(node->left, res, inserted);
    } else if (res.id > node->res.id) {
        node->right = avl_insert_rec(node->right, res, inserted);
    } else {
        /* Ayni id zaten var */
        *inserted = false;
        return node;
    }

    return avl_rebalance(node);
}

bool avl_insert(AVLTree* tree, Reservation res) {
    if (tree == NULL) {
        return false;
    }
    bool inserted = false;
    tree->root = avl_insert_rec(tree->root, res, &inserted);
    if (inserted) {
        tree->count++;
    }
    return inserted;
}

Reservation* avl_find(AVLTree* tree, int res_id) {
    if (tree == NULL) {
        return NULL;
    }
    AVLNode* curr = tree->root;
    while (curr != NULL) {
        if (res_id < curr->res.id) {
            curr = curr->left;
        } else if (res_id > curr->res.id) {
            curr = curr->right;
        } else {
            return &(curr->res);
        }
    }
    return NULL;
}

bool avl_search_by_id(const AVLTree* tree, int res_id, Reservation* out_res) {
    if (tree == NULL) {
        return false;
    }
    const AVLNode* curr = tree->root;
    while (curr != NULL) {
        if (res_id < curr->res.id) {
            curr = curr->left;
        } else if (res_id > curr->res.id) {
            curr = curr->right;
        } else {
            if (out_res != NULL) {
                *out_res = curr->res;
            }
            return true;
        }
    }
    return false;
}

static AVLNode* avl_find_min(AVLNode* node) {
    AVLNode* curr = node;
    while (curr != NULL && curr->left != NULL) {
        curr = curr->left;
    }
    return curr;
}

static AVLNode* avl_delete_rec(AVLNode* node, int res_id, bool* deleted) {
    if (node == NULL) {
        return NULL;
    }

    if (res_id < node->res.id) {
        node->left = avl_delete_rec(node->left, res_id, deleted);
    } else if (res_id > node->res.id) {
        node->right = avl_delete_rec(node->right, res_id, deleted);
    } else {
        if (node->left == NULL || node->right == NULL) {
            AVLNode* child = (node->left != NULL) ? node->left : node->right;
            free(node);
            *deleted = true;
            return child;
        } else {
            AVLNode* succ = avl_find_min(node->right);
            node->res = succ->res;
            node->right = avl_delete_rec(node->right, succ->res.id, deleted);
        }
    }

    return avl_rebalance(node);
}

bool avl_delete_by_id(AVLTree* tree, int res_id) {
    if (tree == NULL) {
        return false;
    }
    bool deleted = false;
    tree->root = avl_delete_rec(tree->root, res_id, &deleted);
    if (deleted) {
        tree->count--;
    }
    return deleted;
}

static void avl_inorder_rec(const AVLNode* node, Reservation* out_array, int max_items, int* idx) {
    if (node == NULL || *idx >= max_items) {
        return;
    }
    avl_inorder_rec(node->left, out_array, max_items, idx);
    if (*idx < max_items) {
        out_array[*idx] = node->res;
        (*idx)++;
    }
    avl_inorder_rec(node->right, out_array, max_items, idx);
}

int avl_export_inorder(const AVLTree* tree, Reservation* out_array, int max_items) {
    if (tree == NULL || out_array == NULL || max_items <= 0) {
        return 0;
    }
    int idx = 0;
    avl_inorder_rec(tree->root, out_array, max_items, &idx);
    return idx;
}

/* =========================================================================
 * 3. SIRALAMA (MERGESORT & QUICKSORT) + BINARY SEARCH
 * ========================================================================= */

static void mergesort_merge(Reservation* arr, Reservation* tmp, int left, int mid, int right) {
    int i = left;
    int j = mid + 1;
    int k = left;

    while (i <= mid && j <= right) {
        /* <= kullanilarak kararli (stable) siralama korunur */
        if (arr[i].start_min <= arr[j].start_min) {
            tmp[k++] = arr[i++];
        } else {
            tmp[k++] = arr[j++];
        }
    }
    while (i <= mid) {
        tmp[k++] = arr[i++];
    }
    while (j <= right) {
        tmp[k++] = arr[j++];
    }
    for (i = left; i <= right; i++) {
        arr[i] = tmp[i];
    }
}

static void mergesort_rec(Reservation* arr, Reservation* tmp, int left, int right) {
    if (left >= right) {
        return;
    }
    int mid = left + (right - left) / 2;
    mergesort_rec(arr, tmp, left, mid);
    mergesort_rec(arr, tmp, mid + 1, right);
    mergesort_merge(arr, tmp, left, mid, right);
}

void sort_reservations_mergesort_by_start(Reservation* arr, int count) {
    if (arr == NULL || count <= 1) {
        return;
    }
    Reservation* tmp = (Reservation*)malloc((size_t)count * sizeof(Reservation));
    if (tmp == NULL) {
        return;
    }
    mergesort_rec(arr, tmp, 0, count - 1);
    free(tmp);
}

static int quicksort_partition(Reservation* arr, int low, int high) {
    /* Sirali dizilerde O(n^2) olusmamasi icin orta eleman pivot secilir */
    int mid = low + (high - low) / 2;
    Reservation swap_tmp = arr[mid];
    arr[mid] = arr[high];
    arr[high] = swap_tmp;

    int pivot_id = arr[high].id;
    int i = low - 1;
    for (int j = low; j < high; j++) {
        if (arr[j].id <= pivot_id) {
            i++;
            swap_tmp = arr[i];
            arr[i] = arr[j];
            arr[j] = swap_tmp;
        }
    }
    swap_tmp = arr[i + 1];
    arr[i + 1] = arr[high];
    arr[high] = swap_tmp;
    return i + 1;
}

static void quicksort_rec(Reservation* arr, int low, int high) {
    if (low < high) {
        int p = quicksort_partition(arr, low, high);
        quicksort_rec(arr, low, p - 1);
        quicksort_rec(arr, p + 1, high);
    }
}

void sort_reservations_quicksort_by_id(Reservation* arr, int count) {
    if (arr == NULL || count <= 1) {
        return;
    }
    quicksort_rec(arr, 0, count - 1);
}

int bsearch_reservation_by_id(const Reservation* sorted_arr, int count, int target_id) {
    if (sorted_arr == NULL || count <= 0) {
        return -1;
    }
    int low = 0;
    int high = count - 1;
    while (low <= high) {
        int mid = low + (high - low) / 2;
        if (sorted_arr[mid].id == target_id) {
            return mid;
        } else if (sorted_arr[mid].id < target_id) {
            low = mid + 1;
        } else {
            high = mid - 1;
        }
    }
    return -1;
}

/* =========================================================================
 * BAGIMSIZ BIRIM TESTI (-DTEST_KISI1 ile derlenir)
 * ========================================================================= */
#ifdef TEST_KISI1
#include <assert.h>
#include <stdio.h>

static Reservation make_res(int id, int room, int start, int end) {
    Reservation r;
    r.id = id;
    r.room_id = room;
    r.user_id = 100 + id;
    r.start_min = start;
    r.end_min = end;
    r.priority = 1;
    r.status = STATUS_ACTIVE;
    return r;
}

int main(void) {
    /* 1. AVL Testi: 1..100 sirali ekleme -> yukseklik <= 8 olmali */
    AVLTree avl;
    avl_init(&avl);
    for (int i = 1; i <= 100; i++) {
        assert(avl_insert(&avl, make_res(i, i % 4, 540, 600)) == true);
    }
    assert(avl.count == 100);
    assert(avl_insert(&avl, make_res(50, 0, 600, 660)) == false); /* duplicate */
    assert(avl_height(avl.root) <= 8);

    /* avl_find ile yerinde status guncelleme */
    Reservation* ptr = avl_find(&avl, 42);
    assert(ptr != NULL);
    ptr->status = STATUS_CANCELLED;

    Reservation copy;
    assert(avl_search_by_id(&avl, 42, &copy) == true);
    assert(copy.status == STATUS_CANCELLED);

    /* Silme ve inorder kontrolu */
    assert(avl_delete_by_id(&avl, 42) == true);
    assert(avl_delete_by_id(&avl, 42) == false);
    assert(avl.count == 99);

    Reservation exported[100];
    int n_exp = avl_export_inorder(&avl, exported, 100);
    assert(n_exp == 99);
    for (int i = 1; i < n_exp; i++) {
        assert(exported[i - 1].id < exported[i].id);
    }
    avl_destroy(&avl);

    /* 2. Interval Tree Testi */
    IntervalTree it;
    itree_init(&it);
    assert(itree_insert(&it, make_res(1, 0, 540, 600)) == true);
    assert(itree_insert(&it, make_res(2, 0, 570, 630)) == true);
    assert(itree_insert(&it, make_res(3, 0, 600, 660)) == true);
    assert(itree_insert(&it, make_res(4, 1, 540, 660)) == true); /* farkli salon */

    /* [590, 610) salon 0 -> 1, 2, 3 ile cakisir */
    int conflicts[10];
    int c_cnt = itree_find_conflicts(&it, 0, 590, 610, conflicts, 10);
    assert(c_cnt == 3);

    /* [600, 660) salon 0 -> 1 ile cakismaz (yari acik), 2 ve 3 ile cakisir */
    assert(itree_has_conflict(&it, 0, 500, 540) == false);
    assert(itree_has_conflict(&it, 0, 660, 700) == false);
    assert(itree_has_conflict(&it, 2, 540, 660) == false); /* bos salon */

    /* Silme ve max_end guncelleme kontrolu */
    assert(itree_remove(&it, 2, 570) == true);
    assert(itree_remove(&it, 3, 600) == true);
    assert(itree_has_conflict(&it, 0, 600, 660) == false);
    assert(itree_has_conflict(&it, 0, 550, 560) == true);
    itree_destroy(&it);

    /* 3. MergeSort (kararli), QuickSort ve Binary Search Testi */
    Reservation arr[5] = {
        make_res(30, 0, 600, 660),
        make_res(10, 0, 540, 600),
        make_res(50, 0, 540, 580),
        make_res(20, 0, 700, 760),
        make_res(40, 0, 600, 630)
    };
    sort_reservations_mergesort_by_start(arr, 5);
    assert(arr[0].id == 10 && arr[1].id == 50); /* kararli: 10, 50'den once */
    assert(arr[2].id == 30 && arr[3].id == 40); /* kararli: 30, 40'tan once */
    assert(arr[4].id == 20);

    sort_reservations_quicksort_by_id(arr, 5);
    for (int i = 1; i < 5; i++) {
        assert(arr[i - 1].id < arr[i].id);
    }
    assert(bsearch_reservation_by_id(arr, 5, 30) == 2);
    assert(bsearch_reservation_by_id(arr, 5, 999) == -1);

    printf("TUM KISI 1 BIRIM TESTLERI BASARIYLA GECTI!\n");
    return 0;
}
#endif /* TEST_KISI1 */