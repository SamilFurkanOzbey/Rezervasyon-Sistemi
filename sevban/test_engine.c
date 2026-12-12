/*
 * test_engine.c
 * Kisi 3 modulu senaryo ve birim testleri
 */

#include <stdio.h>
#include <string.h>

#include "kisi3_sozlesme.h"

static int basarili = 0;
static int hatali = 0;

static void kontrol(bool kosul, const char* mesaj) {
    if (kosul) {
        basarili++;
    } else {
        hatali++;
        printf("  [HATA] %s\n", mesaj);
    }
}

/* 1. Temel rezervasyon olusturma ve yari acik aralik kontrolu */
static void test_temel_rezervasyon(void) {
    BookingSystem sys;
    int id1, id2, id_hata;

    printf("Test 1: Temel rezervasyon ve aralik kontrolu...\n");
    kontrol(system_init(&sys, 3), "Sistem baslatilmali");

    /* Gecersiz salon ve ters zaman araligi reddedilmeli */
    kontrol(system_request_booking(&sys, 5, 10, 540, 600, 1, &id_hata, NULL, 0, NULL) == BOOKING_REJECTED,
            "Gecersiz salon reddedilmeli");
    kontrol(system_request_booking(&sys, 0, 10, 600, 540, 1, &id_hata, NULL, 0, NULL) == BOOKING_REJECTED,
            "Ters saat araligi reddedilmeli");

    /* [09:00, 10:00) ve bitisik [10:00, 11:00) cakismamali */
    kontrol(system_request_booking(&sys, 0, 101, 540, 600, 1, &id1, NULL, 0, NULL) == BOOKING_APPROVED,
            "Ilk rezervasyon onaylanmali");
    kontrol(system_request_booking(&sys, 0, 102, 600, 660, 1, &id2, NULL, 0, NULL) == BOOKING_APPROVED,
            "Bitisik rezervasyon onaylanmali");
    kontrol(id1 == 1 && id2 == 2, "ID degerleri sirali artmali");
    kontrol(sys.avl_index.count == 2 && sys.itree.size == 2 && sys.active_heap.size == 2,
            "Aktif kayit sayilari esit olmali");

    system_destroy(&sys);
}

/* 2. Cakisma, bekleme kuyrugu onceligi ve alternatif oneriler */
static void test_cakisma_ve_oneriler(void) {
    BookingSystem sys;
    TimeSuggestion oneriler[4];
    int id_aktif, id_w1, id_w2, oneri_adedi = 0;

    printf("Test 2: Cakisma, bekleme kuyrugu ve Dijkstra onerileri...\n");
    system_init(&sys, 4);
    graph_add_edge(&sys.room_graph, 0, 2, 2);
    graph_add_edge(&sys.room_graph, 0, 1, 5);
    /* Salon 3 baglantisiz */

    system_request_booking(&sys, 0, 100, 540, 660, 1, &id_aktif, NULL, 0, NULL);

    /* Cakisan talep kuyruga girmeli ve oneri uretmeli */
    kontrol(system_request_booking(&sys, 0, 101, 600, 630, 2, &id_w1, oneriler, 4, &oneri_adedi) == BOOKING_WAITLISTED,
            "Cakisan talep bekleme listesine alinmali");
    kontrol(oneri_adedi == 3, "1 saat onerisi + 2 ulasilabilir salon onerisi donmeli");
    kontrol(oneriler[0].room_id == 0 && oneriler[0].start_min == 660 && oneriler[0].end_min == 690,
            "Ayni salonda en yakin bos saat 11:00-11:30 olmali");
    kontrol(oneriler[1].room_id == 2 && oneriler[1].travel_cost == 2,
            "En yakin bos salon Salon 2 olmali");
    kontrol(oneriler[2].room_id == 1 && oneriler[2].travel_cost == 5,
            "Ikinci yakin bos salon Salon 1 olmali");

    /* Daha yuksek oncelikli talep kuyrukta one gecmeli */
    system_request_booking(&sys, 0, 102, 570, 600, 5, &id_w2, NULL, 0, NULL);
    kontrol(sys.waitlist.head != NULL && sys.waitlist.head->res.id == id_w2,
            "Yuksek oncelikli talep kuyruk basinda olmali");

    system_destroy(&sys);
}

/* 3. Iptal ve bekleme kuyrugundan otomatik yerlestirme */
static void test_iptal_ve_otomatik_yerlestirme(void) {
    BookingSystem sys;
    int id_ana, id_buyuk, id_uygun;
    Reservation yerlesen;
    bool oto_oldu = false;

    printf("Test 3: Iptal ve otomatik yerlestirme...\n");
    system_init(&sys, 2);

    system_request_booking(&sys, 0, 100, 540, 660, 1, &id_ana, NULL, 0, NULL);
    system_request_booking(&sys, 0, 101, 550, 700, 9, &id_buyuk, NULL, 0, NULL); /* pencereye sigmaz */
    system_request_booking(&sys, 0, 102, 570, 630, 3, &id_uygun, NULL, 0, NULL); /* pencereye sigar */

    kontrol(system_cancel_reservation(&sys, id_ana, &yerlesen, &oto_oldu), "Iptal basarili olmali");
    kontrol(oto_oldu && yerlesen.id == id_uygun, "Pencereye sigan talep otomatik yerlesmeli");
    kontrol(avl_find(&sys.avl_index, id_ana)->status == STATUS_CANCELLED, "Eski kayit CANCELLED olmali");
    kontrol(avl_find(&sys.avl_index, id_uygun)->status == STATUS_ACTIVE, "Yeni kayit ACTIVE olmali");
    kontrol(sys.waitlist.count == 1, "Sigmayan talep kuyrukta kalmali");

    system_destroy(&sys);
}

