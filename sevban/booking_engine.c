/*
 * booking_engine.c
 * Kisi 3 - Rezervasyon motoru, cakisma onerileri, undo/redo ve dosya islemleri
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "kisi3_sozlesme.h"

#define BASLANGIC_HEAP_KAPASITE  16
#define BASLANGIC_STACK_KAPASITE 32

/* -------------------- Yardimci Fonksiyonlar -------------------- */

static const char* durum_metni(ReservationStatus st) {
    switch (st) {
        case STATUS_PENDING:   return "PENDING";
        case STATUS_ACTIVE:    return "ACTIVE";
        case STATUS_COMPLETED: return "COMPLETED";
        case STATUS_CANCELLED: return "CANCELLED";
        default:               return "UNKNOWN";
    }
}

/* "09:30" veya "570" seklindeki metni dakikaya cevirir */
static bool zaman_coz(const char* metin, int* out_dk) {
    int saat, dk;
    char fazlalik;

    if (metin == NULL || out_dk == NULL) return false;

    if (strchr(metin, ':') != NULL) {
        if (sscanf(metin, " %d:%d %c", &saat, &dk, &fazlalik) != 2) return false;
        if (saat < 0 || saat > 24 || dk < 0 || dk > 59) return false;
        if (saat == 24 && dk != 0) return false;
        *out_dk = saat * 60 + dk;
        return true;
    }

    if (sscanf(metin, " %d %c", &dk, &fazlalik) != 1) return false;
    if (dk < 0 || dk > MINUTES_PER_DAY) return false;
    *out_dk = dk;
    return true;
}

static void saat_formatla(int dakika, char out[6]) {
    if (dakika < 0 || dakika > MINUTES_PER_DAY) {
        strcpy(out, "--:--");
        return;
    }
    snprintf(out, 6, "%02d:%02d", dakika / 60, dakika % 60);
}

/* Yeni kullanici isleminde redo temizlenir ve yeni grup numarasi verilir */
static int yeni_islem_grubu(BookingSystem* sys) {
    stack_clear(&sys->redo_stack);
    return sys->next_group_id++;
}

static bool gecmise_kaydet(BookingSystem* sys, ActionType tip,
                           Reservation onceki, Reservation sonraki, int grup_id) {
    HistoryAction kayit;
    kayit.type = tip;
    kayit.before_state = onceki;
    kayit.after_state = sonraki;
    kayit.group_id = grup_id;
    return stack_push(&sys->undo_stack, kayit);
}

/* Kaydi aktif hale getirip AVL, IntervalTree ve MinHeap'e ekler */
static bool kaydi_aktiflestir(BookingSystem* sys, Reservation res) {
    bool yeni_eklendi = false;
    ReservationStatus eski_durum = STATUS_PENDING;
    Reservation* mevcut;

    if (res.room_id < 0 || res.room_id >= sys->room_count) return false;
    if (!interval_is_valid(res.start_min, res.end_min)) return false;
    if (itree_has_conflict(&sys->itree, res.room_id, res.start_min, res.end_min)) return false;

    mevcut = avl_find(&sys->avl_index, res.id);
    if (mevcut != NULL) {
        if (mevcut->status == STATUS_ACTIVE) return false;
        eski_durum = mevcut->status;
        mevcut->status = STATUS_ACTIVE;
        res = *mevcut;
    } else {
        res.status = STATUS_ACTIVE;
        if (!avl_insert(&sys->avl_index, res)) return false;
        yeni_eklendi = true;
    }

    if (!itree_insert(&sys->itree, res)) {
        if (yeni_eklendi) {
            avl_delete_by_id(&sys->avl_index, res.id);
        } else {
            Reservation* r = avl_find(&sys->avl_index, res.id);
            if (r != NULL) r->status = eski_durum;
        }
        return false;
    }

    if (!heap_push(&sys->active_heap, res)) {
        itree_remove(&sys->itree, res.id, res.start_min);
        if (yeni_eklendi) {
            avl_delete_by_id(&sys->avl_index, res.id);
        } else {
            Reservation* r = avl_find(&sys->avl_index, res.id);
            if (r != NULL) r->status = eski_durum;
        }
        return false;
    }

    return true;
}

