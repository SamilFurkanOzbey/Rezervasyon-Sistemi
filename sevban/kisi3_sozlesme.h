#ifndef KISI3_SOZLESME_H
#define KISI3_SOZLESME_H

#include "common.h"
#include "kisi1_sozlesme.h"
#include "kisi2_sozlesme.h"

/*
 * KISI 3 SOZLESMESI:
 * - Orkestrasyon (IntervalTree + AVLTree + MinHeap + WaitQueue + Undo/Redo + RoomGraph)
 * - Cakisma cozum onerisi ve otomatik yeniden planlama
 * - CSV / JSON Girdi-Cikti ve CLI Arayuzu
 *
 * Sorumlu Dosyalar: booking_engine.c, main.c
 */

typedef enum {
    BOOKING_APPROVED = 0,
    BOOKING_WAITLISTED,
    BOOKING_REJECTED      /* gecersiz salon / gecersiz zaman araligi / bellek hatasi */
} BookingOutcome;

typedef struct {
    int room_id;
    int start_min;
    int end_min;
    int travel_cost; /* Dijkstra ile hesaplanan alternatif salon uzaklik maliyeti
                        (ayni salonda farkli saat onerisi icin 0) */
} TimeSuggestion;

typedef struct {
    IntervalTree itree;
    AVLTree avl_index;      /* GERCEK kayit deposu (KURAL 4) */
    MinHeap active_heap;
    WaitQueue waitlist;
    ActionStack undo_stack;
    ActionStack redo_stack;
    RoomGraph room_graph;
    int room_count;         /* [YENI] */
    int current_min;        /* [YENI] simule edilen su anki zaman */
    int next_reservation_id;
    int next_group_id;      /* [YENI] undo/redo gruplamasi icin */
} BookingSystem;

/* [GUNCELLEME] void -> bool: heap_init / stack_init / graph_init basarisiz olabilir. */
bool system_init(BookingSystem* sys, int room_count);
void system_destroy(BookingSystem* sys);

/* Rezervasyon talebi alir; cakisma varsa bekleme kuyruguna ekler ve alternatif oneriler uretir.
 * Oneriler: (1) ayni salonda en yakin bos saat, (2) ayni saatte Dijkstra'ya gore en yakin bos salon. */
BookingOutcome system_request_booking(BookingSystem* sys,
                                      int room_id, int user_id,
                                      int start_min, int end_min, int priority,
                                      int* out_res_id,
                                      TimeSuggestion* out_suggestions,
                                      int max_suggestions, int* out_suggestion_count);

/* Rezervasyonu iptal eder; bosalan [start_min, end_min) icin bekleme kuyrugundan
 * wqueue_pop_fitting ile otomatik yerlestirme dener. Iptal ve yerlestirme ayni group_id ile
 * undo yiginina yazilir. */
bool system_cancel_reservation(BookingSystem* sys, int res_id,
                               Reservation* out_auto_scheduled, bool* out_had_auto);

/* [GUNCELLEME] Simule zamani ilerletir:
 *  - heap'te end_min <= current_min olanlari STATUS_COMPLETED yapar, itree ve heap'ten cikarir;
 *  - baslangici gecmis bekleme taleplerini wqueue_drop_expired ile kuyruktan atar.
 * NOT: Biten rezervasyonun araligi gecmiste kaldigi icin oraya otomatik yerlestirme YAPILMAZ.
 * Tamamlanan rezervasyon sayisini dondurur; atilan bekleme talebi sayisini out_dropped_count'a yazar. */
int  system_advance_time(BookingSystem* sys, int current_min, int* out_dropped_count);

/* Undo / Redo: yigin tepesindeki AYNI group_id'li tum kayitlari birlikte isler.
 * Yeni bir kullanici islemi (rezervasyon/iptal) redo yiginini temizler. */
bool system_undo(BookingSystem* sys);
bool system_redo(BookingSystem* sys);

/* CSV ve JSON Girdi / Cikti */
/* [YENI] Salon grafini yukler. Bicim: ilk satir "room_count", sonraki satirlar "room_a,room_b,weight". */
bool io_load_rooms_csv(BookingSystem* sys, const char* filepath);
/* Hatali satirlari atlar (uyari basar), yuklenen kayit sayisini dondurur; dosya acilamazsa -1. */
int  io_load_reservations_csv(BookingSystem* sys, const char* filepath);
bool io_save_reservations_csv(const BookingSystem* sys, const char* filepath);
bool io_save_reservations_json(const BookingSystem* sys, const char* filepath);

#endif /* KISI3_SOZLESME_H */
