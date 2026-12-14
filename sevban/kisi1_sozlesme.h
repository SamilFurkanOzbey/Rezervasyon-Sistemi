#ifndef KISI1_SOZLESME_H
#define KISI1_SOZLESME_H

#include "common.h"

/*
 * Kisi 1 Modulu (kisi1_modul.c)
 * - Interval Tree (saat araligi cakisma kontrolu)
 * - AVL Tree (ID'ye gore ana kayit agaci)
 * - MergeSort, QuickSort ve Binary Search
 */

/* --- 1. Interval Tree ---
 * Baslangic saatine (esitlikte ID'ye) gore sirali BST.
 * Her dugum kendi alt agacindaki en buyuk bitis saatini (max_end) tutar.
 */
typedef struct IntervalNode IntervalNode;

typedef struct {
    IntervalNode* root;
    int size;
} IntervalTree;

void itree_init(IntervalTree* tree);
void itree_destroy(IntervalTree* tree);

/* Verilen salonda [start_min, end_min) ile cakisan kayit var mi? */
bool itree_has_conflict(const IntervalTree* tree, int room_id, int start_min, int end_min);

/* Cakisan kayitlarin ID'lerini out_ids dizisine yazar, bulunan sayiyi dondurur. */
int  itree_find_conflicts(const IntervalTree* tree, int room_id, int start_min, int end_min,
                          int* out_ids, int max_out);

bool itree_insert(IntervalTree* tree, Reservation res);
bool itree_remove(IntervalTree* tree, int res_id, int start_min);

/* --- 2. AVL Agaci (ID bazli kayit deposu) --- */
typedef struct AVLNode AVLNode;

typedef struct {
    AVLNode* root;
    int count;
} AVLTree;

void avl_init(AVLTree* tree);
void avl_destroy(AVLTree* tree);
bool avl_insert(AVLTree* tree, Reservation res);
bool avl_search_by_id(const AVLTree* tree, int res_id, Reservation* out_res);

/* Kaydin agac icindeki adresini dondurur (bulunamazsa NULL). Durum guncellemek icin kullanilir. */
Reservation* avl_find(AVLTree* tree, int res_id);

bool avl_delete_by_id(AVLTree* tree, int res_id);
int  avl_export_inorder(const AVLTree* tree, Reservation* out_array, int max_items);

/* --- 3. Siralama ve Ikili Arama --- */
void sort_reservations_mergesort_by_start(Reservation* arr, int count);
void sort_reservations_quicksort_by_id(Reservation* arr, int count);
int  bsearch_reservation_by_id(const Reservation* sorted_arr, int count, int target_id);

#endif /* KISI1_SOZLESME_H */