/* Aktif bir kaydi IntervalTree ve MinHeap'ten cikarip AVL'deki durumunu gunceller */
static bool kaydi_pasiflestir(BookingSystem* sys, int res_id, ReservationStatus yeni_durum) {
    Reservation* r = avl_find(&sys->avl_index, res_id);
    Reservation kopya;

    if (r == NULL || r->status != STATUS_ACTIVE || yeni_durum == STATUS_ACTIVE) {
        return false;
    }

    kopya = *r;
    if (!itree_remove(&sys->itree, kopya.id, kopya.start_min)) return false;
    if (!heap_remove_by_id(&sys->active_heap, kopya.id)) {
        itree_insert(&sys->itree, kopya);
        return false;
    }

    r = avl_find(&sys->avl_index, res_id);
    if (r != NULL) r->status = yeni_durum;
    return true;
}

static bool kuyrukta_ara(const WaitQueue* q, int res_id, Reservation* out_res) {
    const WaitNode* curr = q->head;
    while (curr != NULL) {
        if (curr->res.id == res_id) {
            if (out_res != NULL) *out_res = curr->res;
            return true;
        }
        curr = curr->next;
    }
    return false;
}

/* -------------------- Kurulum ve Yikim -------------------- */

bool system_init(BookingSystem* sys, int room_count) {
    if (sys == NULL || room_count < 1 || room_count > MAX_ROOMS) {
        return false;
    }

    memset(sys, 0, sizeof(BookingSystem));

    itree_init(&sys->itree);
    avl_init(&sys->avl_index);
    wqueue_init(&sys->waitlist);

    if (!heap_init(&sys->active_heap, BASLANGIC_HEAP_KAPASITE)) {
        return false;
    }
    if (!stack_init(&sys->undo_stack, BASLANGIC_STACK_KAPASITE)) {
        heap_destroy(&sys->active_heap);
        return false;
    }
    if (!stack_init(&sys->redo_stack, BASLANGIC_STACK_KAPASITE)) {
        stack_destroy(&sys->undo_stack);
        heap_destroy(&sys->active_heap);
        return false;
    }
    if (!graph_init(&sys->room_graph, room_count)) {
        stack_destroy(&sys->redo_stack);
        stack_destroy(&sys->undo_stack);
        heap_destroy(&sys->active_heap);
        return false;
    }

    sys->room_count = room_count;
    sys->current_min = 0;
    sys->next_reservation_id = 1;
    sys->next_group_id = 1;
    return true;
}

void system_destroy(BookingSystem* sys) {
    if (sys == NULL) return;

    itree_destroy(&sys->itree);
    avl_destroy(&sys->avl_index);
    heap_destroy(&sys->active_heap);
    wqueue_destroy(&sys->waitlist);
    stack_destroy(&sys->undo_stack);
    stack_destroy(&sys->redo_stack);

    memset(sys, 0, sizeof(BookingSystem));
}

/* -------------------- Cakisma Cozum Onerileri -------------------- */

/* 1. Oneri: Ayni salonda istenen saate en yakin bos zaman araligi (MergeSort kullanilir) */
static bool ayni_salon_saat_oner(const BookingSystem* sys, const Reservation* talep,
                                 TimeSuggestion* out_oneri) {
    int sure = talep->end_min - talep->start_min;
    int toplam = sys->avl_index.count;
    Reservation* dizi = NULL;
    int aktif_sayisi = 0;
    int imlec = sys->current_min;
    bool bulundu = false;
    int en_iyi_baslangic = 0;
    int en_kucuk_fark = MINUTES_PER_DAY + 1;
    int i;

    if (toplam > 0) {
        dizi = (Reservation*)malloc(sizeof(Reservation) * (size_t)toplam);
        if (dizi == NULL) return false;
        toplam = avl_export_inorder(&sys->avl_index, dizi, toplam);
    }

    for (i = 0; i < toplam; i++) {
        if (dizi[i].room_id == talep->room_id && dizi[i].status == STATUS_ACTIVE) {
            dizi[aktif_sayisi++] = dizi[i];
        }
    }

    sort_reservations_mergesort_by_start(dizi, aktif_sayisi);

    for (i = 0; i <= aktif_sayisi; i++) {
        int bos_bas = imlec;
        int bos_bit = (i < aktif_sayisi) ? dizi[i].start_min : MINUTES_PER_DAY;

        if (bos_bit - bos_bas >= sure) {
            int aday = talep->start_min;
            int fark;
            if (aday < bos_bas) aday = bos_bas;
            if (aday > bos_bit - sure) aday = bos_bit - sure;

            fark = aday - talep->start_min;
            if (fark < 0) fark = -fark;

            if (!bulundu || fark < en_kucuk_fark) {
                bulundu = true;
                en_iyi_baslangic = aday;
                en_kucuk_fark = fark;
            }
        }

        if (i < aktif_sayisi && dizi[i].end_min > imlec) {
            imlec = dizi[i].end_min;
        }
    }

    free(dizi);

    if (!bulundu) return false;

    out_oneri->room_id = talep->room_id;
    out_oneri->start_min = en_iyi_baslangic;
    out_oneri->end_min = en_iyi_baslangic + sure;
    out_oneri->travel_cost = 0;
    return true;
}

