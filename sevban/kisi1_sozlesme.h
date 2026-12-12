#ifndef KISI1_SOZLESME_H
#define KISI1_SOZLESME_H

#include "common.h"

/*
 * KISI 1 SOZLESMESI:
 * - Interval Tree (cakisma ve aralik sorgulari)
 * - Dengeli Arama Agaci: AVL Tree (ID'ye gore; sistemdeki GERCEK kayit deposu, bkz. KURAL 4)
 * - En az iki siralama (MergeSort & QuickSort) + Binary Search
 *
 * Sorumlu Dosya: kisi1_modul.c (veya interval_tree.c)
 */

/* --- 1. INTERVAL TREE ---
 * Anahtar: start_min (esitlikte id). Her dugumde alt agacin max_end degeri tutulur.
 * [GUNCELLEME] Agac dengesizdir (duz BST). Saat sirasiyla eklemede en kotu durum O(n);
 * raporun karmasiklik tablosunda bu acikca yazilir.
 */
typedef struct IntervalNode IntervalNode;

typedef struct {
    IntervalNode* root;
    int size;
} IntervalTree;

void itree_init(IntervalTree* tree);
void itree_destroy(IntervalTree* tree);

/* Ayni salonda [start_min, end_min) ile cakisan kayit var mi? */
bool itree_has_conflict(const IntervalTree* tree, int room_id, int start_min, int end_min);

/* Cakisan kayitlarin id'lerini out_ids'e yazar, bulunan sayiyi dondurur (en fazla max_out).
 * Zaman: O(min(n, k log n)) dengeli agacta; bu agacta en kotu O(n). */
int  itree_find_conflicts(const IntervalTree* tree, int room_id, int start_min, int end_min,
                          int* out_ids, int max_out);

bool itree_insert(IntervalTree* tree, Reservation res);

/* [GUNCELLEME] Eski: itree_remove_by_id(tree, res_id)
 * Agac start_min'e gore sirali oldugu icin start_min de verilir; once saate gore inilir,
 * sonra id eslesmesi kontrol edilir. Boylece tum agaci gezmeye gerek kalmaz. */
bool itree_remove(IntervalTree* tree, int res_id, int start_min);

/* --- 2. DENGELI ARAMA AGACI (AVL TREE - ID Bazli, GERCEK KAYIT DEPOSU) --- */
typedef struct AVLNode AVLNode;

typedef struct {
    AVLNode* root;
    int count;
} AVLTree;

void avl_init(AVLTree* tree);
void avl_destroy(AVLTree* tree);
bool avl_insert(AVLTree* tree, Reservation res);              /* ayni id varsa false */
bool avl_search_by_id(const AVLTree* tree, int res_id, Reservation* out_res); /* kopya dondurur */

/* [YENI] Kaydin agac icindeki adresini dondurur (yoksa NULL).
 * Kisi 3 status'u yerinde guncellemek icin kullanir: avl_find(t, id)->status = ...
 * UYARI: Donen isaretci, bir sonraki avl_insert / avl_delete_by_id cagrisina kadar gecerlidir.
 *        id ve start_min/end_min alanlari bu isaretci uzerinden DEGISTIRILMEZ. */
Reservation* avl_find(AVLTree* tree, int res_id);

bool avl_delete_by_id(AVLTree* tree, int res_id);
int  avl_export_inorder(const AVLTree* tree, Reservation* out_array, int max_items); /* id sirali */

/* --- 3. SIRALAMA (MERGESORT & QUICKSORT) + BINARY SEARCH --- */
void sort_reservations_mergesort_by_start(Reservation* arr, int count); /* kararli, O(n log n) */
void sort_reservations_quicksort_by_id(Reservation* arr, int count);    /* ort. O(n log n) */

/* Onceden ID'ye gore siralanmis dizide Binary Search yapar; indeks veya -1 dondurur. */
int  bsearch_reservation_by_id(const Reservation* sorted_arr, int count, int target_id);

#endif /* KISI1_SOZLESME_H */
