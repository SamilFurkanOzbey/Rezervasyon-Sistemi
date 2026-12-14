#ifndef KISI3_SOZLESME_H
#define KISI3_SOZLESME_H

#include "common.h"
#include "kisi1_sozlesme.h"
#include "kisi2_sozlesme.h"

/*
 * Kisi 3 Modulu (booking_engine.c, main.c)
 * - Tum veri yapilarinin birlikte yonetilmesi
 * - Cakisma durumunda alternatif saat / salon onerisi ve otomatik yerlestirme
 * - CSV / JSON dosya islemleri ve konsol menusu
 */

typedef enum {
    BOOKING_APPROVED = 0,
    BOOKING_WAITLISTED,
    BOOKING_REJECTED
} BookingOutcome;

typedef struct {
    int room_id;
    int start_min;
    int end_min;
    int travel_cost; /* Alternatif salona mesafe (ayni salonda farkli saat ise 0) */
} TimeSuggestion;

typedef struct {
    IntervalTree itree;
    AVLTree avl_index;
    MinHeap active_heap;
    WaitQueue waitlist;
    ActionStack undo_stack;
    ActionStack redo_stack;
    RoomGraph room_graph;
    int room_count;
    int current_min;
    int next_reservation_id;
    int next_group_id;
} BookingSystem;

bool system_init(BookingSystem* sys, int room_count);
void system_destroy(BookingSystem* sys);

/* Yeni rezervasyon talebi olusturur; doluysa kuyruga ekler ve alternatif oneriler dondurur. */
BookingOutcome system_request_booking(BookingSystem* sys,
                                      int room_id, int user_id,
                                      int start_min, int end_min, int priority,
                                      int* out_res_id,
                                      TimeSuggestion* out_suggestions,
                                      int max_suggestions, int* out_suggestion_count);

/* Rezervasyonu iptal eder; bosalan yere kuyruktan uygun talep varsa otomatik yerlestirir. */
bool system_cancel_reservation(BookingSystem* sys, int res_id,
                               Reservation* out_auto_scheduled, bool* out_had_auto);

/* Simule zamani ilerletir; bitenleri tamamlar, saati gecen bekleyen talepleri dusurur. */
int  system_advance_time(BookingSystem* sys, int current_min, int* out_dropped_count);

/* Son islemi geri alir / tekrar uygular. */
bool system_undo(BookingSystem* sys);
bool system_redo(BookingSystem* sys);

/* CSV ve JSON dosya okuma / kaydetme */
bool io_load_rooms_csv(BookingSystem* sys, const char* filepath);
int  io_load_reservations_csv(BookingSystem* sys, const char* filepath);
bool io_save_reservations_csv(const BookingSystem* sys, const char* filepath);
bool io_save_reservations_json(const BookingSystem* sys, const char* filepath);

#endif /* KISI3_SOZLESME_H */