/* 2. Oneri: Ayni saatte Dijkstra mesafesine gore en yakin bos salonlar */
static int diger_salonlari_oner(const BookingSystem* sys, const Reservation* talep,
                                TimeSuggestion* out_dizi, int max_oneri) {
    int dist[MAX_ROOMS];
    int prev[MAX_ROOMS];
    int adaylar[MAX_ROOMS];
    int aday_sayisi = 0;
    int eklenen = 0;
    int i, j;

    if (max_oneri <= 0) return 0;
    if (!graph_dijkstra(&sys->room_graph, talep->room_id, dist, prev)) return 0;

    for (i = 0; i < sys->room_count; i++) {
        if (i != talep->room_id && dist[i] < GRAPH_INF) {
            adaylar[aday_sayisi++] = i;
        }
    }

    /* Mesafeye gore kucukten buyuge sirala */
    for (i = 1; i < aday_sayisi; i++) {
        int secili = adaylar[i];
        j = i - 1;
        while (j >= 0 && (dist[adaylar[j]] > dist[secili] ||
               (dist[adaylar[j]] == dist[secili] && adaylar[j] > secili))) {
            adaylar[j + 1] = adaylar[j];
            j--;
        }
        adaylar[j + 1] = secili;
    }

    for (i = 0; i < aday_sayisi && eklenen < max_oneri; i++) {
        int oda = adaylar[i];
        if (!itree_has_conflict(&sys->itree, oda, talep->start_min, talep->end_min)) {
            out_dizi[eklenen].room_id = oda;
            out_dizi[eklenen].start_min = talep->start_min;
            out_dizi[eklenen].end_min = talep->end_min;
            out_dizi[eklenen].travel_cost = dist[oda];
            eklenen++;
        }
    }

    return eklenen;
}

/* -------------------- Rezervasyon Talebi -------------------- */

BookingOutcome system_request_booking(BookingSystem* sys,
                                      int room_id, int user_id,
                                      int start_min, int end_min, int priority,
                                      int* out_res_id,
                                      TimeSuggestion* out_suggestions,
                                      int max_suggestions, int* out_suggestion_count) {
    Reservation yeni;
    int grup_id;

    if (out_res_id != NULL) *out_res_id = -1;
    if (out_suggestion_count != NULL) *out_suggestion_count = 0;

    if (sys == NULL) return BOOKING_REJECTED;
    if (room_id < 0 || room_id >= sys->room_count) return BOOKING_REJECTED;
    if (!interval_is_valid(start_min, end_min)) return BOOKING_REJECTED;
    if (start_min < sys->current_min) return BOOKING_REJECTED;

    yeni.id = sys->next_reservation_id;
    yeni.room_id = room_id;
    yeni.user_id = user_id;
    yeni.start_min = start_min;
    yeni.end_min = end_min;
    yeni.priority = priority;
    yeni.status = STATUS_PENDING;

    grup_id = yeni_islem_grubu(sys);

    /* Cakisma yoksa dogrudan onayla */
    if (!itree_has_conflict(&sys->itree, room_id, start_min, end_min)) {
        yeni.status = STATUS_ACTIVE;
        if (!kaydi_aktiflestir(sys, yeni)) return BOOKING_REJECTED;

        if (!gecmise_kaydet(sys, ACTION_CREATE, yeni, yeni, grup_id)) {
            kaydi_pasiflestir(sys, yeni.id, STATUS_CANCELLED);
            avl_delete_by_id(&sys->avl_index, yeni.id);
            return BOOKING_REJECTED;
        }

        sys->next_reservation_id++;
        if (out_res_id != NULL) *out_res_id = yeni.id;
        return BOOKING_APPROVED;
    }

    /* Cakisma varsa bekleme kuyruguna al (aktif olana kadar sadece kuyrukta tutulur) */
    if (!wqueue_enqueue(&sys->waitlist, yeni)) return BOOKING_REJECTED;

    if (!gecmise_kaydet(sys, ACTION_CREATE, yeni, yeni, grup_id)) {
        wqueue_remove_by_id(&sys->waitlist, yeni.id);
        return BOOKING_REJECTED;
    }

    sys->next_reservation_id++;
    if (out_res_id != NULL) *out_res_id = yeni.id;

    if (out_suggestions != NULL && max_suggestions > 0) {
        int adet = 0;
        if (ayni_salon_saat_oner(sys, &yeni, &out_suggestions[0])) {
            adet++;
        }
        adet += diger_salonlari_oner(sys, &yeni, &out_suggestions[adet], max_suggestions - adet);
        if (out_suggestion_count != NULL) *out_suggestion_count = adet;
    }

    return BOOKING_WAITLISTED;
}

