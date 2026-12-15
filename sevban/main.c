/*
 * main.c
 * Kisi 3 - Basitlestirilmis Menulu & Komut Satiri Arayuzu (CLI)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <io.h>
#define STDOUT_TERM_MI() _isatty(1)
#else
#include <unistd.h>
#define STDOUT_TERM_MI() isatty(1)
#endif

#include "kisi3_sozlesme.h"
#include "salon_paneli.h"   /* [GUI] gorsel salon paneli + GUI koprusu (Kisi 2) */

/* [GUI] Hata mesajini hem cmd'ye yazar hem de GUI penceresinde kirmizi gosterir */
#define HATA_YAZ(...) do {                                   \
        char hata_metni_[260];                               \
        snprintf(hata_metni_, sizeof(hata_metni_), __VA_ARGS__); \
        printf("Hata: %s", hata_metni_);                 \
        panel_gui_bilgi("hata", hata_metni_);                \
    } while (0)

#define VARSAYILAN_SALON_SAYISI 4
#define VARSAYILAN_KULLANICI_ID 100
#define VARSAYILAN_ONCELIK      1
#define MAX_ONERI               5

/* Konsol renk kodlari (sadece terminal ciktisinda aktif olur) */
static bool g_renk_aktif = false;

#define RENK_SIFIR  (g_renk_aktif ? "\033[0m"    : "")
#define RENK_KALIN  (g_renk_aktif ? "\033[1m"    : "")
#define RENK_SOLUK  (g_renk_aktif ? "\033[2m"    : "")
#define RENK_YESIL  (g_renk_aktif ? "\033[1;32m" : "")
#define RENK_SARI   (g_renk_aktif ? "\033[1;33m" : "")
#define RENK_KIRMIZI (g_renk_aktif ? "\033[1;31m" : "")
#define RENK_MAVI   (g_renk_aktif ? "\033[1;36m" : "")

static void konsol_renk_hazirla(void) {
    if (STDOUT_TERM_MI()) {
#ifdef _WIN32
        /* Windows cmd.exe uzerinde ANSI renk destegini etkinlestirir */
        system("");
#endif
        g_renk_aktif = true;
    }
    panel_konsol_hazirla(g_renk_aktif);   /* [GUI] */
}

static const char* durum_renk(ReservationStatus st) {
    switch (st) {
        case STATUS_ACTIVE:    return RENK_YESIL;
        case STATUS_PENDING:   return RENK_SARI;
        case STATUS_COMPLETED: return RENK_MAVI;
        case STATUS_CANCELLED: return RENK_KIRMIZI;
        default:               return RENK_SIFIR;
    }
}

