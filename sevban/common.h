#ifndef COMMON_H
#define COMMON_H

#include <stdbool.h>

/*
 * ORTAK SOZLESME (COMMON_H)
 * Tum ekip uyeleri bu veri tiplerini ve aralik kurallarini degistirmeden kullanir.
 *
 * KURAL 1 (Zaman Birimi): Gun ici dakika cinsinden tutulur (orn: 09:30 -> 570).
 *         [GUNCELLEME] Sistem TEK GUNLUKTUR (0 <= start_min < end_min <= 1440).
 *         Raporda ve CLI'da "gunluk program" olarak belirtilir.
 * KURAL 2 (Yari Acik Aralik): [start_min, end_min) kullanilir.
 *         a.start_min < b.end_min && b.start_min < a.end_min ise cakisma vardir.
 * KURAL 3 (Durum Yonetimi): ReservationStatus gecislerini yalnizca booking_engine.c gunceller.
 * KURAL 4 [YENI] (Tek Dogru Kayit): Bir rezervasyonun GERCEK kaydi AVL agacindadir.
 *         IntervalTree, MinHeap, WaitQueue ve ActionStack icindeki Reservation'lar
 *         yalnizca KOPYADIR; bu kopyalardaki status alani guncel olmayabilir.
 *         Status okumak/degistirmek icin her zaman avl_find() kullanilir.
 *         (Istisna: bekleme kuyrugundaki talepler AVL'ye kuyruktan cikinca eklenir.)
 * KURAL 5 [YENI] (Salon Numaralari): room_id 0 .. room_count-1 araligindadir,
 *         room_count <= MAX_ROOMS olmalidir.
 * KURAL 6 [YENI] (Bellek): Her modul kendi ayirdigi bellegi kendi destroy
 *         fonksiyonunda serbest birakir; kimse baska modulun dugumunu free etmez.
 */

#define MINUTES_PER_DAY 1440   /* [YENI] */
#define MAX_ROOMS       32     /* [TASINDI] kisi2_sozlesme.h'den buraya: herkes kullaniyor */

typedef enum {
    STATUS_PENDING = 0,   /* Bekleme listesinde */
    STATUS_ACTIVE,        /* Onaylanmis / aktif rezervasyon */
    STATUS_COMPLETED,     /* Suresi doldu / tamamlandi */
    STATUS_CANCELLED      /* Iptal edildi */
} ReservationStatus;

typedef struct {
    int id;               /* Benzersiz rezervasyon ID */
    int room_id;          /* Salon / oda numarasi (0 .. room_count-1) */
    int user_id;          /* Talep eden kisi / grup ID */
    int start_min;        /* Baslangic dakikasi */
    int end_min;          /* Bitis dakikasi */
    int priority;         /* Oncelik (buyuk deger = yuksek oncelik).
                             [GUNCELLEME] Bekleme kuyrugu bu alana gore siralidir. */
    ReservationStatus status;
} Reservation;

/* Ortak cakisma kontrolu yardimcisi */
static inline bool intervals_overlap(int a_start, int a_end, int b_start, int b_end) {
    return (a_start < b_end) && (b_start < a_end);
}

/* [YENI] Gecerli bir zaman araligi mi? (tek gun, bos olmayan aralik) */
static inline bool interval_is_valid(int start_min, int end_min) {
    return start_min >= 0 && end_min <= MINUTES_PER_DAY && start_min < end_min;
}

#endif /* COMMON_H */