/* -------------------- Iptal ve Otomatik Yerlestirme -------------------- */

bool system_cancel_reservation(BookingSystem* sys, int res_id,
                               Reservation* out_auto_scheduled, bool* out_had_auto) {
    Reservation* bulunan;
    Reservation onceki, sonraki, bekleyen;
    int grup_id;

    if (out_had_auto != NULL) *out_had_auto = false;
    if (sys == NULL) return false;

    /* 1. Durum: Aktif kayit iptali */
    bulunan = avl_find(&sys->avl_index, res_id);
    if (bulunan != NULL) {
        int pencere_bas;
        if (bulunan->status != STATUS_ACTIVE) return false;

        onceki = *bulunan;
        sonraki = onceki;
        sonraki.status = STATUS_CANCELLED;

        grup_id = yeni_islem_grubu(sys);

        if (!kaydi_pasiflestir(sys, res_id, STATUS_CANCELLED)) return false;
        if (!gecmise_kaydet(sys, ACTION_CANCEL, onceki, sonraki, grup_id)) {
            kaydi_aktiflestir(sys, onceki);
            return false;
        }

        /* Bosalan araligin gecmiste kalmayan kismina kuyruktan uygun talep ara */
        pencere_bas = (onceki.start_min > sys->current_min) ? onceki.start_min : sys->current_min;
        if (pencere_bas < onceki.end_min &&
            wqueue_pop_fitting(&sys->waitlist, onceki.room_id, pencere_bas, onceki.end_min, &bekleyen)) {
            Reservation yerlesen = bekleyen;
            yerlesen.status = STATUS_ACTIVE;

            if (kaydi_aktiflestir(sys, yerlesen)) {
                if (gecmise_kaydet(sys, ACTION_AUTO_RESCHEDULE, bekleyen, yerlesen, grup_id)) {
                    if (out_had_auto != NULL) *out_had_auto = true;
                    if (out_auto_scheduled != NULL) *out_auto_scheduled = yerlesen;
                } else {
                    kaydi_pasiflestir(sys, yerlesen.id, STATUS_CANCELLED);
                    avl_delete_by_id(&sys->avl_index, yerlesen.id);
                    wqueue_enqueue(&sys->waitlist, bekleyen);
                }
            } else {
                wqueue_enqueue(&sys->waitlist, bekleyen);
            }
        }
        return true;
    }

    /* 2. Durum: Bekleme kuyrugundaki talebin iptali */
    if (!kuyrukta_ara(&sys->waitlist, res_id, &onceki)) {
        return false;
    }

    sonraki = onceki;
    sonraki.status = STATUS_CANCELLED;
    grup_id = yeni_islem_grubu(sys);

    if (!avl_insert(&sys->avl_index, sonraki)) return false;
    if (!gecmise_kaydet(sys, ACTION_CANCEL, onceki, sonraki, grup_id)) {
        avl_delete_by_id(&sys->avl_index, res_id);
        return false;
    }
    wqueue_remove_by_id(&sys->waitlist, res_id);
    return true;
}

/* -------------------- Zaman Ilerletme -------------------- */