static const char* durum_str(ReservationStatus st) {
    switch (st) {
        case STATUS_PENDING:   return "YEDEK LISTEDE";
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
    const char* ad = panel_kullanici_adi(r->user_id);   /* [GUI] numara yerine isim */
    int bosluk = 16 - panel_gorunen_genislik(ad);
    saat_yaz(r->start_min, bas);
    saat_yaz(r->end_min, bit);
    printf("  ID: %-3d | Salon: %-2d | Kullanici: %s%*s | %s - %s | Oncelik Puani: %-2d | %s%s%s\n",
           r->id, r->room_id, ad, bosluk > 0 ? bosluk : 0, "", bas, bit, r->priority,
           durum_renk(r->status), durum_str(r->status), RENK_SIFIR);
}

static void menu_cubugu_yazdir(const BookingSystem* sys) {
    /* [GUI] Menu satirlari once tampona yazilir; salon_paneli.c istenirse
     * konsol haritasini bunlarin yanina koyar ("panel" komutu). */
    char s[6];
    char satir[11][256];
    const char* satirlar[11];
    int i, n = 0;

    saat_yaz(sys->current_min, s);
    snprintf(satir[n++], 256, "%s", "");
    snprintf(satir[n++], 256, "%s=====================================================================%s",
             RENK_MAVI, RENK_SIFIR);
    snprintf(satir[n++], 256, " [1] Rezervasyon Yap   [2] Listele            [3] Rezervasyon Iptal");
    snprintf(satir[n++], 256, " [4] Geri Al (Undo)    [5] Ileri Al (Redo)    [6] Zamani Ilerlet");
    snprintf(satir[n++], 256, " [7] Ara / Salon Yolu  [8] Kaydet / Dosyalar  [9] Takvim / Yapilar");
    snprintf(satir[n++], 256, " [0] Cikis             [h] Yardim             [s] Salon Sec (GUI)");
    snprintf(satir[n++], 256, "---------------------------------------------------------------------");
    if (panel_secili_salon() >= 0) {
        snprintf(satir[n++], 256, " Saat: %s%s%s | Salon: 0..%d | Aktif: %s%d%s | Yedek: %s%d%s | Secili: S%d",
                 RENK_KALIN, s, RENK_SIFIR, sys->room_count - 1,
                 RENK_YESIL, sys->itree.size, RENK_SIFIR,
                 RENK_SARI, sys->waitlist.count, RENK_SIFIR, panel_secili_salon());
    } else {
        snprintf(satir[n++], 256, " Saat: %s%s%s | Salon: 0..%d | Aktif: %s%d%s | Yedek: %s%d%s",
                 RENK_KALIN, s, RENK_SIFIR, sys->room_count - 1,
                 RENK_YESIL, sys->itree.size, RENK_SIFIR,
                 RENK_SARI, sys->waitlist.count, RENK_SIFIR);
    }
    snprintf(satir[n++], 256, "%s=====================================================================%s",
             RENK_MAVI, RENK_SIFIR);

    for (i = 0; i < n; i++) satirlar[i] = satir[i];
    panel_menu_ile_yazdir(sys, satirlar, n);
}

static void yardim_yazdir(void) {
    printf("\n--- Gelismis Komut Listesi (Menuye ek olarak dogrudan yazabilirsiniz) ---\n");
    printf("  help                                      Komut listesini gosterir\n");
    printf("  status                                    Sistem durumunu gosterir\n");
    printf("  takvim                                    Gorsel salon zaman cizelgesini gosterir\n");
    printf("  yapilar                                   Bellekteki veri yapilarini (Heap/Kuyruk/Stack/Graf) gosterir\n");
    printf("  init <salon_sayisi>                       Sistemi sifirlar\n");
    printf("  rooms <dosya.csv>                         Salon komsuluk grafini yukler\n");
    printf("  load <dosya.csv>                          CSV'den rezervasyon yukler\n");
    printf("  book <salon> <ad> <bas> <bit> [puan]      Yeni rezervasyon (orn: book 0 Ayse 09:30 11:00 2)\n");
    printf("  cancel <id>                               Rezervasyon iptali\n");
    printf("  advance <HH:MM>                           Simule zamani ilerletir (orn: advance 11:00)\n");
    printf("  undo / redo                               Son islemi geri alir / tekrar uygular\n");
    printf("  list [all | active | waitlist]            Kayitlari listeler\n");
    printf("  find <id>                                 ID ile kayit arar\n");
    printf("  path <kaynak> <hedef>                     Salonlar arasi en kisa yolu bulur\n");
    printf("  save <csv|json> <dosya>                   Kayitlari dosyaya yazar\n");
    printf("  s <salon>                                 [GUI] Salonu secer, salon kartini gosterir (s = secimi kaldir)\n");
    printf("  panel [ascii | utf8]                      [GUI] Menunun yanindaki konsol haritasini acar/kapatir\n");
    printf("  quit                                      Programdan cikar\n");
    printf("  (GUI penceresi: salon_gui.html - cmd'de yazdiginiz her komut orada fosforla isaretlenir)\n");
}

static void listele(const BookingSystem* sys, const char* filtre) {
    int toplam, n, k, i;
    char gui_mod[24];
    snprintf(gui_mod, sizeof(gui_mod), "liste-%s", filtre ? filtre : "all");
    panel_gui_mod(gui_mod);   /* [GUI] listelenen kayitlari pencerede isaretle */
    Reservation* dizi;
    const WaitNode* w;
    bool sadece_aktif = (filtre != NULL && strcmp(filtre, "active") == 0);

    if (filtre != NULL && strcmp(filtre, "waitlist") == 0) {
        if (sys->waitlist.count == 0) {
            printf("Yedek sirasi bos.\n");
            return;
        }
        printf("Yedek Sirasi (%d kayit):\n", sys->waitlist.count);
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
        printf("\n[!] Salon %d (%s - %s) dolu! Talep #%d yedek sirasina eklendi.\n",
               oda, bas_s, bit_s, yeni_id);

        if (oneri_sayisi > 0) {
            panel_gui_oneriler(oneriler, oneri_sayisi);   /* [GUI] onerileri pencerede goster */
            if (etkilesimli_oneri) panel_gui_ara_yaz(sys);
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
                printf("Onerilerden birini hemen onaylamak icin numarasini girin (1-%d, yedek sirasinda kalmak icin Enter): ",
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
                        printf("[!] Oneri uygulanamadi, talep yedek sirasinda kaldi.\n");
                    }
                } else {
                    printf("Talep #%d yedek sirasinda birakildi.\n", yeni_id);
                }
            }
        }
    } else {
        panel_gui_bilgi("hata", "Talep reddedildi: salon numarasi veya saat araligi gecersiz");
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

    if (panel_secili_salon() >= 0) {
        /* [GUI] "s" ile salon secildiyse Enter o salonu kullanir */
        printf("1) Salon numarasi (0-%d, Enter = secili Salon %d, vazgecmek icin q): ",
               sys->room_count - 1, panel_secili_salon());
    } else {
        printf("1) Salon numarasi (0-%d, vazgecmek icin Enter): ", sys->room_count - 1);
    }
    fflush(stdout);
    if (!satir_oku(NULL, girdi, sizeof(girdi))) return;
    if (sscanf(girdi, " %c", &fazlalik) != 1) {
        if (panel_secili_salon() < 0) {
            printf("Islem iptal edildi.\n");
            return;
        }
        snprintf(girdi, sizeof(girdi), "%d", panel_secili_salon());
        fazlalik = '0';
    }
    if (fazlalik == 'q' || fazlalik == 'Q') {
        printf("Islem iptal edildi.\n");
        return;
    }
    if (sscanf(girdi, " %d %c", &oda, &fazlalik) != 1 || oda < 0 || oda >= sys->room_count) {
        HATA_YAZ("Salon numarasi 0 ile %d arasinda olmalidir.\n", sys->room_count - 1);
        return;
    }
    panel_gui_taslak(sys, oda, -1, -1);   /* [GUI] secilen salonu pencerede hafifce isaretle */

    if (!satir_oku("2) Saat araligi (orn: 13:00 14:30 veya sadece baslangic): ", girdi, sizeof(girdi))) {
        return;
    }
    saat_sonuc = saat_araligi_coz(girdi, &bas_dk, &bit_dk);
    if (saat_sonuc == 1) {
        char bit_girdi[64];
        if (!satir_oku("   Bitis saati (orn: 14:30): ", bit_girdi, sizeof(bit_girdi)) ||
            !saat_oku(bit_girdi, &bit_dk)) {
            HATA_YAZ("Gecersiz bitis saati.\n");
            return;
        }
    } else if (saat_sonuc == 0) {
        HATA_YAZ("Saat formati SS:DD olmalidir (orn: 09:30 11:00).\n");
        return;
    }

    if (!interval_is_valid(bas_dk, bit_dk) || bas_dk < sys->current_min) {
        HATA_YAZ("Baslangic saati (%s ve sonrasi) bitis saatinden kucuk olmalidir.\n", simdi_s);
        return;
    }
    panel_gui_taslak(sys, oda, bas_dk, bit_dk);   /* [GUI] saat araligini cizelgede on izle */

    /* [GUI] Kullanici artik numara degil ADINI yazar; numarayi sistem verir (salon_paneli.c) */
    printf("3) Kullanici adi [Enter = Misafir]: ");
    fflush(stdout);
    if (!satir_oku(NULL, girdi, sizeof(girdi))) return;
    panel_girdi_utf8(girdi, sizeof(girdi));
    if (sscanf(girdi, " %c", &fazlalik) == 1) {
        kul = panel_kullanici_id(sys, girdi);
        if (kul < 0) {
            HATA_YAZ("Gecersiz kullanici adi.\n");
            return;
        }
    } else {
        kul = panel_kullanici_id(sys, "Misafir");
    }

    printf("4) Oncelik puani (buyuk = once) [Enter = %d]: ", VARSAYILAN_ONCELIK);
    fflush(stdout);
    if (!satir_oku(NULL, girdi, sizeof(girdi))) return;
    if (sscanf(girdi, " %c", &fazlalik) == 1) {
        int puan;
        if (sscanf(girdi, " %d %c", &puan, &fazlalik) != 1) {
            HATA_YAZ("Oncelik puani sayi olmalidir.\n");
            return;
        }
        oncelik = puan;
    }

    rezervasyon_uygula(sys, oda, kul, bas_dk, bit_dk, oncelik, true);
}

