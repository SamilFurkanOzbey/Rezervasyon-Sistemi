/*
 * kisi1_stub.c
 * Kisi 1'in gercek modulu gelene kadar test amacli gecici dosya.
 */

#include <stdlib.h>
#include "kisi1_sozlesme.h"

struct IntervalNode {
    Reservation res;
    struct IntervalNode* next;
};

void itree_init(IntervalTree* tree) {
    tree->root = NULL;
    tree->size = 0;
}

void itree_destroy(IntervalTree* tree) {
    IntervalNode* curr = tree->root;
    while (curr != NULL) {
        IntervalNode* sil = curr;
        curr = curr->next;
        free(sil);
    }
    tree->root = NULL;
    tree->size = 0;
}

bool itree_has_conflict(const IntervalTree* tree, int room_id, int start_min, int end_min) {
    const IntervalNode* curr = tree->root;
    while (curr != NULL) {
        if (curr->res.room_id == room_id &&
            intervals_overlap(curr->res.start_min, curr->res.end_min, start_min, end_min)) {
            return true;
        }
        curr = curr->next;
    }
    return false;
}

int itree_find_conflicts(const IntervalTree* tree, int room_id, int start_min, int end_min,
                         int* out_ids, int max_out) {
    int bulunan = 0;
    const IntervalNode* curr = tree->root;
    while (curr != NULL && bulunan < max_out) {
        if (curr->res.room_id == room_id &&
            intervals_overlap(curr->res.start_min, curr->res.end_min, start_min, end_min)) {
            out_ids[bulunan++] = curr->res.id;
        }
        curr = curr->next;
    }
    return bulunan;
}

bool itree_insert(IntervalTree* tree, Reservation res) {
    IntervalNode* yeni = (IntervalNode*)malloc(sizeof(IntervalNode));
    if (yeni == NULL) return false;
    yeni->res = res;
    yeni->next = tree->root;
    tree->root = yeni;
    tree->size++;
    return true;
}

bool itree_remove(IntervalTree* tree, int res_id, int start_min) {
    IntervalNode* prev = NULL;
    IntervalNode* curr = tree->root;
    while (curr != NULL) {
        if (curr->res.id == res_id && curr->res.start_min == start_min) {
            if (prev == NULL) tree->root = curr->next;
            else prev->next = curr->next;
            free(curr);
            tree->size--;
            return true;
        }
        prev = curr;
        curr = curr->next;
    }
    return false;
}

/* --- AVL Gecici Bagli Liste --- */

struct AVLNode {
    Reservation res;
    struct AVLNode* next;
};

void avl_init(AVLTree* tree) {
    tree->root = NULL;
    tree->count = 0;
}

void avl_destroy(AVLTree* tree) {
    AVLNode* curr = tree->root;
    while (curr != NULL) {
        AVLNode* sil = curr;
        curr = curr->next;
        free(sil);
    }
    tree->root = NULL;
    tree->count = 0;
}

bool avl_insert(AVLTree* tree, Reservation res) {
    AVLNode* prev = NULL;
    AVLNode* curr = tree->root;
    AVLNode* yeni;

    while (curr != NULL && curr->res.id < res.id) {
        prev = curr;
        curr = curr->next;
    }
    if (curr != NULL && curr->res.id == res.id) return false;

    yeni = (AVLNode*)malloc(sizeof(AVLNode));
    if (yeni == NULL) return false;
    yeni->res = res;
    yeni->next = curr;

    if (prev == NULL) tree->root = yeni;
    else prev->next = yeni;

    tree->count++;
    return true;
}

bool avl_search_by_id(const AVLTree* tree, int res_id, Reservation* out_res) {
    const AVLNode* curr = tree->root;
    while (curr != NULL) {
        if (curr->res.id == res_id) {
            if (out_res != NULL) *out_res = curr->res;
            return true;
        }
        curr = curr->next;
    }
    return false;
}

Reservation* avl_find(AVLTree* tree, int res_id) {
    AVLNode* curr = tree->root;
    while (curr != NULL) {
        if (curr->res.id == res_id) return &curr->res;
        curr = curr->next;
    }
    return NULL;
}

bool avl_delete_by_id(AVLTree* tree, int res_id) {
    AVLNode* prev = NULL;
    AVLNode* curr = tree->root;
    while (curr != NULL) {
        if (curr->res.id == res_id) {
            if (prev == NULL) tree->root = curr->next;
            else prev->next = curr->next;
            free(curr);
            tree->count--;
            return true;
        }
        prev = curr;
        curr = curr->next;
    }
    return false;
}

int avl_export_inorder(const AVLTree* tree, Reservation* out_array, int max_items) {
    int i = 0;
    const AVLNode* curr = tree->root;
    while (curr != NULL && i < max_items) {
        out_array[i++] = curr->res;
        curr = curr->next;
    }
    return i;
}

/* --- Siralama ve Binary Search --- */

void sort_reservations_mergesort_by_start(Reservation* arr, int count) {
    int i, j;
    for (i = 1; i < count; i++) {
        Reservation key = arr[i];
        j = i - 1;
        while (j >= 0 && arr[j].start_min > key.start_min) {
            arr[j + 1] = arr[j];
            j--;
        }
        arr[j + 1] = key;
    }
}

void sort_reservations_quicksort_by_id(Reservation* arr, int count) {
    int i, j;
    for (i = 1; i < count; i++) {
        Reservation key = arr[i];
        j = i - 1;
        while (j >= 0 && arr[j].id > key.id) {
            arr[j + 1] = arr[j];
            j--;
        }
        arr[j + 1] = key;
    }
}

int bsearch_reservation_by_id(const Reservation* sorted_arr, int count, int target_id) {
    int sol = 0;
    int sag = count - 1;
    while (sol <= sag) {
        int orta = sol + (sag - sol) / 2;
        if (sorted_arr[orta].id == target_id) return orta;
        if (sorted_arr[orta].id < target_id) sol = orta + 1;
        else sag = orta - 1;
    }
    return -1;
}