int system_advance_time(BookingSystem* sys, int current_min, int* out_dropped_count) {
    int tamamlanan = 0;
    int atilan = 0;
    bool saat_degisti;
    Reservation tepe;

    if (out_dropped_count != NULL) *out_dropped_count = 0;
    if (sys == NULL) return -1;
    if (current_min < sys->current_min || current_min > MINUTES_PER_DAY) return -1;

    saat_degisti = (current_min > sys->current_min);
    sys->current_min = current_min;

    /* Bitis saati gelen aktif rezervasyonlari tamamla */
    while (heap_peek(&sys->active_heap, &tepe) && tepe.end_min <= current_min) {
        Reservation* r;
        heap_pop(&sys->active_heap, &tepe);
        itree_remove(&sys->itree, tepe.id, tepe.start_min);
        r = avl_find(&sys->avl_index, tepe.id);
        if (r != NULL) r->status = STATUS_COMPLETED;
        tamamlanan++;
    }

    /* Baslangic saati gecmis bekleme taleplerini kuyruktan cikarip AVL'ye CANCELLED ekle */
    if (sys->waitlist.count > 0) {
        int kapasite = sys->waitlist.count;
        Reservation* dusenler = (Reservation*)malloc(sizeof(Reservation) * (size_t)kapasite);

        if (dusenler != NULL) {
            int i, kaydedilecek;
            atilan = wqueue_drop_expired(&sys->waitlist, current_min, dusenler, kapasite);
            kaydedilecek = (atilan < kapasite) ? atilan : kapasite;
            for (i = 0; i < kaydedilecek; i++) {
                dusenler[i].status = STATUS_CANCELLED;
                avl_insert(&sys->avl_index, dusenler[i]);
            }
            free(dusenler);
        } else {
            atilan = wqueue_drop_expired(&sys->waitlist, current_min, NULL, 0);
        }
    }

    /* Zaman ilerlediginde gecmise donuk undo/redo yapilmamasi icin yiginlari temizle */
    if (saat_degisti || tamamlanan > 0 || atilan > 0) {
        stack_clear(&sys->undo_stack);
        stack_clear(&sys->redo_stack);
    }

    if (out_dropped_count != NULL) *out_dropped_count = atilan;
    return tamamlanan;
}

/* -------------------- Undo / Redo -------------------- */

static bool tek_islem_geri_al(BookingSystem* sys, const HistoryAction* islem) {
    if (islem->type == ACTION_CREATE) {
        if (islem->after_state.status == STATUS_ACTIVE) {
            if (!kaydi_pasiflestir(sys, islem->after_state.id, STATUS_CANCELLED)) return false;
            return avl_delete_by_id(&sys->avl_index, islem->after_state.id);
        }
        return wqueue_remove_by_id(&sys->waitlist, islem->after_state.id);
    }

    if (islem->type == ACTION_CANCEL) {
        if (islem->before_state.status == STATUS_ACTIVE) {
            return kaydi_aktiflestir(sys, islem->before_state);
        }
        if (islem->before_state.status == STATUS_PENDING) {
            Reservation bekleyen = islem->before_state;
            bekleyen.status = STATUS_PENDING;
            if (!wqueue_enqueue(&sys->waitlist, bekleyen)) return false;
            avl_delete_by_id(&sys->avl_index, bekleyen.id);
            return true;
        }
        return false;
    }

    if (islem->type == ACTION_AUTO_RESCHEDULE) {
        Reservation bekleyen = islem->before_state;
        bekleyen.status = STATUS_PENDING;
        if (!wqueue_enqueue(&sys->waitlist, bekleyen)) return false;
        if (!kaydi_pasiflestir(sys, islem->after_state.id, STATUS_CANCELLED)) {
            wqueue_remove_by_id(&sys->waitlist, bekleyen.id);
            return false;
        }
        avl_delete_by_id(&sys->avl_index, islem->after_state.id);
        return true;
    }

    return false;
}

static bool tek_islem_ileri_al(BookingSystem* sys, const HistoryAction* islem) {
    if (islem->type == ACTION_CREATE) {
        if (islem->after_state.status == STATUS_ACTIVE) {
            return kaydi_aktiflestir(sys, islem->after_state);
        }
        if (islem->after_state.status == STATUS_PENDING) {
            Reservation bekleyen = islem->after_state;
            bekleyen.status = STATUS_PENDING;
            return wqueue_enqueue(&sys->waitlist, bekleyen);
        }
        return false;
    }

    if (islem->type == ACTION_CANCEL) {
        if (islem->before_state.status == STATUS_ACTIVE) {
            return kaydi_pasiflestir(sys, islem->before_state.id, STATUS_CANCELLED);
        }
        if (islem->before_state.status == STATUS_PENDING) {
            Reservation iptal = islem->after_state;
            iptal.status = STATUS_CANCELLED;
            if (!avl_insert(&sys->avl_index, iptal)) return false;
            wqueue_remove_by_id(&sys->waitlist, iptal.id);
            return true;
        }
        return false;
    }

    if (islem->type == ACTION_AUTO_RESCHEDULE) {
        if (!wqueue_remove_by_id(&sys->waitlist, islem->after_state.id)) return false;
        if (!kaydi_aktiflestir(sys, islem->after_state)) {
            Reservation bekleyen = islem->before_state;
            bekleyen.status = STATUS_PENDING;
            wqueue_enqueue(&sys->waitlist, bekleyen);
            return false;
        }
        return true;
    }

    return false;
}