/* 4. Gruplu Undo ve Redo (iptal + otomatik yerlestirme birlikte) */
static void test_undo_redo(void) {
    BookingSystem sys;
    int id_ana, id_bekleyen;
    Reservation yerlesen;
    bool oto_oldu = false;

    printf("Test 4: Gruplu Undo ve Redo...\n");
    system_init(&sys, 2);

    system_request_booking(&sys, 0, 100, 540, 660, 1, &id_ana, NULL, 0, NULL);
    system_request_booking(&sys, 0, 101, 600, 630, 4, &id_bekleyen, NULL, 0, NULL);
    system_cancel_reservation(&sys, id_ana, &yerlesen, &oto_oldu);

    /* Tek undo ile hem otomatik yerlestirme hem iptal geri alinmali */
    kontrol(system_undo(&sys), "Undo basarili olmali");
    kontrol(avl_find(&sys.avl_index, id_ana)->status == STATUS_ACTIVE, "Ana kayit tekrar ACTIVE olmali");
    kontrol(avl_find(&sys.avl_index, id_bekleyen) == NULL, "Bekleyen kayit AVL'den cikmali");
    kontrol(sys.waitlist.count == 1, "Bekleyen kayit kuyruga geri donmeli");

    /* Tek redo ile iki islem tekrar uygulanmali */
    kontrol(system_redo(&sys), "Redo basarili olmali");
    kontrol(avl_find(&sys.avl_index, id_ana)->status == STATUS_CANCELLED, "Ana kayit tekrar CANCELLED olmali");
    kontrol(avl_find(&sys.avl_index, id_bekleyen)->status == STATUS_ACTIVE, "Bekleyen tekrar ACTIVE olmali");
    kontrol(sys.waitlist.count == 0, "Kuyruk tekrar bosalmali");

    system_destroy(&sys);
}

/* 5. Zaman ilerletme */
static void test_zaman_ilerletme(void) {
    BookingSystem sys;
    int id_biten, id_devam, id_gecen_bekleyen;
    int dusen = 0, tamamlanan;

    printf("Test 5: Zaman ilerletme...\n");
    system_init(&sys, 2);

    system_request_booking(&sys, 0, 100, 540, 600, 1, &id_biten, NULL, 0, NULL);
    system_request_booking(&sys, 1, 101, 540, 720, 1, &id_devam, NULL, 0, NULL);
    system_request_booking(&sys, 0, 102, 550, 590, 2, &id_gecen_bekleyen, NULL, 0, NULL);

    tamamlanan = system_advance_time(&sys, 600, &dusen);
    kontrol(tamamlanan == 1 && dusen == 1, "1 aktif tamamlanmali, 1 bekleyen dusmeli");
    kontrol(avl_find(&sys.avl_index, id_biten)->status == STATUS_COMPLETED, "Biten COMPLETED olmali");
    kontrol(avl_find(&sys.avl_index, id_devam)->status == STATUS_ACTIVE, "Devam eden ACTIVE kalmali");
    kontrol(avl_find(&sys.avl_index, id_gecen_bekleyen)->status == STATUS_CANCELLED,
            "Suresi gecen bekleyen CANCELLED olarak kaydedilmeli");
    kontrol(!system_undo(&sys), "Zaman ilerledikten sonra undo temizlenmeli");

    system_destroy(&sys);
}

/* 6. CSV ve JSON kayit / yukleme */
static void test_csv_ve_json(void) {
    const char* oda_dosya = "_test_rooms.csv";
    const char* csv_dosya = "_test_res.csv";
    const char* json_dosya = "_test_res.json";
    FILE* fp;
    BookingSystem sys1, sys2;
    int id1, id2;

    printf("Test 6: CSV ve JSON girdi/cikti...\n");

    fp = fopen(oda_dosya, "w");
    fprintf(fp, "3\n0,1,4\n1,2,6\n");
    fclose(fp);

    system_init(&sys1, 2);
    kontrol(io_load_rooms_csv(&sys1, oda_dosya) && sys1.room_count == 3, "Salon grafi yuklenmeli");

    system_request_booking(&sys1, 0, 201, 540, 660, 1, &id1, NULL, 0, NULL);
    system_request_booking(&sys1, 0, 202, 570, 600, 3, &id2, NULL, 0, NULL); /* PENDING */

    kontrol(io_save_reservations_csv(&sys1, csv_dosya), "CSV kaydedilmeli");
    kontrol(io_save_reservations_json(&sys1, json_dosya), "JSON kaydedilmeli");

    system_init(&sys2, 3);
    kontrol(io_load_reservations_csv(&sys2, csv_dosya) == 2, "2 kayit CSV'den geri yuklenmeli");
    kontrol(avl_find(&sys2.avl_index, id1) != NULL &&
            avl_find(&sys2.avl_index, id1)->status == STATUS_ACTIVE, "Aktif kayit yuklenmeli");
    kontrol(sys2.waitlist.count == 1 && sys2.waitlist.head->res.id == id2,
            "Bekleyen kayit kuyruga yuklenmeli");

    system_destroy(&sys1);
    system_destroy(&sys2);
    remove(oda_dosya);
    remove(csv_dosya);
    remove(json_dosya);
}

int main(void) {
    printf("=== Kisi 3 Modul Testleri ===\n");
    test_temel_rezervasyon();
    test_cakisma_ve_oneriler();
    test_iptal_ve_otomatik_yerlestirme();
    test_undo_redo();
    test_zaman_ilerletme();
    test_csv_ve_json();

    printf("\nToplam: %d basarili, %d hatali\n", basarili, hatali);
    return (hatali == 0) ? 0 : 1;
}
