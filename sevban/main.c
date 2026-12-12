/*
 * main.c
 * Kisi 3 - Basitlestirilmis Menulu & Komut Satiri Arayuzu (CLI)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kisi3_sozlesme.h"

#define VARSAYILAN_SALON_SAYISI 4
#define VARSAYILAN_KULLANICI_ID 100
#define VARSAYILAN_ONCELIK      1
#define MAX_ONERI               5

static const char* durum_str(ReservationStatus st) {
    switch (st) {
        case STATUS_PENDING:   return "PENDING";
        case STATUS_ACTIVE:    return "ACTIVE";
        case STATUS_COMPLETED: return "COMPLETED";
        case STATUS_CANCELLED: return "CANCELLED";
        default:               return "UNKNOWN";
    }
}

static bool dosya_var_mi(const char* yol) {
    FILE* fp = fopen(yol, "r");
    if (fp != NULL) {
        fclose(fp);
        return true;
    }
    return false;
}

/* Satir okuyucu; EOF durumunda false dondurur */
static bool satir_oku(const char* istem, char* buf, size_t boyut) {
    if (istem != NULL) {
        printf("%s", istem);
        fflush(stdout);
    }
    if (fgets(buf, (int)boyut, stdin) == NULL) {
        return false;
    }
    return true;
}