bool system_undo(BookingSystem* sys) {
    HistoryAction tepe;
    int grup_id;

    if (sys == NULL || stack_is_empty(&sys->undo_stack)) return false;
    if (!stack_peek(&sys->undo_stack, &tepe)) return false;

    grup_id = tepe.group_id;
    while (stack_peek(&sys->undo_stack, &tepe) && tepe.group_id == grup_id) {
        stack_pop(&sys->undo_stack, &tepe);
        if (!tek_islem_geri_al(sys, &tepe)) {
            stack_push(&sys->undo_stack, tepe);
            return false;
        }
        stack_push(&sys->redo_stack, tepe);
    }
    return true;
}

bool system_redo(BookingSystem* sys) {
    HistoryAction tepe;
    int grup_id;

    if (sys == NULL || stack_is_empty(&sys->redo_stack)) return false;
    if (!stack_peek(&sys->redo_stack, &tepe)) return false;

    grup_id = tepe.group_id;
    while (stack_peek(&sys->redo_stack, &tepe) && tepe.group_id == grup_id) {
        stack_pop(&sys->redo_stack, &tepe);
        if (!tek_islem_ileri_al(sys, &tepe)) {
            stack_push(&sys->redo_stack, tepe);
            return false;
        }
        stack_push(&sys->undo_stack, tepe);
    }
    return true;
}

/* -------------------- CSV ve JSON Dosya Islemleri -------------------- */

/* AVL ve bekleme kuyrugundaki tum kayitlari tek dizide birlestirip ID'ye gore siralar */
static Reservation* tum_kayitlari_topla(const BookingSystem* sys, int* out_adet) {
    int toplam = sys->avl_index.count + sys->waitlist.count;
    Reservation* dizi;
    int n;
    const WaitNode* w;

    *out_adet = 0;
    if (toplam == 0) return NULL;

    dizi = (Reservation*)malloc(sizeof(Reservation) * (size_t)toplam);
    if (dizi == NULL) return NULL;

    n = avl_export_inorder(&sys->avl_index, dizi, sys->avl_index.count);
    for (w = sys->waitlist.head; w != NULL && n < toplam; w = w->next) {
        dizi[n++] = w->res;
    }

    sort_reservations_quicksort_by_id(dizi, n);
    *out_adet = n;
    return dizi;
}

static bool durum_coz(const char* metin, ReservationStatus* out_durum) {
    char temiz[32];
    int i = 0;

    while (*metin == ' ' || *metin == '\t') metin++;
    while (metin[i] != '\0' && metin[i] != ' ' && metin[i] != '\t' &&
           metin[i] != '\r' && metin[i] != '\n' && i < 31) {
        temiz[i] = (char)toupper((unsigned char)metin[i]);
        i++;
    }
    temiz[i] = '\0';

    if (strcmp(temiz, "PENDING") == 0   || strcmp(temiz, "0") == 0) { *out_durum = STATUS_PENDING;   return true; }
    if (strcmp(temiz, "ACTIVE") == 0    || strcmp(temiz, "1") == 0) { *out_durum = STATUS_ACTIVE;    return true; }
    if (strcmp(temiz, "COMPLETED") == 0 || strcmp(temiz, "2") == 0) { *out_durum = STATUS_COMPLETED; return true; }
    if (strcmp(temiz, "CANCELLED") == 0 || strcmp(temiz, "3") == 0) { *out_durum = STATUS_CANCELLED; return true; }
    return false;
}

