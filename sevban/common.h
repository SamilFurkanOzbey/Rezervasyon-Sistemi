#ifndef COMMON_H
#define COMMON_H

#include <stdbool.h>

/*
 * Ortak veri yapilari ve sabitler
 *
 * - Saatler gun icinde dakika cinsinden tutulur (orn: 09:30 -> 570).
 *   Sistem tek gunluk calisir (0 <= start_min < end_min <= 1440).
 * - Zaman araliklari yari aciktir: [start_min, end_min).
 *   Bitisik saatler (09:00-10:00 ve 10:00-11:00) cakismaz.
 * - Onaylanan, tamamlanan ve iptal edilen kayitlarin asil durumu AVL agacinda tutulur.
 *   Bekleme kuyrugundaki kayitlar ise aktif olana kadar sadece kuyrukta yer alir.
 * - Salon numaralari 0 ile room_count-1 arasindadir (en fazla MAX_ROOMS).
 */

#define MINUTES_PER_DAY 1440
#define MAX_ROOMS       32

typedef enum {
    STATUS_PENDING = 0,   /* Bekleme sirasinda */
    STATUS_ACTIVE,        /* Aktif rezervasyon */
    STATUS_COMPLETED,     /* Suresi doldu / tamamlandi */
    STATUS_CANCELLED      /* Iptal edildi */
} ReservationStatus;

typedef struct {
    int id;               /* Rezervasyon ID */
    int room_id;          /* Salon numarasi (0 .. room_count-1) */
    int user_id;          /* Kullanici ID */
    int start_min;        /* Baslangic dakikasi */
    int end_min;          /* Bitis dakikasi */
    int priority;         /* Oncelik (buyuk deger = yuksek oncelik) */
    ReservationStatus status;
} Reservation;

/* Iki yari acik araligin cakisip cakismadigini kontrol eder */
static inline bool intervals_overlap(int a_start, int a_end, int b_start, int b_end) {
    return (a_start < b_end) && (b_start < a_end);
}

/* Saat araligi gun sinirlari icinde ve gecerli mi? */
static inline bool interval_is_valid(int start_min, int end_min) {
    return start_min >= 0 && end_min <= MINUTES_PER_DAY && start_min < end_min;
}

#endif /* COMMON_H */