/* [2] Kolay listeleme menusu */
static void menu_listele(const BookingSystem* sys) {
    char girdi[64];
    char sec = '\0';
    if (!satir_oku("Filtre [Enter = Tumu | 1 = Sadece Aktif | 2 = Yedek Sirasi]: ",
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
    panel_gui_mod("iptal-sec");   /* [GUI] iptal edilebilir kayitlari isaretle, secimi bekle */
    panel_gui_ara_yaz(sys);

    if (!satir_oku("Iptal edilecek Rezervasyon ID (vazgecmek icin Enter): ", girdi, sizeof(girdi))) {
        return;
    }
    if (sscanf(girdi, " %c", &fazlalik) != 1) {
        printf("Islem iptal edildi.\n");
        return;
    }
    if (sscanf(girdi, " %d %c", &id, &fazlalik) != 1) {
        HATA_YAZ("Gecerli bir ID numarasi giriniz.\n");
        return;
    }

    if (!system_cancel_reservation(sys, id, &oto, &oto_var)) {
        HATA_YAZ("#%d numarali aktif veya yedek sirasindaki kayit bulunamadi.\n", id);
    } else {
        printf("[+] Rezervasyon #%d iptal edildi.\n", id);
        if (oto_var) {
            char os[6], oe[6];
            saat_yaz(oto.start_min, os);
            saat_yaz(oto.end_min, oe);
            printf("[+] Otomatik yerlestirme: Yedek sirasindan #%d (Salon %d, %s-%s) aktiflestirildi!\n",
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
        HATA_YAZ("Gecersiz saat formati (orn: 11:30).\n");
        return;
    }
    biten = system_advance_time(sys, hedef_dk, &dusen);
    if (biten < 0) {
        HATA_YAZ("Zaman geri alinamaz veya 24:00'i gecemez.\n");
    } else {
        char s[6];
        saat_yaz(sys->current_min, s);
        printf("[+] Yeni saat: %s | Tamamlanan: %d | Suresi gecen yedek: %d\n",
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
            HATA_YAZ("Gecerli bir ID giriniz.\n");
            return;
        }
        panel_gui_vurgu_kayit(id);   /* [GUI] */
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
            HATA_YAZ("Iki salon numarasi giriniz (orn: 0 3).\n");
            return;
        }
        if (!graph_dijkstra(&sys->room_graph, kaynak, dist, prev) ||
            hedef < 0 || hedef >= sys->room_count || dist[hedef] >= GRAPH_INF) {
            printf("Salon %d ile Salon %d arasinda yol bulunamadi.\n", kaynak, hedef);
        } else {
            int adim = graph_reconstruct_path(prev, kaynak, hedef, yol, MAX_ROOMS);
            int i;
            panel_yol_kaydet(yol, adim, dist[hedef]);   /* [GUI] yolu fosforla */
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
            panel_gui_bilgi("kaydet", "kayitlar_cikti.csv ve kayitlar_cikti.json");
        } else {
            HATA_YAZ("Dosyalar yazilirken sorun olustu.\n");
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
            panel_gui_bilgi("kaydet", yol);
        } else if (strcmp(tur, "json") == 0 && io_save_reservations_json(sys, yol)) {
            printf("[+] Kaydedildi: %s\n", yol);
            panel_gui_bilgi("kaydet", yol);
        } else {
            HATA_YAZ("Format 'csv'/'json' olmali ve dosya yazilabilmelidir.\n");
        }
    } else if (secim == 3) {
        int n;
        if (!satir_oku("Rezervasyon CSV dosyasi [Enter = reservations.csv]: ", girdi, sizeof(girdi))) return;
        if (sscanf(girdi, " %191s", yol) != 1) strcpy(yol, "reservations.csv");
        n = io_load_reservations_csv(sys, yol);
        if (n < 0) HATA_YAZ("Dosya acilamadi: %s\n", yol);
        else       printf("[+] %d kayit yuklendi: %s\n", n, yol);
    } else if (secim == 4) {
        if (!satir_oku("Salon grafi CSV dosyasi [Enter = rooms.csv]: ", girdi, sizeof(girdi))) return;
        if (sscanf(girdi, " %191s", yol) != 1) strcpy(yol, "rooms.csv");
        if (io_load_rooms_csv(sys, yol)) {
            printf("[+] Salon grafi yuklendi (%d salon): %s\n", sys->room_count, yol);
        } else {
            HATA_YAZ("Salon dosyasi yuklenemedi: %s\n", yol);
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

/* [9A] Gorsel Salon Zaman Cizelgesi (her 15 dk = 2 karakter) */
static void gorsel_takvim_yazdir(const BookingSystem* sys) {
    int bas_saat = 8;
    int bit_saat = 17;
    int avl_adet = sys->avl_index.count;
    Reservation* kayitlar = NULL;
    int n = 0, i, oda, s;
    char simdi_s[6];

    if (avl_adet > 0) {
        kayitlar = (Reservation*)malloc(sizeof(Reservation) * (size_t)avl_adet);
        if (kayitlar != NULL) {
            n = avl_export_inorder(&sys->avl_index, kayitlar, avl_adet);
        }
    }

    /* aktif veya tamamlanmis kayitlar 08:00-17:00 disindaysa pencereyi genislet */
    for (i = 0; i < n; i++) {
        if (kayitlar[i].status == STATUS_ACTIVE || kayitlar[i].status == STATUS_COMPLETED) {
            int rs = kayitlar[i].start_min / 60;
            int re = (kayitlar[i].end_min + 59) / 60;
            if (rs < bas_saat) bas_saat = rs;
            if (re > bit_saat) bit_saat = re;
        }
    }
    if (bit_saat - bas_saat > 12) {
        /* konsol satirina sigmasi icin en fazla 12 saatlik dilim goster */
        bit_saat = bas_saat + 12;
        if (bit_saat > 24) {
            bit_saat = 24;
            bas_saat = 12;
        }
    }

    saat_yaz(sys->current_min, simdi_s);
    printf("\n%s=== GUNLUK SALON ZAMAN CIZELGESI (%02d:00 - %02d:00 | Saat: %s) ===%s\n",
           RENK_MAVI, bas_saat, bit_saat, simdi_s, RENK_SIFIR);

    printf("Saat     ");
    for (s = bas_saat; s < bit_saat; s++) {
        printf("%02d:00   ", s);
    }
    printf("%02d:00\n         ", bit_saat);
    for (s = bas_saat; s < bit_saat; s++) {
        printf("|-------");
    }
    printf("|\n");

    for (oda = 0; oda < sys->room_count; oda++) {
        int pencere_bas = bas_saat * 60;
        int toplam_dilim = (bit_saat - bas_saat) * 4; /* 15 dk'lik dilimler */
        int dilim = 0;

        printf("Salon %-2d ", oda);
        while (dilim < toplam_dilim) {
            int dk_bas = pencere_bas + dilim * 15;
            int dk_bit = dk_bas + 15;
            const Reservation* bulunan = NULL;

            for (i = 0; i < n; i++) {
                if (kayitlar[i].room_id == oda &&
                    (kayitlar[i].status == STATUS_ACTIVE || kayitlar[i].status == STATUS_COMPLETED) &&
                    intervals_overlap(kayitlar[i].start_min, kayitlar[i].end_min, dk_bas, dk_bit)) {
                    bulunan = &kayitlar[i];
                    break;
                }
            }

            if (bulunan == NULL) {
                printf("%s..%s", RENK_SOLUK, RENK_SIFIR);
                dilim++;
            } else {
                /* ayni kaydin kapladigi ardisik dilimleri tek blok olarak ciz */
                int uzunluk_dilim = 0;
                while (dilim + uzunluk_dilim < toplam_dilim) {
                    int b1 = pencere_bas + (dilim + uzunluk_dilim) * 15;
                    int b2 = b1 + 15;
                    if (!intervals_overlap(bulunan->start_min, bulunan->end_min, b1, b2)) break;
                    uzunluk_dilim++;
                }

                {
                    int genislik = uzunluk_dilim * 2;
                    char etiket[16];
                    int etiket_boy, sol_dolgu, k;
                    const char* renk = (bulunan->status == STATUS_ACTIVE) ? RENK_YESIL : RENK_MAVI;

                    snprintf(etiket, sizeof(etiket), "#%d", bulunan->id);
                    etiket_boy = (int)strlen(etiket);

                    printf("%s", renk);
                    if (genislik <= 2) {
                        printf("##");
                    } else if (genislik < etiket_boy + 2) {
                        putchar('[');
                        for (k = 0; k < genislik - 2; k++) putchar('=');
                        putchar(']');
                    } else {
                        int ic_alan = genislik - 2;
                        sol_dolgu = (ic_alan - etiket_boy) / 2;
                        putchar('[');
                        for (k = 0; k < sol_dolgu; k++) putchar('=');
                        printf("%s", etiket);
                        for (k = sol_dolgu + etiket_boy; k < ic_alan; k++) putchar('=');
                        putchar(']');
                    }
                    printf("%s", RENK_SIFIR);
                }
                dilim += uzunluk_dilim;
            }
        }
        printf("\n");
    }

    printf("Aciklama : %s[==#ID==]%s Aktif   %s[==#ID==]%s Tamamlanan   %s..%s Bos (15 dk)\n",
           RENK_YESIL, RENK_SIFIR, RENK_MAVI, RENK_SIFIR, RENK_SOLUK, RENK_SIFIR);

    if (sys->waitlist.count > 0) {
        const WaitNode* w;
        printf("Yedek    : ");
        for (w = sys->waitlist.head; w != NULL; w = w->next) {
            char bs[6], es[6];
            saat_yaz(w->res.start_min, bs);
            saat_yaz(w->res.end_min, es);
            printf("%s[#%d Salon:%d %s-%s Puan:%d]%s ",
                   RENK_SARI, w->res.id, w->res.room_id, bs, es, w->res.priority, RENK_SIFIR);
        }
        printf("\n");
    }

    free(kayitlar);
}

static const char* islem_tipi_str(ActionType t) {
    switch (t) {
        case ACTION_CREATE:          return "CREATE";
        case ACTION_CANCEL:          return "CANCEL";
        case ACTION_AUTO_RESCHEDULE: return "AUTO_RESCHEDULE";
        default:                     return "UNKNOWN";
    }
}

/* [9B] Bellekteki Veri Yapilarinin Canli Gorunumu */
static void veri_yapilari_yazdir(const BookingSystem* sys) {
    int i, r, c;

    printf("\n%s=== CANLI VERI YAPILARI GORUNUMU ===%s\n", RENK_MAVI, RENK_SIFIR);

    /* 1. AVL Agaci (ID Sirali Inorder Cikti) */
    printf("\n%s1) AVL Agaci (Ana Kayit Deposu - %d dugum, Inorder ID Sirasi):%s\n   ",
           RENK_KALIN, sys->avl_index.count, RENK_SIFIR);
    if (sys->avl_index.count == 0) {
        printf("(bos)\n");
    } else {
        Reservation* dizi = (Reservation*)malloc(sizeof(Reservation) * (size_t)sys->avl_index.count);
        if (dizi != NULL) {
            int n = avl_export_inorder(&sys->avl_index, dizi, sys->avl_index.count);
            for (i = 0; i < n; i++) {
                if (i > 0) printf(" -> ");
                printf("%s[#%d %s]%s",
                       durum_renk(dizi[i].status), dizi[i].id, durum_str(dizi[i].status), RENK_SIFIR);
            }
            printf("\n");
            free(dizi);
        }
    }

    /* 2. Min-Heap (En erken biten aktif kayitlar) */
    printf("\n%s2) Min-Heap (Aktif Bitis Sirasi - Boyut: %d / Kapasite: %d):%s\n",
           RENK_KALIN, sys->active_heap.size, sys->active_heap.capacity, RENK_SIFIR);
    if (sys->active_heap.size == 0) {
        printf("   (bos)\n");
    } else {
        for (i = 0; i < sys->active_heap.size; i++) {
            const Reservation* hr = &sys->active_heap.data[i];
            char bs[6], es[6];
            saat_yaz(hr->start_min, bs);
            saat_yaz(hr->end_min, es);
            if (i == 0) {
                printf("   KOK  [0] : %s#%d%s (Salon %d, %s-%s)  <-- ilk bitecek toplanti\n",
                       RENK_YESIL, hr->id, RENK_SIFIR, hr->room_id, bs, es);
            } else {
                printf("   Dugum[%d] : #%d (Salon %d, %s-%s)  [ebeveyn: %d]\n",
                       i, hr->id, hr->room_id, bs, es, (i - 1) / 2);
            }
        }
    }

    /* 3. WaitQueue (Oncelikli Bagli Liste) */
    printf("\n%s3) WaitQueue (Oncelikli Bagli Liste - %d dugum):%s\n   HEAD -> ",
           RENK_KALIN, sys->waitlist.count, RENK_SIFIR);
    if (sys->waitlist.head == NULL) {
        printf("NULL\n");
    } else {
        const WaitNode* w;
        for (w = sys->waitlist.head; w != NULL; w = w->next) {
            char bs[6], es[6];
            saat_yaz(w->res.start_min, bs);
            saat_yaz(w->res.end_min, es);
            printf("%s[#%d | S:%d | %s-%s | Puan:%d]%s -> ",
                   RENK_SARI, w->res.id, w->res.room_id, bs, es, w->res.priority, RENK_SIFIR);
        }
        printf("NULL (TAIL: #%d)\n", sys->waitlist.tail->res.id);
    }

    /* 4. Undo / Redo Stack */
    printf("\n%s4) ActionStack (Undo: %d kayit | Redo: %d kayit):%s\n",
           RENK_KALIN, sys->undo_stack.top + 1, sys->redo_stack.top + 1, RENK_SIFIR);
    if (sys->undo_stack.top < 0) {
        printf("   Undo yigini bos.\n");
    } else {
        int alt_sinir = (sys->undo_stack.top >= 5) ? (sys->undo_stack.top - 4) : 0;
        for (i = sys->undo_stack.top; i >= alt_sinir; i--) {
            const HistoryAction* a = &sys->undo_stack.items[i];
            printf("   %s[%d] Grup:%-2d | %-15s | #%d (%s -> %s)\n",
                   (i == sys->undo_stack.top) ? "TOP -> " : "       ",
                   i, a->group_id, islem_tipi_str(a->type), a->after_state.id,
                   durum_str(a->before_state.status), durum_str(a->after_state.status));
        }
    }

    /* 5. RoomGraph Komsuluk Matrisi */
    if (sys->room_count <= 12) {
        printf("\n%s5) RoomGraph (Komsuluk Matrisi - %d Salon):%s\n      ",
               RENK_KALIN, sys->room_count, RENK_SIFIR);
        for (c = 0; c < sys->room_count; c++) {
            printf("  S%-2d", c);
        }
        printf("\n");
        for (r = 0; r < sys->room_count; r++) {
            printf("   S%-2d", r);
            for (c = 0; c < sys->room_count; c++) {
                if (r == c) {
                    printf("    0");
                } else if (sys->room_graph.adj_weight[r][c] > 0) {
                    printf(" %4d", sys->room_graph.adj_weight[r][c]);
                } else {
                    printf("   --");
                }
            }
            printf("\n");
        }
    }
}

static void menu_gorsel_gorunum(const BookingSystem* sys) {
    char girdi[64];
    char sec = '\0';
    if (!satir_oku("Gorunum [Enter = Tumu | 1 = Salon Takvimi | 2 = Veri Yapilari]: ",
                   girdi, sizeof(girdi))) {
        return;
    }
    if (sscanf(girdi, " %c", &sec) != 1) {
        gorsel_takvim_yazdir(sys);
        veri_yapilari_yazdir(sys);
    } else if (sec == '1') {
        gorsel_takvim_yazdir(sys);
    } else if (sec == '2') {
        veri_yapilari_yazdir(sys);
    } else {
        gorsel_takvim_yazdir(sys);
        veri_yapilari_yazdir(sys);
    }
}

int main(int argc, char* argv[]) {
    BookingSystem sys;
    char satir[256];
    char son_komut[256] = "(program baslatildi)";   /* [GUI] */
    bool gui_bekliyor = true;                         /* [GUI] */

    konsol_renk_hazirla();

    if (!system_init(&sys, VARSAYILAN_SALON_SAYISI)) {
        fprintf(stderr, "Sistem baslatilamadi!\n");
        return 1;
    }

    printf("Salon Rezervasyon Sistemi baslatildi.\n");
    panel_kullanicilari_yukle(KULLANICI_DOSYASI);   /* [GUI] isim <-> numara defteri */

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
        /* [GUI] Son komuttan sonra durumu GUI dosyasina yaz (bos satirlarda yazmaz) */
        if (gui_bekliyor) {
            panel_gui_yaz(&sys, son_komut);
            gui_bekliyor = false;
        }
        menu_cubugu_yazdir(&sys);
        printf("Seciminiz (0-9 veya komut)> ");
        fflush(stdout);

        if (fgets(satir, sizeof(satir), stdin) == NULL) {
            printf("\n");
            break;
        }

        if (sscanf(satir, " %31s", komut) != 1 || komut[0] == '#') {
            continue;
        }
        /* [GUI] GUI'de gosterilecek komut metni (satir sonu atilir) */
        snprintf(son_komut, sizeof(son_komut), "%s", satir);
        son_komut[strcspn(son_komut, "\r\n")] = '\0';
        gui_bekliyor = true;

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
        } else if (strcmp(komut, "9") == 0) {
            menu_gorsel_gorunum(&sys);
        } else if (strcmp(komut, "takvim") == 0) {
            gorsel_takvim_yazdir(&sys);
        } else if (strcmp(komut, "yapilar") == 0) {
            veri_yapilari_yazdir(&sys);
        } else if (strcmp(komut, "h") == 0 || strcmp(komut, "help") == 0) {
            yardim_yazdir();
        } else if (strcmp(komut, "s") == 0 || strcmp(komut, "sec") == 0) {
            /* [GUI] salon secimi: "s 2" -> Salon 2 karti; sadece "s" -> sor */
            int no;
            if (sscanf(satir, " %*s %d", &no) != 1) {
                char girdi[64];
                printf("Salon numarasi (0-%d, Enter = secimi kaldir): ", sys.room_count - 1);
                fflush(stdout);
                if (fgets(girdi, sizeof(girdi), stdin) == NULL || sscanf(girdi, " %d", &no) != 1) {
                    no = -1;
                }
            }
            panel_salon_sec(&sys, no);
        } else if (strcmp(komut, "panel") == 0) {
            char arg[16] = "";
            sscanf(satir, " %*s %15s", arg);
            panel_komutu(arg);
        }
        /* Dogrudan metin komutlari (geriye donuk tam uyumluluk) */
        else if (strcmp(komut, "status") == 0) {
            char s[6];
            saat_yaz(sys.current_min, s);
            printf("Saat: %s (%d) | Salon: %d | Aktif: %d | Yedek: %d | Toplam AVL: %d\n",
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
                HATA_YAZ("Salon dosyasi yuklenemedi.\n");
            }
        } else if (strcmp(komut, "load") == 0) {
            char yol[192];
            int n;
            if (sscanf(satir, " %*s %191s", yol) != 1) {
                printf("Kullanim: load <dosya.csv>\n");
                continue;
            }
            n = io_load_reservations_csv(&sys, yol);
            if (n < 0) HATA_YAZ("Dosya acilamadi.\n");
            else       printf("%d kayit yuklendi.\n", n);
        } else if (strcmp(komut, "book") == 0) {
            int oda, kul, bas_dk, bit_dk, oncelik = 1;
            char bas_s[32], bit_s[32], kul_s[48];
            int okunan = sscanf(satir, " %*s %d %47s %31s %31s %d",
                                &oda, kul_s, bas_s, bit_s, &oncelik);
            /* [GUI] kullanici numara ya da tek kelimelik isim olabilir: book 0 Ayse 09:30 11:00 2 */
            if (okunan >= 2) {
                char* son;
                long sayi = strtol(kul_s, &son, 10);
                panel_girdi_utf8(kul_s, sizeof(kul_s));
                kul = (*son == '\0') ? (int)sayi : panel_kullanici_id(&sys, kul_s);
            }
            if ((okunan != 4 && okunan != 5) ||
                !saat_oku(bas_s, &bas_dk) || !saat_oku(bit_s, &bit_dk)) {
                printf("Kullanim: book <salon> <kullanici_adi> <baslangic> <bitis> [oncelik_puani]\n");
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
                HATA_YAZ("#%d numarali iptal edilebilir kayit bulunamadi.\n", id);
            } else {
                printf("Rezervasyon #%d iptal edildi.\n", id);
                if (oto_var) {
                    char os[6], oe[6];
                    saat_yaz(oto.start_min, os);
                    saat_yaz(oto.end_min, oe);
                    printf("Otomatik yerlestirme: Yedek sirasindan #%d (Salon %d, %s-%s) aktiflestirildi.\n",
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
                HATA_YAZ("Zaman geri alinamaz veya 24:00'i gecemez.\n");
            } else {
                char s[6];
                saat_yaz(sys.current_min, s);
                printf("Yeni saat: %s | Tamamlanan: %d | Suresi gecen yedek: %d\n",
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
            panel_gui_vurgu_kayit(id);   /* [GUI] */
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
                panel_yol_kaydet(yol, adim, dist[hedef]);   /* [GUI] yolu fosforla */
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
            if (ok) { printf("Kaydedildi: %s\n", yol); panel_gui_bilgi("kaydet", yol); }
            else    HATA_YAZ("Dosya yazilamadi.\n");
        } else {
            printf("Bilinmeyen secim/komut: %s (0-9 arasi sayi veya 'h' yazabilirsiniz)\n", komut);
            panel_gui_bilgi("hata", "Bilinmeyen komut");
        }
    }

    panel_gui_kapat();   /* [GUI] pencereye "cmd kapandi" yaz */
    system_destroy(&sys);
    return 0;
}