bool io_load_rooms_csv(BookingSystem* sys, const char* filepath) {
    FILE* fp;
    RoomGraph gecici;
    bool sayi_okundu = false;
    char satir[256];

    if (sys == NULL || filepath == NULL) return false;

    fp = fopen(filepath, "r");
    if (fp == NULL) return false;

    while (fgets(satir, sizeof(satir), fp) != NULL) {
        char* p = satir;
        int oda_sayisi, a, b, w;
        char fazlalik;

        while (*p == ' ' || *p == '\t') p++;
        if (*p == '\0' || *p == '\r' || *p == '\n' || *p == '#') continue;

        if (!sayi_okundu) {
            if (sscanf(p, " %d %c", &oda_sayisi, &fazlalik) != 1 ||
                !graph_init(&gecici, oda_sayisi)) {
                fclose(fp);
                return false;
            }
            sayi_okundu = true;
            continue;
        }

        if (isalpha((unsigned char)*p)) {
            continue; /* baslik satiri (room_a,room_b,weight) */
        }

        if (sscanf(p, " %d , %d , %d %c", &a, &b, &w, &fazlalik) != 3 ||
            !graph_add_edge(&gecici, a, b, w)) {
            fclose(fp);
            return false;
        }
    }
    fclose(fp);

    if (!sayi_okundu) return false;

    /* Mevcut kayitlar yeni salon sayisinin disinda kaliyorsa reddet */
    if (sys->avl_index.count > 0 || sys->waitlist.count > 0) {
        int mevcut_adet = 0;
        Reservation* mevcut = tum_kayitlari_topla(sys, &mevcut_adet);
        int i;
        for (i = 0; i < mevcut_adet; i++) {
            if (mevcut[i].room_id >= gecici.room_count) {
                free(mevcut);
                return false;
            }
        }
        free(mevcut);
    } else if (sys->room_count == 0 && sys->active_heap.data == NULL) {
        if (!system_init(sys, gecici.room_count)) return false;
    }

    sys->room_graph = gecici;
    sys->room_count = gecici.room_count;
    return true;
}

int io_load_reservations_csv(BookingSystem* sys, const char* filepath) {
    FILE* fp;
    Reservation* mevcut_dizi;
    int mevcut_adet = 0;
    int yuklenen = 0;
    int satir_no = 0;
    char satir[512];

    if (sys == NULL || filepath == NULL || sys->room_count <= 0) return -1;

    fp = fopen(filepath, "r");
    if (fp == NULL) return -1;

    /* Mevcut ID'leri QuickSort + Binary Search ile kontrol etmek icin kopyala */
    mevcut_dizi = tum_kayitlari_topla(sys, &mevcut_adet);

    while (fgets(satir, sizeof(satir), fp) != NULL) {
        char* p = satir;
        char bas_str[32], bit_str[32], durum_str[32], fazlalik;
        Reservation res;
        Reservation gecici_kopya;
        int okunan;
        bool eklendi = false;

        satir_no++;
        if (strchr(satir, '\n') == NULL && !feof(fp)) {
            int ch;
            while ((ch = fgetc(fp)) != EOF && ch != '\n') {}
            fprintf(stderr, "Uyari: Satir %d cok uzun, atlandi.\n", satir_no);
            continue;
        }

        while (*p == ' ' || *p == '\t') p++;
        if (*p == '\0' || *p == '\r' || *p == '\n' || *p == '#') continue;
        if (satir_no == 1 || isalpha((unsigned char)*p)) {
            if (isalpha((unsigned char)*p)) continue; /* baslik satiri */
        }

        okunan = sscanf(p, " %d , %d , %d , %31[^,] , %31[^,] , %d , %31[^,\r\n] %c",
                        &res.id, &res.room_id, &res.user_id,
                        bas_str, bit_str, &res.priority, durum_str, &fazlalik);

        if (okunan != 6 && okunan != 7) {
            fprintf(stderr, "Uyari: Satir %d format hatasi, atlandi.\n", satir_no);
            continue;
        }

        if (res.id <= 0 || res.room_id < 0 || res.room_id >= sys->room_count ||
            !zaman_coz(bas_str, &res.start_min) ||
            !zaman_coz(bit_str, &res.end_min) ||
            !interval_is_valid(res.start_min, res.end_min)) {
            fprintf(stderr, "Uyari: Satir %d gecersiz deger, atlandi.\n", satir_no);
            continue;
        }

        if (okunan == 7 && !durum_coz(durum_str, &res.status)) {
            fprintf(stderr, "Uyari: Satir %d gecersiz durum, atlandi.\n", satir_no);
            continue;
        }

        /* Tekrar eden ID kontrolu */
        if ((mevcut_adet > 0 && bsearch_reservation_by_id(mevcut_dizi, mevcut_adet, res.id) >= 0) ||
            avl_find(&sys->avl_index, res.id) != NULL ||
            kuyrukta_ara(&sys->waitlist, res.id, &gecici_kopya)) {
            fprintf(stderr, "Uyari: Satir %d tekrar eden ID (%d), atlandi.\n", satir_no, res.id);
            continue;
        }

        if (okunan == 6) {
            if (res.start_min < sys->current_min) {
                fprintf(stderr, "Uyari: Satir %d gecmis saat, atlandi.\n", satir_no);
                continue;
            }
            if (!itree_has_conflict(&sys->itree, res.room_id, res.start_min, res.end_min)) {
                res.status = STATUS_ACTIVE;
                eklendi = kaydi_aktiflestir(sys, res);
            } else {
                res.status = STATUS_PENDING;
                eklendi = wqueue_enqueue(&sys->waitlist, res);
            }
        } else {
            if (res.status == STATUS_ACTIVE) {
                if (res.end_min <= sys->current_min ||
                    itree_has_conflict(&sys->itree, res.room_id, res.start_min, res.end_min)) {
                    fprintf(stderr, "Uyari: Satir %d cakisan veya gecmis ACTIVE kayit (%d), atlandi.\n",
                            satir_no, res.id);
                    continue;
                }
                eklendi = kaydi_aktiflestir(sys, res);
            } else if (res.status == STATUS_PENDING) {
                if (res.start_min < sys->current_min) {
                    fprintf(stderr, "Uyari: Satir %d gecmis PENDING kayit (%d), atlandi.\n",
                            satir_no, res.id);
                    continue;
                }
                eklendi = wqueue_enqueue(&sys->waitlist, res);
            } else {
                eklendi = avl_insert(&sys->avl_index, res);
            }
        }

        if (eklendi) {
            if (res.id >= sys->next_reservation_id) {
                sys->next_reservation_id = res.id + 1;
            }
            yuklenen++;
        }
    }

    free(mevcut_dizi);
    fclose(fp);

    if (yuklenen > 0) {
        stack_clear(&sys->undo_stack);
        stack_clear(&sys->redo_stack);
    }
    return yuklenen;
}