/* "09:30" veya "570" girdisini dakikaya cevirir */
static bool saat_oku(const char* metin, int* out_dk) {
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

/* "09:30 11:00" veya "09:30-11:00" seklindeki cift saati cozer.
 * Tek saat girildiyse 1, iki saat girildiyse 2, hataliysa 0 dondurur. */
static int saat_araligi_coz(const char* satir, int* out_bas, int* out_bit) {
    char kopya[128];
    char s1[32], s2[32], fazlalik;
    size_t i;
    int adet;

    strncpy(kopya, satir, sizeof(kopya) - 1);
    kopya[sizeof(kopya) - 1] = '\0';

    /* Tire ile ayrilmissa (orn: 09:30-11:00) bosluga cevir */
    for (i = 0; kopya[i] != '\0'; i++) {
        if (kopya[i] == '-') kopya[i] = ' ';
    }

    adet = sscanf(kopya, " %31s %31s %c", s1, s2, &fazlalik);
    if (adet == 2) {
        if (saat_oku(s1, out_bas) && saat_oku(s2, out_bit)) return 2;
        return 0;
    }
    if (adet == 1) {
        if (saat_oku(s1, out_bas)) return 1;
        return 0;
    }
    return 0;
}

static void saat_yaz(int dk, char out[6]) {
    if (dk < 0 || dk > MINUTES_PER_DAY) {
        strcpy(out, "--:--");
        return;
    }
    snprintf(out, 6, "%02d:%02d", dk / 60, dk % 60);
}

static void kayit_yazdir(const Reservation* r) {
    char bas[6], bit[6];
    saat_yaz(r->start_min, bas);
    saat_yaz(r->end_min, bit);
    printf("  ID: %-3d | Salon: %-2d | Kullanici: %-4d | %s - %s | Oncelik: %-2d | %s\n",
           r->id, r->room_id, r->user_id, bas, bit, r->priority, durum_str(r->status));
}

static void menu_cubugu_yazdir(const BookingSystem* sys) {
    char s[6];
    saat_yaz(sys->current_min, s);
    printf("\n=====================================================================\n");
    printf(" [1] Rezervasyon Yap   [2] Listele            [3] Rezervasyon Iptal\n");
    printf(" [4] Geri Al (Undo)    [5] Ileri Al (Redo)    [6] Zamani Ilerlet\n");
    printf(" [7] Ara / Salon Yolu  [8] Kaydet / Dosyalar  [0] Cikis  [h] Yardim\n");
    printf("---------------------------------------------------------------------\n");
    printf(" Saat: %s | Salon: 0..%d | Aktif: %d | Bekleyen: %d\n",
           s, sys->room_count - 1, sys->itree.size, sys->waitlist.count);
    printf("=====================================================================\n");
}

static void yardim_yazdir(void) {
    printf("\n--- Gelismis Komut Listesi (Menuye ek olarak dogrudan yazabilirsiniz) ---\n");
    printf("  help                                      Komut listesini gosterir\n");
    printf("  status                                    Sistem durumunu gosterir\n");
    printf("  init <salon_sayisi>                       Sistemi sifirlar\n");
    printf("  rooms <dosya.csv>                         Salon komsuluk grafini yukler\n");
    printf("  load <dosya.csv>                          CSV'den rezervasyon yukler\n");
    printf("  book <salon> <kul> <bas> <bit> [oncelik]  Yeni rezervasyon (orn: book 0 101 09:30 11:00 2)\n");
    printf("  cancel <id>                               Rezervasyon iptali\n");
    printf("  advance <HH:MM>                           Simule zamani ilerletir (orn: advance 11:00)\n");
    printf("  undo / redo                               Son islemi geri alir / tekrar uygular\n");
    printf("  list [all | active | waitlist]            Kayitlari listeler\n");
    printf("  find <id>                                 ID ile kayit arar\n");
    printf("  path <kaynak> <hedef>                     Salonlar arasi en kisa yolu bulur\n");
    printf("  save <csv|json> <dosya>                   Kayitlari dosyaya yazar\n");
    printf("  quit                                      Programdan cikar\n");
}

static void listele(const BookingSystem* sys, const char* filtre) {
    int toplam, n, k, i;
    Reservation* dizi;
    const WaitNode* w;
    bool sadece_aktif = (filtre != NULL && strcmp(filtre, "active") == 0);

    if (filtre != NULL && strcmp(filtre, "waitlist") == 0) {
        if (sys->waitlist.count == 0) {
            printf("Bekleme kuyrugu bos.\n");
            return;
        }
        printf("Bekleme Kuyrugu (%d kayit):\n", sys->waitlist.count);
        for (w = sys->waitlist.head; w != NULL; w = w->next) {
            kayit_yazdir(&w->res);
        }
        return;
    }

    toplam = sys->avl_index.count + (sadece_aktif ? 0 : sys->waitlist.count);
    if (toplam == 0) {
        printf("Sistemde kayit yok.\n");
        return;
    }

    dizi = (Reservation*)malloc(sizeof(Reservation) * (size_t)toplam);
    if (dizi == NULL) return;

    n = avl_export_inorder(&sys->avl_index, dizi, sys->avl_index.count);
    if (!sadece_aktif) {
        for (w = sys->waitlist.head; w != NULL && n < toplam; w = w->next) {
            dizi[n++] = w->res;
        }
    }

    k = 0;
    for (i = 0; i < n; i++) {
        if (sadece_aktif && dizi[i].status != STATUS_ACTIVE) continue;
        dizi[k++] = dizi[i];
    }

    if (k == 0) {
        printf("Eslesen kayit yok.\n");
        free(dizi);
        return;
    }

    sort_reservations_mergesort_by_start(dizi, k);
    printf("Rezervasyon Listesi (%d kayit):\n", k);
    for (i = 0; i < k; i++) {
        kayit_yazdir(&dizi[i]);
    }
    free(dizi);
}

/* Rezervasyon talebini calistirir; etkilesimli modda salon doluysa tek tusla oneri secimi sunar */
static void rezervasyon_uygula(BookingSystem* sys, int oda, int kul,
                               int bas_dk, int bit_dk, int oncelik,
                               bool etkilesimli_oneri) {
    int yeni_id = -1, oneri_sayisi = 0;
    TimeSuggestion oneriler[MAX_ONERI];
    char bas_s[6], bit_s[6];
    BookingOutcome sonuc = system_request_booking(
        sys, oda, kul, bas_dk, bit_dk, oncelik,
        &yeni_id, oneriler, MAX_ONERI, &oneri_sayisi);

    saat_yaz(bas_dk, bas_s);
    saat_yaz(bit_dk, bit_s);

    if (sonuc == BOOKING_APPROVED) {
        printf("\n[+] Onaylandi: Rezervasyon #%d (Salon %d, %s - %s) aktif edildi.\n",
               yeni_id, oda, bas_s, bit_s);
    } else if (sonuc == BOOKING_WAITLISTED) {
        int i;
        printf("\n[!] Salon %d (%s - %s) dolu! Talep #%d bekleme kuyruguna eklendi.\n",
               oda, bas_s, bit_s, yeni_id);

        if (oneri_sayisi > 0) {
            printf("Alternatif Bos Secenekler:\n");
            for (i = 0; i < oneri_sayisi; i++) {
                char os[6], oe[6];
                saat_yaz(oneriler[i].start_min, os);
                saat_yaz(oneriler[i].end_min, oe);
                if (oneriler[i].room_id == oda) {
                    printf("  [%d] Ayni salon (Salon %d) -> %s - %s\n",
                           i + 1, oneriler[i].room_id, os, oe);
                } else {
                    printf("  [%d] Salon %d -> %s - %s (uzaklik: %d)\n",
                           i + 1, oneriler[i].room_id, os, oe, oneriler[i].travel_cost);
                }
            }

            if (etkilesimli_oneri) {
                char girdi[64];
                int secim = 0;
                char fazlalik;
                printf("Onerilerden birini hemen onaylamak icin numarasini girin (1-%d, kuyrukta kalmak icin Enter): ",
                       oneri_sayisi);
                fflush(stdout);

                if (fgets(girdi, sizeof(girdi), stdin) != NULL &&
                    sscanf(girdi, " %d %c", &secim, &fazlalik) == 1 &&
                    secim >= 1 && secim <= oneri_sayisi) {
                    TimeSuggestion s = oneriler[secim - 1];
                    int onay_id = -1;
                    /* Bekleme kuyruguna alinan kaydi temizce geri cek ve secilen oneriyi onayla */
                    if (system_undo(sys) &&
                        system_request_booking(sys, s.room_id, kul, s.start_min, s.end_min,
                                               oncelik, &onay_id, NULL, 0, NULL) == BOOKING_APPROVED) {
                        char os[6], oe[6];
                        saat_yaz(s.start_min, os);
                        saat_yaz(s.end_min, oe);
                        printf("[+] Secilen oneri onaylandi: Rezervasyon #%d (Salon %d, %s - %s) aktif edildi!\n",
                               onay_id, s.room_id, os, oe);
                    } else {
                        printf("[!] Oneri uygulanamadi, talep bekleme kuyrugunda kaldi.\n");
                    }
                } else {
                    printf("Talep #%d bekleme kuyrugunda birakildi.\n", yeni_id);
                }
            }
        }
    } else {
        printf("\n[-] Reddedildi: Salon numarasi (0..%d) veya saat araligi gecersiz (gecmis saate rezervasyon yapilamaz).\n",
               sys->room_count - 1);
    }
}

/* [1] Adim adim kolay rezervasyon sihirbazi */
static void menu_rezervasyon_yap(BookingSystem* sys) {
    char girdi[128];
    char simdi_s[6];
    int oda, bas_dk = 0, bit_dk = 0;
    int kul = VARSAYILAN_KULLANICI_ID;
    int oncelik = VARSAYILAN_ONCELIK;
    char fazlalik;
    int saat_sonuc;

    saat_yaz(sys->current_min, simdi_s);
    printf("\n--- Yeni Rezervasyon (Su anki saat: %s) ---\n", simdi_s);

    printf("1) Salon numarasi (0-%d, vazgecmek icin Enter): ", sys->room_count - 1);
    fflush(stdout);
    if (!satir_oku(NULL, girdi, sizeof(girdi))) return;
    if (sscanf(girdi, " %c", &fazlalik) != 1) {
        printf("Islem iptal edildi.\n");
        return;
    }
    if (sscanf(girdi, " %d %c", &oda, &fazlalik) != 1 || oda < 0 || oda >= sys->room_count) {
        printf("Hata: Salon numarasi 0 ile %d arasinda olmalidir.\n", sys->room_count - 1);
        return;
    }

    if (!satir_oku("2) Saat araligi (orn: 13:00 14:30 veya sadece baslangic): ", girdi, sizeof(girdi))) {
        return;
    }
    saat_sonuc = saat_araligi_coz(girdi, &bas_dk, &bit_dk);
    if (saat_sonuc == 1) {
        char bit_girdi[64];
        if (!satir_oku("   Bitis saati (orn: 14:30): ", bit_girdi, sizeof(bit_girdi)) ||
            !saat_oku(bit_girdi, &bit_dk)) {
            printf("Hata: Gecersiz bitis saati.\n");
            return;
        }
    } else if (saat_sonuc == 0) {
        printf("Hata: Saat formati SS:DD olmalidir (orn: 09:30 11:00).\n");
        return;
    }

    if (!interval_is_valid(bas_dk, bit_dk) || bas_dk < sys->current_min) {
        printf("Hata: Baslangic saati (%s ve sonrasi) bitis saatinden kucuk olmalidir.\n", simdi_s);
        return;
    }

    printf("3) Kullanici ID ve Oncelik [Varsayilan (%d, oncelik %d) icin Enter]: ",
           VARSAYILAN_KULLANICI_ID, VARSAYILAN_ONCELIK);
    fflush(stdout);
    if (!satir_oku(NULL, girdi, sizeof(girdi))) return;

    if (sscanf(girdi, " %c", &fazlalik) == 1) {
        int a, b;
        int okunan = sscanf(girdi, " %d %d %c", &a, &b, &fazlalik);
        if (okunan == 1) {
            kul = a;
        } else if (okunan == 2) {
            kul = a;
            oncelik = b;
        } else {
            printf("Hata: Kullanici ID ve oncelik sayi olmalidir.\n");
            return;
        }
    }

    rezervasyon_uygula(sys, oda, kul, bas_dk, bit_dk, oncelik, true);
}

/* [2] Kolay listeleme menusu */
static void menu_listele(const BookingSystem* sys) {
    char girdi[64];
    char sec = '\0';
    if (!satir_oku("Filtre [Enter = Tumu | 1 = Sadece Aktif | 2 = Bekleme Kuyrugu]: ",
                   girdi, sizeof(girdi))) {
        return;
    }
    if (sscanf(girdi, " %c", &sec) != 1) {
        listele(sys, "all");
    } else if (sec == '1') {
        listele(sys, "active");
    } else if (sec == '2') {
        listele(sys, "waitlist");
    } else {
        listele(sys, "all");
    }
}

/* [3] Kolay iptal menusu */
static void menu_iptal(BookingSystem* sys) {
    char girdi[64];
    int id;
    char fazlalik;
    Reservation oto;
    bool oto_var = false;

    printf("\n--- Iptal Edilebilir Kayitlar ---\n");
    listele(sys, "active");
    if (sys->waitlist.count > 0) {
        listele(sys, "waitlist");
    }

    if (!satir_oku("Iptal edilecek Rezervasyon ID (vazgecmek icin Enter): ", girdi, sizeof(girdi))) {
        return;
    }
    if (sscanf(girdi, " %c", &fazlalik) != 1) {
        printf("Islem iptal edildi.\n");
        return;
    }
    if (sscanf(girdi, " %d %c", &id, &fazlalik) != 1) {
        printf("Hata: Gecerli bir ID numarasi giriniz.\n");
        return;
    }

    if (!system_cancel_reservation(sys, id, &oto, &oto_var)) {
        printf("Hata: #%d numarali aktif veya bekleyen kayit bulunamadi.\n", id);
    } else {
        printf("[+] Rezervasyon #%d iptal edildi.\n", id);
        if (oto_var) {
            char os[6], oe[6];
            saat_yaz(oto.start_min, os);
            saat_yaz(oto.end_min, oe);
            printf("[+] Otomatik yerlestirme: Bekleme kuyrugundan #%d (Salon %d, %s-%s) aktiflestirildi!\n",
                   oto.id, oto.room_id, os, oe);
        }
    }
}

/* [6] Zamani ilerletme menusu */
static void menu_zaman_ilerlet(BookingSystem* sys) {
    char girdi[64], simdi_s[6], zaman_s[32];
    int hedef_dk, dusen = 0, biten;

    saat_yaz(sys->current_min, simdi_s);
    printf("Yeni saat (SS:DD, su an %s): ", simdi_s);
    fflush(stdout);
    if (!satir_oku(NULL, girdi, sizeof(girdi))) return;
    if (sscanf(girdi, " %31s", zaman_s) != 1) return;

    if (!saat_oku(zaman_s, &hedef_dk)) {
        printf("Hata: Gecersiz saat formati (orn: 11:30).\n");
        return;
    }
    biten = system_advance_time(sys, hedef_dk, &dusen);
    if (biten < 0) {
        printf("Hata: Zaman geri alinamaz veya 24:00'i gecemez.\n");
    } else {
        char s[6];
        saat_yaz(sys->current_min, s);
        printf("[+] Yeni saat: %s | Tamamlanan: %d | Suresi gecen bekleyen: %d\n",
               s, biten, dusen);
    }
}

/* [7] Kayit arama veya salonlar arasi en kisa yol */
static void menu_ara_veya_yol(const BookingSystem* sys) {
    char girdi[64];
    int secim = 0;
    if (!satir_oku("[1] ID ile Rezervasyon Ara   [2] Iki Salon Arasi En Kisa Yol: ",
                   girdi, sizeof(girdi))) {
        return;
    }
    if (sscanf(girdi, " %d", &secim) != 1) return;

    if (secim == 1) {
        int id;
        Reservation r;
        if (!satir_oku("Aranacak Rezervasyon ID: ", girdi, sizeof(girdi)) ||
            sscanf(girdi, " %d", &id) != 1) {
            printf("Hata: Gecerli bir ID giriniz.\n");
            return;
        }
        if (avl_search_by_id(&sys->avl_index, id, &r)) {
            kayit_yazdir(&r);
        } else {
            const WaitNode* w = sys->waitlist.head;
            while (w != NULL && w->res.id != id) w = w->next;
            if (w != NULL) kayit_yazdir(&w->res);
            else           printf("Kayit bulunamadi: #%d\n", id);
        }
    } else if (secim == 2) {
        int kaynak, hedef;
        int dist[MAX_ROOMS], prev[MAX_ROOMS], yol[MAX_ROOMS];
        printf("Kaynak ve hedef salon numaralari (0-%d, orn: 0 3): ", sys->room_count - 1);
        fflush(stdout);
        if (!satir_oku(NULL, girdi, sizeof(girdi)) ||
            sscanf(girdi, " %d %d", &kaynak, &hedef) != 2) {
            printf("Hata: Iki salon numarasi giriniz (orn: 0 3).\n");
            return;
        }
        if (!graph_dijkstra(&sys->room_graph, kaynak, dist, prev) ||
            hedef < 0 || hedef >= sys->room_count || dist[hedef] >= GRAPH_INF) {
            printf("Salon %d ile Salon %d arasinda yol bulunamadi.\n", kaynak, hedef);
        } else {
            int adim = graph_reconstruct_path(prev, kaynak, hedef, yol, MAX_ROOMS);
            int i;
            printf("En kisa yol (maliyet %d): ", dist[hedef]);
            for (i = 0; i < adim; i++) {
                if (i > 0) printf(" -> ");
                printf("Salon %d", yol[i]);
            }
            printf("\n");
        }
    }
}

/* [8] Hizli kaydetme ve dosya islemleri */
static void menu_dosya_islemleri(BookingSystem* sys) {
    char girdi[256], yol[192];
    int secim = 0;

    printf("\n--- Dosya ve Sistem Islemleri ---\n");
    printf("  [1] Hizli Kaydet (kayitlar_cikti.csv ve kayitlar_cikti.json)\n");
    printf("  [2] Ozel Dosya Adiyla Kaydet (CSV veya JSON)\n");
    printf("  [3] CSV'den Rezervasyon Yukle\n");
    printf("  [4] CSV'den Salon Grafi Yukle\n");
    printf("  [5] Sistemi Sifirla\n");
    if (!satir_oku("Seciminiz: ", girdi, sizeof(girdi)) || sscanf(girdi, " %d", &secim) != 1) {
        return;
    }

    if (secim == 1) {
        bool ok_csv = io_save_reservations_csv(sys, "kayitlar_cikti.csv");
        bool ok_json = io_save_reservations_json(sys, "kayitlar_cikti.json");
        if (ok_csv && ok_json) {
            printf("[+] Basariyla kaydedildi: kayitlar_cikti.csv ve kayitlar_cikti.json\n");
        } else {
            printf("Hata: Dosyalar yazilirken sorun olustu.\n");
        }
    } else if (secim == 2) {
        char tur[16];
        if (!satir_oku("Format ve dosya adi (orn: csv sonuc.csv veya json sonuc.json): ",
                       girdi, sizeof(girdi)) ||
            sscanf(girdi, " %15s %191s", tur, yol) != 2) {
            printf("Kullanim: <csv|json> <dosya_adi>\n");
            return;
        }
        if (strcmp(tur, "csv") == 0 && io_save_reservations_csv(sys, yol)) {
            printf("[+] Kaydedildi: %s\n", yol);
        } else if (strcmp(tur, "json") == 0 && io_save_reservations_json(sys, yol)) {
            printf("[+] Kaydedildi: %s\n", yol);
        } else {
            printf("Hata: Format 'csv'/'json' olmali ve dosya yazilabilmelidir.\n");
        }
    } else if (secim == 3) {
        int n;
        if (!satir_oku("Rezervasyon CSV dosyasi [Enter = reservations.csv]: ", girdi, sizeof(girdi))) return;
        if (sscanf(girdi, " %191s", yol) != 1) strcpy(yol, "reservations.csv");
        n = io_load_reservations_csv(sys, yol);
        if (n < 0) printf("Hata: Dosya acilamadi: %s\n", yol);
        else       printf("[+] %d kayit yuklendi: %s\n", n, yol);
    } else if (secim == 4) {
        if (!satir_oku("Salon grafi CSV dosyasi [Enter = rooms.csv]: ", girdi, sizeof(girdi))) return;
        if (sscanf(girdi, " %191s", yol) != 1) strcpy(yol, "rooms.csv");
        if (io_load_rooms_csv(sys, yol)) {
            printf("[+] Salon grafi yuklendi (%d salon): %s\n", sys->room_count, yol);
        } else {
            printf("Hata: Salon dosyasi yuklenemedi: %s\n", yol);
        }
    } else if (secim == 5) {
        int oda_sayisi;
        printf("Yeni salon sayisi (1..%d): ", MAX_ROOMS);
        fflush(stdout);
        if (!satir_oku(NULL, girdi, sizeof(girdi)) ||
            sscanf(girdi, " %d", &oda_sayisi) != 1 ||
            oda_sayisi < 1 || oda_sayisi > MAX_ROOMS) {
            printf("Gecersiz salon sayisi.\n");
            return;
        }
        system_destroy(sys);
        system_init(sys, oda_sayisi);
        printf("[+] Sistem %d salon ile sifirlandi.\n", oda_sayisi);
    }
}

int main(int argc, char* argv[]) {
    BookingSystem sys;
    char satir[256];

    if (!system_init(&sys, VARSAYILAN_SALON_SAYISI)) {
        fprintf(stderr, "Sistem baslatilamadi!\n");
        return 1;
    }

    printf("Salon Rezervasyon Sistemi baslatildi.\n");

    if (argc >= 2) {
        if (io_load_rooms_csv(&sys, argv[1])) {
            printf("[+] Salon grafi yuklendi: %s (%d salon)\n", argv[1], sys.room_count);
        } else {
            printf("[!] Uyari: Salon dosyasi yuklenemedi: %s\n", argv[1]);
        }
        if (argc >= 3) {
            int adet = io_load_reservations_csv(&sys, argv[2]);
            if (adet >= 0) printf("[+] %d rezervasyon yuklendi: %s\n", adet, argv[2]);
            else           printf("[!] Uyari: Rezervasyon dosyasi acilamadi: %s\n", argv[2]);
        }
    } else {
        /* Arguman verilmediyse mevcut klasordeki rooms.csv ve reservations.csv'yi otomatik yukle */
        if (dosya_var_mi("rooms.csv") && io_load_rooms_csv(&sys, "rooms.csv")) {
            printf("[+] Otomatik yuklendi: rooms.csv (%d salon)\n", sys.room_count);
        }
        if (dosya_var_mi("reservations.csv")) {
            int adet = io_load_reservations_csv(&sys, "reservations.csv");
            if (adet >= 0) {
                printf("[+] Otomatik yuklendi: reservations.csv (%d rezervasyon)\n", adet);
            }
        }
    }

    while (1) {
        char komut[32];
        menu_cubugu_yazdir(&sys);
        printf("Seciminiz (0-8 veya komut)> ");
        fflush(stdout);

        if (fgets(satir, sizeof(satir), stdin) == NULL) {
            printf("\n");
            break;
        }

        if (sscanf(satir, " %31s", komut) != 1 || komut[0] == '#') {
            continue;
        }

        /* Numarali menu kisayollari */
        if (strcmp(komut, "0") == 0 || strcmp(komut, "quit") == 0 || strcmp(komut, "exit") == 0) {
            printf("Programdan cikiliyor...\n");
            break;
        } else if (strcmp(komut, "1") == 0) {
            menu_rezervasyon_yap(&sys);
        } else if (strcmp(komut, "2") == 0) {
            menu_listele(&sys);
        } else if (strcmp(komut, "3") == 0) {
            menu_iptal(&sys);
        } else if (strcmp(komut, "4") == 0 || strcmp(komut, "undo") == 0) {
            if (system_undo(&sys)) printf("[+] Son islem geri alindi.\n");
            else                   printf("Geri alinacak islem yok.\n");
        } else if (strcmp(komut, "5") == 0 || strcmp(komut, "redo") == 0) {
            if (system_redo(&sys)) printf("[+] Islem tekrar uygulandi.\n");
            else                   printf("Tekrar uygulanacak islem yok.\n");
        } else if (strcmp(komut, "6") == 0) {
            menu_zaman_ilerlet(&sys);
        } else if (strcmp(komut, "7") == 0) {
            menu_ara_veya_yol(&sys);
        } else if (strcmp(komut, "8") == 0) {
            menu_dosya_islemleri(&sys);
        } else if (strcmp(komut, "h") == 0 || strcmp(komut, "help") == 0) {
            yardim_yazdir();
        }
        /* Dogrudan metin komutlari (geriye donuk tam uyumluluk) */
        else if (strcmp(komut, "status") == 0) {
            char s[6];
            saat_yaz(sys.current_min, s);
            printf("Saat: %s (%d) | Salon: %d | Aktif: %d | Bekleyen: %d | Toplam AVL: %d\n",
                   s, sys.current_min, sys.room_count,
                   sys.itree.size, sys.waitlist.count, sys.avl_index.count);
        } else if (strcmp(komut, "init") == 0) {
            int oda_sayisi;
            if (sscanf(satir, " %*s %d", &oda_sayisi) != 1 || oda_sayisi < 1 || oda_sayisi > MAX_ROOMS) {
                printf("Kullanim: init <1..%d>\n", MAX_ROOMS);
                continue;
            }
            system_destroy(&sys);
            system_init(&sys, oda_sayisi);
            printf("Sistem %d salon ile sifirlandi.\n", oda_sayisi);
        } else if (strcmp(komut, "rooms") == 0) {
            char yol[192];
            if (sscanf(satir, " %*s %191s", yol) != 1) {
                printf("Kullanim: rooms <dosya.csv>\n");
                continue;
            }
            if (io_load_rooms_csv(&sys, yol)) {
                printf("Salon grafi yuklendi (%d salon).\n", sys.room_count);
            } else {
                printf("Hata: Salon dosyasi yuklenemedi.\n");
            }
        } else if (strcmp(komut, "load") == 0) {
            char yol[192];
            int n;
            if (sscanf(satir, " %*s %191s", yol) != 1) {
                printf("Kullanim: load <dosya.csv>\n");
                continue;
            }
            n = io_load_reservations_csv(&sys, yol);
            if (n < 0) printf("Hata: Dosya acilamadi.\n");
            else       printf("%d kayit yuklendi.\n", n);
        } else if (strcmp(komut, "book") == 0) {
            int oda, kul, bas_dk, bit_dk, oncelik = 1;
            char bas_s[32], bit_s[32];
            int okunan = sscanf(satir, " %*s %d %d %31s %31s %d",
                                &oda, &kul, bas_s, bit_s, &oncelik);
            if ((okunan != 4 && okunan != 5) ||
                !saat_oku(bas_s, &bas_dk) || !saat_oku(bit_s, &bit_dk)) {
                printf("Kullanim: book <salon> <kullanici> <baslangic> <bitis> [oncelik]\n");
                continue;
            }
            rezervasyon_uygula(&sys, oda, kul, bas_dk, bit_dk, oncelik, false);
        } else if (strcmp(komut, "cancel") == 0) {
            int id;
            Reservation oto;
            bool oto_var = false;
            if (sscanf(satir, " %*s %d", &id) != 1) {
                printf("Kullanim: cancel <id>\n");
                continue;
            }
            if (!system_cancel_reservation(&sys, id, &oto, &oto_var)) {
                printf("Hata: #%d numarali iptal edilebilir kayit bulunamadi.\n", id);
            } else {
                printf("Rezervasyon #%d iptal edildi.\n", id);
                if (oto_var) {
                    char os[6], oe[6];
                    saat_yaz(oto.start_min, os);
                    saat_yaz(oto.end_min, oe);
                    printf("Otomatik yerlestirme: Bekleme kuyrugundan #%d (Salon %d, %s-%s) aktiflestirildi.\n",
                           oto.id, oto.room_id, os, oe);
                }
            }
        } else if (strcmp(komut, "advance") == 0) {
            char zaman_s[32];
            int hedef_dk, dusen = 0, biten;
            if (sscanf(satir, " %*s %31s", zaman_s) != 1 || !saat_oku(zaman_s, &hedef_dk)) {
                printf("Kullanim: advance <HH:MM>\n");
                continue;
            }
            biten = system_advance_time(&sys, hedef_dk, &dusen);
            if (biten < 0) {
                printf("Hata: Zaman geri alinamaz veya 24:00'i gecemez.\n");
            } else {
                char s[6];
                saat_yaz(sys.current_min, s);
                printf("Yeni saat: %s | Tamamlanan: %d | Suresi gecen bekleyen: %d\n",
                       s, biten, dusen);
            }
        } else if (strcmp(komut, "list") == 0) {
            char arg[32];
            if (sscanf(satir, " %*s %31s", arg) == 1) listele(&sys, arg);
            else                                      listele(&sys, "all");
        } else if (strcmp(komut, "find") == 0) {
            int id;
            Reservation r;
            if (sscanf(satir, " %*s %d", &id) != 1) {
                printf("Kullanim: find <id>\n");
                continue;
            }
            if (avl_search_by_id(&sys.avl_index, id, &r)) {
                kayit_yazdir(&r);
            } else {
                const WaitNode* w = sys.waitlist.head;
                while (w != NULL && w->res.id != id) w = w->next;
                if (w != NULL) kayit_yazdir(&w->res);
                else           printf("Kayit bulunamadi: #%d\n", id);
            }
        } else if (strcmp(komut, "path") == 0) {
            int kaynak, hedef;
            int dist[MAX_ROOMS], prev[MAX_ROOMS], yol[MAX_ROOMS];
            if (sscanf(satir, " %*s %d %d", &kaynak, &hedef) != 2) {
                printf("Kullanim: path <kaynak_salon> <hedef_salon>\n");
                continue;
            }
            if (!graph_dijkstra(&sys.room_graph, kaynak, dist, prev) ||
                hedef < 0 || hedef >= sys.room_count || dist[hedef] >= GRAPH_INF) {
                printf("Salon %d ile Salon %d arasinda yol bulunamadi.\n", kaynak, hedef);
            } else {
                int adim = graph_reconstruct_path(prev, kaynak, hedef, yol, MAX_ROOMS);
                int i;
                printf("En kisa yol (maliyet %d): ", dist[hedef]);
                for (i = 0; i < adim; i++) {
                    if (i > 0) printf(" -> ");
                    printf("Salon %d", yol[i]);
                }
                printf("\n");
            }
        } else if (strcmp(komut, "save") == 0) {
            char tur[16], yol[192];
            bool ok = false;
            if (sscanf(satir, " %*s %15s %191s", tur, yol) != 2) {
                printf("Kullanim: save <csv|json> <dosya>\n");
                continue;
            }
            if (strcmp(tur, "csv") == 0)       ok = io_save_reservations_csv(&sys, yol);
            else if (strcmp(tur, "json") == 0) ok = io_save_reservations_json(&sys, yol);
            else {
                printf("Format 'csv' veya 'json' olmalidir.\n");
                continue;
            }
            if (ok) printf("Kaydedildi: %s\n", yol);
            else    printf("Hata: Dosya yazilamadi.\n");
        } else {
            printf("Bilinmeyen secim/komut: %s (0-8 arasi sayi veya 'h' yazabilirsiniz)\n", komut);
        }
    }

    system_destroy(&sys);
    return 0;
}