bool io_save_reservations_csv(const BookingSystem* sys, const char* filepath) {
    FILE* fp;
    Reservation* dizi;
    int adet = 0;
    int i;

    if (sys == NULL || filepath == NULL) return false;

    dizi = tum_kayitlari_topla(sys, &adet);
    if (adet > 0 && dizi == NULL) return false;

    fp = fopen(filepath, "w");
    if (fp == NULL) {
        free(dizi);
        return false;
    }

    fprintf(fp, "id,room_id,user_id,start_min,end_min,priority,status\n");
    for (i = 0; i < adet; i++) {
        fprintf(fp, "%d,%d,%d,%d,%d,%d,%s\n",
                dizi[i].id, dizi[i].room_id, dizi[i].user_id,
                dizi[i].start_min, dizi[i].end_min, dizi[i].priority,
                durum_metni(dizi[i].status));
    }

    fclose(fp);
    free(dizi);
    return true;
}

bool io_save_reservations_json(const BookingSystem* sys, const char* filepath) {
    FILE* fp;
    Reservation* dizi;
    int adet = 0;
    char simdi[6];
    int i;

    if (sys == NULL || filepath == NULL) return false;

    dizi = tum_kayitlari_topla(sys, &adet);
    if (adet > 0 && dizi == NULL) return false;

    fp = fopen(filepath, "w");
    if (fp == NULL) {
        free(dizi);
        return false;
    }

    saat_formatla(sys->current_min, simdi);
    fprintf(fp, "{\n");
    fprintf(fp, "  \"room_count\": %d,\n", sys->room_count);
    fprintf(fp, "  \"current_min\": %d,\n", sys->current_min);
    fprintf(fp, "  \"current_time\": \"%s\",\n", simdi);
    fprintf(fp, "  \"reservation_count\": %d,\n", adet);
    fprintf(fp, "  \"reservations\": [\n");

    for (i = 0; i < adet; i++) {
        char bas[6], bit[6];
        saat_formatla(dizi[i].start_min, bas);
        saat_formatla(dizi[i].end_min, bit);

        fprintf(fp,
                "    {\n"
                "      \"id\": %d,\n"
                "      \"room_id\": %d,\n"
                "      \"user_id\": %d,\n"
                "      \"start_min\": %d,\n"
                "      \"end_min\": %d,\n"
                "      \"start_time\": \"%s\",\n"
                "      \"end_time\": \"%s\",\n"
                "      \"priority\": %d,\n"
                "      \"status\": \"%s\"\n"
                "    }%s\n",
                dizi[i].id, dizi[i].room_id, dizi[i].user_id,
                dizi[i].start_min, dizi[i].end_min,
                bas, bit, dizi[i].priority, durum_metni(dizi[i].status),
                (i + 1 < adet) ? "," : "");
    }

    fprintf(fp, "  ]\n}\n");
    fclose(fp);
    free(dizi);
    return true;
}
