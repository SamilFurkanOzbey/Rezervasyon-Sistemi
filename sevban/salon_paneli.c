/*
 * salon_paneli.c
 * Kisi 2 - Gorsel Salon Paneli (ana menunun yanindaki canli salon haritasi)
 *
 * Fikir: Hoca programi calistirdiginda sadece yazi degil, salonlarin
 * o anki halini GORSUN. Menu solda, salon haritasi sagda durur:
 *
 *   ┌─Salon 0─────┐  ┌─Salon 1─────┐  ┌─Salon 2─────┐
 *   │● DOLU       │  │● BOS        │  │● BOS        │
 *   │#1 -> 11:00  │  │sonra 13:00  │  │sonra 11:00  │
 *   │░███░░░░░░░░ │  │░░██░░░░░░░░ │  │░░░██░░░░░░░ │
 *   │sira: 2      │  │sira: -      │  │sira: -      │
 *   └─────────────┘  └─────────────┘  └─────────────┘
 *
 * Bu dosya veri yapilarini DEGISTIRMEZ, sadece okur:
 *   AVL inorder ciktisi (kayitlar), bekleme kuyrugu (bagli liste),
 *   graf komsuluk matrisi (koridorlar) ve Dijkstra (en kisa yollar).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#include "salon_paneli.h"

/* ------------------------------------------------------------------ */
/* Platforma ozel kucuk parcalar: terminal genisligi ve UTF-8 ayari     */
/* ------------------------------------------------------------------ */
#ifdef _WIN32
/* windows.h EKLENMEDI: icindeki STATUS_PENDING makrosu bizim enum ile cakisir.
 * Bu yuzden ihtiyacimiz olan 4 Windows fonksiyonunu kendimiz bildiriyoruz. */
typedef struct { short X; short Y; } PnlCoord;
typedef struct { short Left; short Top; short Right; short Bottom; } PnlRect;
typedef struct {
    PnlCoord dwSize;
    PnlCoord dwCursorPosition;
    unsigned short wAttributes;
    PnlRect srWindow;
    PnlCoord dwMaximumWindowSize;
} PnlKonsolBilgi;
__declspec(dllimport) void* __stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) int __stdcall GetConsoleScreenBufferInfo(void* h, PnlKonsolBilgi* bilgi);
__declspec(dllimport) int __stdcall SetConsoleOutputCP(unsigned int kod_sayfasi);
__declspec(dllimport) unsigned int __stdcall GetConsoleOutputCP(void);
__declspec(dllimport) unsigned int __stdcall GetConsoleCP(void);
__declspec(dllimport) unsigned long __stdcall GetFileType(void* h);
__declspec(dllimport) int __stdcall MultiByteToWideChar(unsigned int cp, unsigned long f, const char* s, int n,
                                                        unsigned short* w, int wn);
__declspec(dllimport) int __stdcall WideCharToMultiByte(unsigned int cp, unsigned long f, const unsigned short* w,
                                                        int wn, char* s, int n, const char* d, int* u);
#define PNL_STD_INPUT ((unsigned long)-10)
#define PNL_STD_OUTPUT ((unsigned long)-11)

static unsigned int g_eski_kod_sayfasi = 0;
static void eski_kod_sayfasina_don(void) {
    if (g_eski_kod_sayfasi != 0) SetConsoleOutputCP(g_eski_kod_sayfasi);
}
#else
#include <sys/ioctl.h>
#include <unistd.h>
#endif

/* Terminalin kac sutun genisliginde oldugunu dondurur (bilinmiyorsa 120). */
static int terminal_genisligi(void) {
#ifdef _WIN32
    PnlKonsolBilgi bilgi;
    if (GetConsoleScreenBufferInfo(GetStdHandle(PNL_STD_OUTPUT), &bilgi)) {
        return bilgi.srWindow.Right - bilgi.srWindow.Left + 1;
    }
#else
    struct winsize ws;
    if (ioctl(1, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) {
        return (int)ws.ws_col;
    }
#endif
    {
        const char* c = getenv("COLUMNS");
        if (c != NULL && atoi(c) > 0) return atoi(c);
    }
    return 120;
}

/* ------------------------------------------------------------------ */
/* Panel ayarlari ve durumu                                           */
/* ------------------------------------------------------------------ */
#define KUTU_IC      13          /* kutunun ic genisligi (karakter)           */
#define KUTU_DIS     (KUTU_IC + 2)
#define KUTU_ARASI   2
#define SUTUN_SAYISI 3           /* bir satirda 3 salon kutusu                */
#define MAX_GORUNEN  6           /* haritada en fazla 6 salon (2 satir x 3)   */
#define PANEL_GENIS  (SUTUN_SAYISI * KUTU_DIS + (SUTUN_SAYISI - 1) * KUTU_ARASI)
#define SERIT_BAS    8           /* doluluk seridi 08:00'den ...               */
#define SERIT_SAAT   12          /* ... 12 saat (20:00'a kadar), 1 hucre=1 saat */
#define MAX_SATIR    48
#define SATIR_BOY    768

static bool g_renk = false;
static bool g_acik = false;      /* konsol haritasi: GUI varken varsayilan kapali */
static bool g_utf8 = true;
static int  g_secili = -1;

/* son "en kisa yol" sonucu (haritada isaretlenir) */
static bool g_yolda[MAX_ROOMS];
static char g_yol_metni[96] = "";
static int  g_yol[MAX_ROOMS];
static int  g_yol_adim = 0;
static int  g_yol_maliyet = 0;
static bool g_yol_yeni = false;      /* GUI'de sadece bulundugu komutta fosforlanir */
static bool g_secim_yeni = false;

/* her salonun bir onceki cizimdeki "imzasi" (degisim tespiti icin) */
static long g_onceki_imza[MAX_ROOMS];
static bool g_onceki_var = false;

/* renkler: sadece terminalde aktif */
#define R_SIFIR   (g_renk ? "\033[0m"    : "")
#define R_KALIN   (g_renk ? "\033[1m"    : "")
#define R_SOLUK   (g_renk ? "\033[2m"    : "")
#define R_YESIL   (g_renk ? "\033[1;32m" : "")
#define R_SARI    (g_renk ? "\033[1;33m" : "")
#define R_KIRMIZI (g_renk ? "\033[1;31m" : "")
#define R_MAVI    (g_renk ? "\033[1;36m" : "")
#define R_MOR     (g_renk ? "\033[1;35m" : "")

/* cizim karakterleri: UTF-8 kutu cizgileri veya duz ASCII yedegi */
typedef struct {
    const char *sol_ust, *sag_ust, *sol_alt, *sag_alt, *yatay, *dikey;
    const char *dolu, *bos, *nokta, *ok;
} Cizim;

static const Cizim CIZIM_INCE  = { "┌", "┐", "└", "┘", "─", "│", "█", "░", "●", "→" };
static const Cizim CIZIM_KALIN = { "╔", "╗", "╚", "╝", "═", "║", "█", "░", "●", "→" };
static const Cizim CIZIM_ASCII = { "+", "+", "+", "+", "-", "|", "#", ".", "o", ">" };
static const Cizim CIZIM_ASCII_KALIN = { "#", "#", "#", "#", "=", "#", "#", ".", "o", ">" };

/* ------------------------------------------------------------------ */
/* Satir tamponu: once satirlari hazirla, sonra yan yana bas            */
/* ------------------------------------------------------------------ */
typedef struct {
    char s[MAX_SATIR][SATIR_BOY];
    int  adet;
} Satirlar;

static void satir_ekle(Satirlar* t, const char* bicim, ...) {
    va_list ap;
    if (t->adet >= MAX_SATIR) return;
    va_start(ap, bicim);
    vsnprintf(t->s[t->adet], SATIR_BOY, bicim, ap);
    va_end(ap);
    t->adet++;
}

/* Bir metnin ekranda kac sutun kapladigi:
 * renk kodlari (ESC[...m) sayilmaz, UTF-8 devam baytlari sayilmaz. */
static int gorunen_genislik(const char* s) {
    int g = 0;
    while (*s) {
        unsigned char c = (unsigned char)*s;
        if (c == 0x1B) {                         /* ESC [ ... m atla */
            s++;
            if (*s == '[') {
                s++;
                while (*s && *s != 'm') s++;
                if (*s) s++;
            }
            continue;
        }
        if ((c & 0xC0) != 0x80) g++;            /* yeni karakterin ilk bayti */
        s++;
    }
    return g;
}

/* tampona metin ekler (tasma korumali) */
static void ekle(char* hedef, size_t boy, const char* bicim, ...) {
    size_t n = strlen(hedef);
    va_list ap;
    if (n + 1 >= boy) return;
    va_start(ap, bicim);
    vsnprintf(hedef + n, boy - n, bicim, ap);
    va_end(ap);
}

static void bosluk_ekle(char* hedef, size_t boy, int adet) {
    while (adet-- > 0) ekle(hedef, boy, " ");
}

static void saat_yaz(int dk, char out[6]) {
    if (dk < 0) dk = 0;
    if (dk > 24 * 60) dk = 24 * 60;
    snprintf(out, 6, "%02d:%02d", dk / 60, dk % 60);
}

/* ------------------------------------------------------------------ */
/* Bir salonun o anki durumunu hesapla                                 */
/* ------------------------------------------------------------------ */
typedef struct {
    int  dolu_id;               /* su an salonu kullanan kayit (-1: bos) */
    int  dolu_bitis;
    int  sonraki_id;            /* bugun ileride baslayacak ilk aktif kayit */
    int  sonraki_bas;
    int  bekleyen;              /* bekleme kuyrugunda bu salonu isteyen sayisi */
    int  aktif_sayi;
    bool serit[SERIT_SAAT];     /* saat saat doluluk (aktif veya tamamlanmis) */
    bool serit_bitti[SERIT_SAAT];
    long imza;                  /* degisim tespiti icin ozet sayi */
} OdaDurum;

static void oda_durum_hesapla(const BookingSystem* sys, const Reservation* kayit, int n,
                              int oda, OdaDurum* d) {
    int i, h;
    const WaitNode* w;
    long id_toplam = 0;

    memset(d, 0, sizeof(*d));
    d->dolu_id = -1;
    d->sonraki_id = -1;

    for (i = 0; i < n; i++) {
        const Reservation* r = &kayit[i];
        if (r->room_id != oda) continue;
        if (r->status != STATUS_ACTIVE && r->status != STATUS_COMPLETED) continue;

        for (h = 0; h < SERIT_SAAT; h++) {
            int b = (SERIT_BAS + h) * 60;
            if (intervals_overlap(r->start_min, r->end_min, b, b + 60)) {
                d->serit[h] = true;
                if (r->status == STATUS_COMPLETED) d->serit_bitti[h] = true;
            }
        }
        if (r->status != STATUS_ACTIVE) continue;

        d->aktif_sayi++;
        id_toplam += (long)r->id * 7 + r->start_min;
        if (r->start_min <= sys->current_min && sys->current_min < r->end_min) {
            d->dolu_id = r->id;
            d->dolu_bitis = r->end_min;
        } else if (r->start_min > sys->current_min &&
                   (d->sonraki_id < 0 || r->start_min < d->sonraki_bas)) {
            d->sonraki_id = r->id;
            d->sonraki_bas = r->start_min;
        }
    }

    for (w = sys->waitlist.head; w != NULL; w = w->next) {
        if (w->res.room_id == oda) {
            d->bekleyen++;
            id_toplam += (long)w->res.id * 13;
        }
    }

    d->imza = id_toplam * 31 + (long)d->dolu_id * 1009 + (long)d->bekleyen * 101 + d->aktif_sayi;
}

/* AVL agacindaki tum kayitlari diziye al (cagiran free eder) */
static Reservation* kayitlari_al(const BookingSystem* sys, int* out_n) {
    Reservation* dizi = NULL;
    *out_n = 0;
    if (sys->avl_index.count > 0) {
        dizi = (Reservation*)malloc(sizeof(Reservation) * (size_t)sys->avl_index.count);
        if (dizi != NULL) {
            *out_n = avl_export_inorder(&sys->avl_index, dizi, sys->avl_index.count);
        }
    }
    return dizi;
}

/* ------------------------------------------------------------------ */
/* Tek salon kutusunu 6 satir olarak ciz                               */
/* ------------------------------------------------------------------ */
static void kutu_ciz(const BookingSystem* sys, int oda, const OdaDurum* d, bool degisti,
                     char cikti[6][SATIR_BOY]) {
    bool secili = (oda == g_secili);
    const Cizim* c = g_utf8 ? (secili ? &CIZIM_KALIN : &CIZIM_INCE)
                            : (secili ? &CIZIM_ASCII_KALIN : &CIZIM_ASCII);
    const char* cerceve = secili ? R_MOR : (degisti ? R_SARI : (g_yolda[oda] ? R_MAVI : R_SOLUK));
    char baslik[32], metin[48], s1[6];
    int i, k, uz;

    for (i = 0; i < 6; i++) cikti[i][0] = '\0';

    /* 1) ust cerceve + baslik: ┌─Salon 0 *───┐ */
    snprintf(baslik, sizeof(baslik), "Salon %d%s%s", oda,
             degisti ? " *" : "", g_yolda[oda] ? " yol" : "");
    uz = gorunen_genislik(baslik);
    ekle(cikti[0], SATIR_BOY, "%s%s%s%s%s%s", cerceve, c->sol_ust, c->yatay, R_SIFIR,
         secili ? R_MOR : (degisti ? R_SARI : R_KALIN), baslik);
    ekle(cikti[0], SATIR_BOY, "%s%s", R_SIFIR, cerceve);
    for (k = uz + 1; k < KUTU_IC; k++) ekle(cikti[0], SATIR_BOY, "%s", c->yatay);
    ekle(cikti[0], SATIR_BOY, "%s%s", c->sag_ust, R_SIFIR);

    /* 2) durum: ● DOLU / ● BOS */
    ekle(cikti[1], SATIR_BOY, "%s%s%s", cerceve, c->dikey, R_SIFIR);
    if (d->dolu_id >= 0) {
        ekle(cikti[1], SATIR_BOY, "%s%s DOLU%s", R_KIRMIZI, c->nokta, R_SIFIR);
        uz = 6;
    } else {
        ekle(cikti[1], SATIR_BOY, "%s%s BOS%s", R_YESIL, c->nokta, R_SIFIR);
        uz = 5;
    }
    bosluk_ekle(cikti[1], SATIR_BOY, KUTU_IC - uz);
    ekle(cikti[1], SATIR_BOY, "%s%s%s", cerceve, c->dikey, R_SIFIR);

    /* 3) kimde / sonra ne var */
    if (d->dolu_id >= 0) {
        saat_yaz(d->dolu_bitis, s1);
        snprintf(metin, sizeof(metin), "#%d %s %s", d->dolu_id, c->ok, s1);
    } else if (d->sonraki_id >= 0) {
        saat_yaz(d->sonraki_bas, s1);
        snprintf(metin, sizeof(metin), "sonra %s", s1);
    } else {
        snprintf(metin, sizeof(metin), "bugun bos");
    }
    uz = gorunen_genislik(metin);
    ekle(cikti[2], SATIR_BOY, "%s%s%s%s", cerceve, c->dikey, R_SIFIR, metin);
    bosluk_ekle(cikti[2], SATIR_BOY, KUTU_IC - uz);
    ekle(cikti[2], SATIR_BOY, "%s%s%s", cerceve, c->dikey, R_SIFIR);

    /* 4) doluluk seridi 08..20, simdiki saat sari */
    ekle(cikti[3], SATIR_BOY, "%s%s%s", cerceve, c->dikey, R_SIFIR);
    for (k = 0; k < SERIT_SAAT; k++) {
        int saat = SERIT_BAS + k;
        bool simdi = (sys->current_min / 60 == saat);
        const char* renk = simdi ? R_SARI
                         : (d->serit[k] ? (d->serit_bitti[k] ? R_MAVI : R_KIRMIZI) : R_SOLUK);
        ekle(cikti[3], SATIR_BOY, "%s%s%s", renk, d->serit[k] ? c->dolu : c->bos, R_SIFIR);
    }
    bosluk_ekle(cikti[3], SATIR_BOY, KUTU_IC - SERIT_SAAT);
    ekle(cikti[3], SATIR_BOY, "%s%s%s", cerceve, c->dikey, R_SIFIR);

    /* 5) bekleme sirasi */
    if (d->bekleyen > 0) {
        snprintf(metin, sizeof(metin), "yedek sira: %d", d->bekleyen);
        ekle(cikti[4], SATIR_BOY, "%s%s%s%s%s%s", cerceve, c->dikey, R_SIFIR, R_SARI, metin, R_SIFIR);
    } else {
        snprintf(metin, sizeof(metin), "yedek sira: -");
        ekle(cikti[4], SATIR_BOY, "%s%s%s%s%s%s", cerceve, c->dikey, R_SIFIR, R_SOLUK, metin, R_SIFIR);
    }
    bosluk_ekle(cikti[4], SATIR_BOY, KUTU_IC - gorunen_genislik(metin));
    ekle(cikti[4], SATIR_BOY, "%s%s%s", cerceve, c->dikey, R_SIFIR);

    /* 6) alt cerceve */
    ekle(cikti[5], SATIR_BOY, "%s%s", cerceve, c->sol_alt);
    for (k = 0; k < KUTU_IC; k++) ekle(cikti[5], SATIR_BOY, "%s", c->yatay);
    ekle(cikti[5], SATIR_BOY, "%s%s", c->sag_alt, R_SIFIR);
}

/* 5 salon varken bos kalan 6. yuvaya aciklama kutusu */
static void aciklama_kutusu(char cikti[6][SATIR_BOY]) {
    const Cizim* c = g_utf8 ? &CIZIM_INCE : &CIZIM_ASCII;
    int i;
    for (i = 0; i < 6; i++) cikti[i][0] = '\0';
    ekle(cikti[0], SATIR_BOY, " %sAciklama%s", R_KALIN, R_SIFIR);
    ekle(cikti[1], SATIR_BOY, " %s%s%s dolu  %s%s%s bos",
         R_KIRMIZI, c->dolu, R_SIFIR, R_SOLUK, c->bos, R_SIFIR);
    ekle(cikti[2], SATIR_BOY, " %s%s%s bitti %s%s%s simdi",
         R_MAVI, c->dolu, R_SIFIR, R_SARI, c->dolu, R_SIFIR);
    ekle(cikti[3], SATIR_BOY, " %sserit: 08-20%s", R_SOLUK, R_SIFIR);
    ekle(cikti[4], SATIR_BOY, " %s*%s degisti", R_SARI, R_SIFIR);
    ekle(cikti[5], SATIR_BOY, " %ss <no>%s sec", R_MOR, R_SIFIR);
}

/* ------------------------------------------------------------------ */
/* Tum haritayi satirlara dok                                          */
/* ------------------------------------------------------------------ */
static void harita_hazirla(const BookingSystem* sys, Satirlar* t) {
    int n = 0, oda, gorunen, satir, sutun, i, k;
    Reservation* kayit = kayitlari_al(sys, &n);
    OdaDurum durum[MAX_ROOMS];
    bool degisti[MAX_ROOMS];
    char simdi[6];

    if (g_secili >= sys->room_count) g_secili = -1;

    for (oda = 0; oda < sys->room_count; oda++) {
        oda_durum_hesapla(sys, kayit, n, oda, &durum[oda]);
        degisti[oda] = g_onceki_var && durum[oda].imza != g_onceki_imza[oda];
        g_onceki_imza[oda] = durum[oda].imza;
    }
    g_onceki_var = true;
    free(kayit);

    saat_yaz(sys->current_min, simdi);
    {
        char bas[SATIR_BOY] = "";
        ekle(bas, SATIR_BOY, "%sSALON HARITASI%s ", R_MAVI, R_SIFIR);
        ekle(bas, SATIR_BOY, "%s(canli)%s", R_SOLUK, R_SIFIR);
        bosluk_ekle(bas, SATIR_BOY, PANEL_GENIS - gorunen_genislik(bas) - 10);
        ekle(bas, SATIR_BOY, "Saat %s%s%s", R_KALIN, simdi, R_SIFIR);
        satir_ekle(t, "%s", bas);
    }

    gorunen = sys->room_count < MAX_GORUNEN ? sys->room_count : MAX_GORUNEN;
    for (satir = 0; satir * SUTUN_SAYISI < gorunen || (satir == 1 && gorunen == 5); satir++) {
        char kutular[SUTUN_SAYISI][6][SATIR_BOY];
        int kutu_adet = 0;
        for (sutun = 0; sutun < SUTUN_SAYISI; sutun++) {
            oda = satir * SUTUN_SAYISI + sutun;
            if (oda < gorunen) {
                kutu_ciz(sys, oda, &durum[oda], degisti[oda], kutular[sutun]);
                kutu_adet++;
            } else if (oda == gorunen && gorunen < MAX_GORUNEN) {
                aciklama_kutusu(kutular[sutun]);
                kutu_adet++;
                break;
            } else {
                break;
            }
        }
        for (i = 0; i < 6; i++) {
            char tam[SATIR_BOY] = "";
            for (k = 0; k < kutu_adet; k++) {
                if (k > 0) bosluk_ekle(tam, SATIR_BOY, KUTU_ARASI);
                ekle(tam, SATIR_BOY, "%s", kutular[k][i]);
                bosluk_ekle(tam, SATIR_BOY, KUTU_DIS - gorunen_genislik(kutular[k][i]));
            }
            satir_ekle(t, "%s", tam);
        }
        if (satir >= 1) break;      /* en fazla 2 satir kutu */
    }
    if (sys->room_count > MAX_GORUNEN) {
        satir_ekle(t, "%s+%d salon daha (tamami icin: 9 -> takvim)%s",
                   R_SOLUK, sys->room_count - MAX_GORUNEN, R_SIFIR);
    }

    /* koridorlar (graf kenarlari) - satira sigmayani alta kaydir */
    {
        char sat[SATIR_BOY];
        int a, b, kenar = 0;
        bool bagli[MAX_ROOMS];
        snprintf(sat, sizeof(sat), "%sKoridor:%s", R_KALIN, R_SIFIR);
        memset(bagli, 0, sizeof(bagli));
        for (a = 0; a < sys->room_count; a++) {
            for (b = a + 1; b < sys->room_count; b++) {
                int w = sys->room_graph.adj_weight[a][b];
                if (w > 0 && w < GRAPH_INF) {
                    char parca[48];
                    bool yol_kenari = g_yolda[a] && g_yolda[b];
                    snprintf(parca, sizeof(parca), " %d-%d(%d)", a, b, w);
                    if (gorunen_genislik(sat) + (int)strlen(parca) > PANEL_GENIS) {
                        satir_ekle(t, "%s", sat);
                        snprintf(sat, sizeof(sat), "        ");
                    }
                    ekle(sat, sizeof(sat), "%s%s%s", yol_kenari ? R_MAVI : "", parca,
                         yol_kenari ? R_SIFIR : "");
                    bagli[a] = bagli[b] = true;
                    kenar++;
                }
            }
        }
        if (kenar == 0) ekle(sat, sizeof(sat), " %s(graf yuklenmedi)%s", R_SOLUK, R_SIFIR);
        satir_ekle(t, "%s", sat);

        sat[0] = '\0';
        for (a = 0; a < sys->room_count && kenar > 0; a++) {
            if (!bagli[a]) {
                if (sat[0] == '\0') ekle(sat, sizeof(sat), "%sKoridoru yok:%s", R_SOLUK, R_SIFIR);
                ekle(sat, sizeof(sat), " Salon %d", a);
            }
        }
        if (sat[0] != '\0') satir_ekle(t, "%s", sat);
    }

    if (g_yol_metni[0] != '\0') {
        satir_ekle(t, "%sSon yol:%s %s", R_MAVI, R_SIFIR, g_yol_metni);
    }
}

/* ------------------------------------------------------------------ */
/* Disariya acik fonksiyonlar                                          */
/* ------------------------------------------------------------------ */
void panel_konsol_hazirla(bool renk_aktif) {
    g_renk = renk_aktif;
#ifdef _WIN32
    /* kutu cizgileri (┌─┐) UTF-8 oldugu icin konsolu UTF-8'e al, cikista eski haline dondur */
    g_eski_kod_sayfasi = GetConsoleOutputCP();
    if (g_eski_kod_sayfasi != 65001 && SetConsoleOutputCP(65001)) {
        atexit(eski_kod_sayfasina_don);
    } else {
        g_eski_kod_sayfasi = 0;
    }
#endif
}

void panel_menu_ile_yazdir(const BookingSystem* sys, const char* const* menu, int menu_adet) {
    static Satirlar harita;      /* ~36 KB, yigini (stack) sisirmemek icin static */
    int i, sol_genis = 0, toplam;
    bool yan_yana;

    if (!g_acik) {
        for (i = 0; i < menu_adet; i++) printf("%s\n", menu[i]);
        return;
    }

    harita.adet = 0;
    harita_hazirla(sys, &harita);

    for (i = 0; i < menu_adet; i++) {
        int g = gorunen_genislik(menu[i]);
        if (g > sol_genis) sol_genis = g;
    }
    yan_yana = terminal_genisligi() >= sol_genis + 3 + PANEL_GENIS;

    if (!yan_yana) {
        /* dar terminal: once harita, altinda menu */
        printf("\n");
        for (i = 0; i < harita.adet; i++) printf("%s\n", harita.s[i]);
        for (i = 0; i < menu_adet; i++) printf("%s\n", menu[i]);
        return;
    }

    /* genis terminal: menu solda, harita sagda.
     * Harita menuden uzunsa menuyu bos satirla, kisaysa haritayi bosla tamamla. */
    toplam = menu_adet > harita.adet ? menu_adet : harita.adet;
    for (i = 0; i < toplam; i++) {
        const char* sol = (i < menu_adet) ? menu[i] : "";
        const char* sag = (i < harita.adet) ? harita.s[i] : "";
        printf("%s", sol);
        if (sag[0] != '\0') {
            int bosluk = sol_genis - gorunen_genislik(sol) + 3;
            while (bosluk-- > 0) putchar(' ');
            printf("%s", sag);
        }
        putchar('\n');
    }
}

int panel_secili_salon(void) {
    return g_secili;
}

void panel_yol_kaydet(const int* yol, int adim, int maliyet) {
    int i;
    char ok[8];
    snprintf(ok, sizeof(ok), "%s", g_utf8 ? "→" : "->");
    memset(g_yolda, 0, sizeof(g_yolda));
    g_yol_metni[0] = '\0';
    g_yol_adim = 0;
    g_yol_maliyet = maliyet;
    g_yol_yeni = true;
    for (i = 0; i < adim && i < MAX_ROOMS; i++) g_yol[g_yol_adim++] = yol[i];
    for (i = 0; i < adim; i++) {
        if (yol[i] >= 0 && yol[i] < MAX_ROOMS) g_yolda[yol[i]] = true;
        ekle(g_yol_metni, sizeof(g_yol_metni), "%s%d", i > 0 ? ok : "", yol[i]);
    }
    if (adim > 0) ekle(g_yol_metni, sizeof(g_yol_metni), "  (maliyet %d)", maliyet);
}

void panel_komutu(const char* arg) {
    if (arg == NULL || arg[0] == '\0') {
        g_acik = !g_acik;
        printf("Salon haritasi %s.\n", g_acik ? "acildi" : "kapatildi (tekrar acmak icin: panel)");
    } else if (strcmp(arg, "ascii") == 0) {
        g_utf8 = false;
        g_acik = true;
        printf("Harita duz ASCII karakterlerle cizilecek (kutu cizgileri bozuk gorunuyorsa).\n");
    } else if (strcmp(arg, "utf8") == 0) {
        g_utf8 = true;
        g_acik = true;
        printf("Harita UTF-8 kutu cizgileriyle cizilecek.\n");
    } else {
        printf("Kullanim: panel [ascii | utf8]   (argumansiz: ac/kapat)\n");
    }
    /* yol isaretlerinin ok karakterini yeni moda uydur */
    if (g_yol_adim > 0) {
        int kopya[MAX_ROOMS];
        memcpy(kopya, g_yol, sizeof(int) * (size_t)g_yol_adim);
        panel_yol_kaydet(kopya, g_yol_adim, g_yol_maliyet);
        g_yol_yeni = false;
    }
}

void panel_salon_sec(const BookingSystem* sys, int oda) {
    int n = 0, i, hedef, sayac;
    Reservation* kayit;
    OdaDurum d;
    const WaitNode* w;
    char a[6], b[6];
    int dist[MAX_ROOMS], prev[MAX_ROOMS], yol[MAX_ROOMS];

    g_secim_yeni = true;
    if (oda < 0 || oda >= sys->room_count) {
        g_secili = -1;
        printf("Salon secimi kaldirildi.\n");
        return;
    }
    g_secili = oda;

    kayit = kayitlari_al(sys, &n);
    oda_durum_hesapla(sys, kayit, n, oda, &d);

    printf("\n%s=== SALON %d KARTI ===%s  %s(haritada kalin cerceveyle gosteriliyor;"
           " [1]'de Enter = bu salon)%s\n",
           R_MOR, oda, R_SIFIR, R_SOLUK, R_SIFIR);

    /* durum */
    if (d.dolu_id >= 0) {
        saat_yaz(d.dolu_bitis, a);
        printf("Durum      : %sDOLU%s - #%d bu salonu %s'e kadar kullaniyor\n",
               R_KIRMIZI, R_SIFIR, d.dolu_id, a);
    } else if (d.sonraki_id >= 0) {
        saat_yaz(d.sonraki_bas, a);
        printf("Durum      : %sBOS%s - siradaki kayit #%d, %s'de basliyor\n",
               R_YESIL, R_SIFIR, d.sonraki_id, a);
    } else {
        printf("Durum      : %sBOS%s - bugun baska aktif kayit yok\n", R_YESIL, R_SIFIR);
    }

    /* gunluk program (AVL inorder -> zaten id sirali; saat sirasina dizmek icin basit secme) */
    printf("Gunun programi (AVL agacindan, saat sirasiyla):\n");
    sayac = 0;
    {
        int son_bas = -1, son_id = -1;
        for (;;) {
            int en = -1;
            for (i = 0; i < n; i++) {
                const Reservation* r = &kayit[i];
                if (r->room_id != oda) continue;
                if (r->status != STATUS_ACTIVE && r->status != STATUS_COMPLETED) continue;
                if (r->start_min < son_bas || (r->start_min == son_bas && r->id <= son_id)) continue;
                if (en < 0 || r->start_min < kayit[en].start_min ||
                    (r->start_min == kayit[en].start_min && r->id < kayit[en].id)) {
                    en = i;
                }
            }
            if (en < 0) break;
            saat_yaz(kayit[en].start_min, a);
            saat_yaz(kayit[en].end_min, b);
            printf("   %s#%-3d %s - %s  %s  (oncelik puani %d)  %s%s\n",
                   kayit[en].status == STATUS_ACTIVE ? R_YESIL : R_MAVI,
                   kayit[en].id, a, b, panel_kullanici_adi(kayit[en].user_id), kayit[en].priority,
                   kayit[en].status == STATUS_ACTIVE ? "AKTIF" : "TAMAMLANDI", R_SIFIR);
            son_bas = kayit[en].start_min;
            son_id = kayit[en].id;
            sayac++;
        }
    }
    if (sayac == 0) printf("   (kayit yok)\n");
    free(kayit);

    /* bekleyenler: bagli listede sirayla yuru (oncelik sirasi korunur) */
    printf("Yedek sirasi (kuyruk sirasiyla):\n");
    sayac = 0;
    for (w = sys->waitlist.head; w != NULL; w = w->next) {
        if (w->res.room_id != oda) continue;
        saat_yaz(w->res.start_min, a);
        saat_yaz(w->res.end_min, b);
        printf("   %s%d. #%-3d %s - %s  %s  (oncelik puani %d)%s\n",
               R_SARI, ++sayac, w->res.id, a, b, panel_kullanici_adi(w->res.user_id),
               w->res.priority, R_SIFIR);
    }
    if (sayac == 0) printf("   (yedek yok)\n");

    /* komsular: graf komsuluk matrisinin bu salonun satiri */
    printf("Komsu salonlar (koridor uzunlugu): ");
    sayac = 0;
    for (i = 0; i < sys->room_count; i++) {
        int wgt = sys->room_graph.adj_weight[oda][i];
        if (i != oda && wgt > 0 && wgt < GRAPH_INF) {
            printf("%sSalon %d (%d)", sayac++ ? ", " : "", i, wgt);
        }
    }
    printf("%s\n", sayac ? "" : "yok");

    /* Dijkstra: bu salondan diger tum salonlara en kisa yollar */
    printf("Diger salonlara en kisa yol (Dijkstra, kaynak = Salon %d):\n", oda);
    if (!graph_dijkstra(&sys->room_graph, oda, dist, prev)) {
        printf("   (graf hesaplanamadi)\n");
        return;
    }
    for (hedef = 0; hedef < sys->room_count; hedef++) {
        int adim;
        if (hedef == oda) continue;
        if (dist[hedef] >= GRAPH_INF) {
            printf("   %s-> Salon %d : ulasilamaz%s\n", R_SOLUK, hedef, R_SIFIR);
            continue;
        }
        adim = graph_reconstruct_path(prev, oda, hedef, yol, MAX_ROOMS);
        printf("   -> Salon %d : maliyet %-3d yol: ", hedef, dist[hedef]);
        for (i = 0; i < adim; i++) printf("%s%d", i ? " - " : "", yol[i]);
        printf("\n");
    }
}

/* ================================================================== */
/* PERDE ARKASI: agaclarin gercek seklini GUI'ye gondermek             */
/* ================================================================== */
/*
 * AVL ve interval agacinin dugum yapisi (struct) Kisi 1'in dosyasinda gizli
 * (kisi1_modul.c). Onun koduna dokunmamak icin AYNI dizilimi burada "ayna"
 * olarak tanimliyoruz ve agaci SADECE OKUYORUZ. Guvenlik icin: okudugumuz
 * dugum sayisi agacin kendi sayaciyla tutmazsa (biri struct'i degistirirse)
 * agaci gondermeyiz, pencere "gosterilemiyor" der; program etkilenmez.
 */
typedef struct AynaAVL {
    Reservation res;
    int height;
    struct AynaAVL* left;
    struct AynaAVL* right;
} AynaAVL;

typedef struct AynaInterval {
    Reservation res;
    int max_end;
    struct AynaInterval* left;
    struct AynaInterval* right;
} AynaInterval;

static int ayna_avl_say(const AynaAVL* d, int derinlik) {
    if (d == NULL || derinlik > 64) return 0;
    return 1 + ayna_avl_say(d->left, derinlik + 1) + ayna_avl_say(d->right, derinlik + 1);
}
static int ayna_itv_say(const AynaInterval* d, int derinlik) {
    if (d == NULL || derinlik > 64) return 0;
    return 1 + ayna_itv_say(d->left, derinlik + 1) + ayna_itv_say(d->right, derinlik + 1);
}
static void ayna_avl_yaz(FILE* fp, const AynaAVL* d) {
    if (d == NULL) { fprintf(fp, "null"); return; }
    fprintf(fp, "{\"i\":%d,\"h\":%d,\"l\":", d->res.id, d->height);
    ayna_avl_yaz(fp, d->left);
    fprintf(fp, ",\"r\":");
    ayna_avl_yaz(fp, d->right);
    fputc('}', fp);
}
static void ayna_itv_yaz(FILE* fp, const AynaInterval* d) {
    if (d == NULL) { fprintf(fp, "null"); return; }
    fprintf(fp, "{\"i\":%d,\"o\":%d,\"s\":%d,\"e\":%d,\"m\":%d,\"l\":",
            d->res.id, d->res.room_id, d->res.start_min, d->res.end_min, d->max_end);
    ayna_itv_yaz(fp, d->left);
    fprintf(fp, ",\"r\":");
    ayna_itv_yaz(fp, d->right);
    fputc('}', fp);
}

/* "avl", "itree", "dijkstra" alanlarini yazar */
static void perde_arkasi_yaz(FILE* fp, const BookingSystem* sys) {
    const AynaAVL* avl_kok = (const AynaAVL*)(const void*)sys->avl_index.root;
    const AynaInterval* itv_kok = (const AynaInterval*)(const void*)sys->itree.root;
    int dist[MAX_ROOMS], prev[MAX_ROOMS], i, kaynak;

    fprintf(fp, ",\n\"avl\":");
    if (ayna_avl_say(avl_kok, 0) == sys->avl_index.count) ayna_avl_yaz(fp, avl_kok);
    else fprintf(fp, "false");

    fprintf(fp, ",\n\"itree\":");
    if (ayna_itv_say(itv_kok, 0) == sys->itree.size) ayna_itv_yaz(fp, itv_kok);
    else fprintf(fp, "false");

    /* Dijkstra tablosu: kaynak = son bulunan yolun basi, yoksa secili salon, yoksa 0 */
    kaynak = (g_yol_adim > 0) ? g_yol[0] : (g_secili >= 0 ? g_secili : 0);
    if (kaynak >= sys->room_count) kaynak = 0;
    fprintf(fp, ",\n\"dijkstra\":");
    if (sys->room_count > 0 && graph_dijkstra(&sys->room_graph, kaynak, dist, prev)) {
        fprintf(fp, "{\"kaynak\":%d,\"dist\":[", kaynak);
        for (i = 0; i < sys->room_count; i++) fprintf(fp, "%s%d", i ? "," : "", dist[i] >= GRAPH_INF ? -1 : dist[i]);
        fprintf(fp, "],\"prev\":[");
        for (i = 0; i < sys->room_count; i++) fprintf(fp, "%s%d", i ? "," : "", prev[i]);
        fprintf(fp, "]}");
    } else {
        fprintf(fp, "null");
    }
}

/* ================================================================== */
/* KULLANICI DEFTERI: isim <-> numara                                  */
/* ================================================================== */
#define MAX_KULLANICI 256
#define AD_BOY        48
typedef struct { int id; char ad[AD_BOY]; } Kullanici;
static Kullanici g_kul[MAX_KULLANICI];
static int       g_kul_adet = 0;

int panel_gorunen_genislik(const char* metin) {
    return gorunen_genislik(metin);
}

/* bastaki/sondaki bosluklari at, virgul ve tirnak gibi dosyayi bozacak karakterleri temizle,
 * UTF-8 karakterini ortadan bolmeden AD_BOY'a sigdir */
static void ad_temizle(const char* girdi, char* cikti) {
    size_t n = 0;
    const char* p = girdi;
    while (*p == ' ' || *p == '\t') p++;
    while (*p && *p != '\r' && *p != '\n') {
        unsigned char c = (unsigned char)*p;
        int uz = (c < 0x80) ? 1 : (c >= 0xF0) ? 4 : (c >= 0xE0) ? 3 : (c >= 0xC0) ? 2 : 1;
        if (n + (size_t)uz >= AD_BOY - 1) break;
        if (c < 0x20 || c == ',' || c == '"' || c == ';') { p++; continue; }
        memcpy(cikti + n, p, (size_t)uz);
        n += (size_t)uz;
        p += uz;
    }
    while (n > 0 && cikti[n - 1] == ' ') n--;
    cikti[n] = '\0';
}

static void kullanici_ekle_bellek(int id, const char* ad) {
    if (g_kul_adet >= MAX_KULLANICI || id < 0 || ad[0] == '\0') return;
    g_kul[g_kul_adet].id = id;
    snprintf(g_kul[g_kul_adet].ad, AD_BOY, "%s", ad);
    g_kul_adet++;
}

void panel_kullanicilari_yukle(const char* dosya) {
    FILE* fp = fopen(dosya, "r");
    char satir[160];
    g_kul_adet = 0;
    if (fp == NULL) return;
    while (fgets(satir, sizeof(satir), fp) != NULL) {
        int id;
        char* virgul = strchr(satir, ',');
        char ad[AD_BOY];
        if (satir[0] == '#' || virgul == NULL) continue;
        if (sscanf(satir, "%d", &id) != 1) continue;     /* baslik satiri (id,isim) atlanir */
        ad_temizle(virgul + 1, ad);
        kullanici_ekle_bellek(id, ad);
    }
    fclose(fp);
}

const char* panel_kullanici_adi(int user_id) {
    static char yedek[4][32];
    static int sira = 0;
    int i;
    for (i = 0; i < g_kul_adet; i++) if (g_kul[i].id == user_id) return g_kul[i].ad;
    sira = (sira + 1) % 4;                                /* ayni printf'te birden cok cagri icin */
    snprintf(yedek[sira], sizeof(yedek[sira]), "Kullanici %d", user_id);
    return yedek[sira];
}

/* Turkce harfleri buyuk/kucuk ayirmadan karsilastirmak icin basit ASCII karsilastirma yeterli:
 * ayni isim ayni yazilisla girilir varsayiyoruz (Ayse != ayse). */
int panel_kullanici_id(const BookingSystem* sys, const char* isim) {
    char ad[AD_BOY];
    int i, yeni = 100;
    FILE* fp;
    ad_temizle(isim, ad);
    if (ad[0] == '\0') return -1;
    for (i = 0; i < g_kul_adet; i++) if (strcmp(g_kul[i].ad, ad) == 0) return g_kul[i].id;

    /* yeni numara = defterdeki ve sistemdeki en buyuk numaranin bir fazlasi */
    for (i = 0; i < g_kul_adet; i++) if (g_kul[i].id >= yeni) yeni = g_kul[i].id + 1;
    {
        int n = 0;
        Reservation* kayit = kayitlari_al(sys, &n);
        const WaitNode* w;
        for (i = 0; i < n; i++) if (kayit[i].user_id >= yeni) yeni = kayit[i].user_id + 1;
        for (w = sys->waitlist.head; w != NULL; w = w->next) if (w->res.user_id >= yeni) yeni = w->res.user_id + 1;
        free(kayit);
    }
    kullanici_ekle_bellek(yeni, ad);

    /* dosyaya ekle (yoksa baslikla olustur) */
    fp = fopen(KULLANICI_DOSYASI, "r");
    if (fp == NULL) {
        fp = fopen(KULLANICI_DOSYASI, "w");
        if (fp != NULL) fprintf(fp, "id,isim\n");
    } else {
        fclose(fp);
        fp = fopen(KULLANICI_DOSYASI, "a");
    }
    if (fp != NULL) {
        fprintf(fp, "%d,%s\n", yeni, ad);
        fclose(fp);
    }
    return yeni;
}

void panel_girdi_utf8(char* metin, size_t boyut) {
#ifdef _WIN32
    /* Konsol girisi Turkce kod sayfasinda (857/1254) gelir; isimleri UTF-8'e ceviriyoruz ki
     * hem cmd'de (cikis UTF-8) hem pencerede dogru gorunsun. Dosyadan yonlendirme varsa dokunma. */
    unsigned int cp = GetConsoleCP();
    const unsigned char* p = (const unsigned char*)metin;
    bool ascii_disi = false;
    while (*p) { if (*p >= 0x80) { ascii_disi = true; break; } p++; }
    if (ascii_disi && cp != 65001 && GetFileType(GetStdHandle(PNL_STD_INPUT)) == 2 /* konsol */) {
        unsigned short genis[256];
        char yeni[512];
        int n = MultiByteToWideChar(cp, 0, metin, -1, genis, 256);
        if (n > 0) {
            int m = WideCharToMultiByte(65001, 0, genis, -1, yeni, (int)sizeof(yeni), NULL, NULL);
            if (m > 0) snprintf(metin, boyut, "%s", yeni);
        }
    }
#else
    (void)metin;
    (void)boyut;
#endif
}

/* ================================================================== */
/* GUI KOPRUSU: programin durumunu gui_durum.js dosyasina yazar        */
/* ================================================================== */
/*
 * Neden .js dosyasi? Tarayici guvenlik nedeniyle diskteki bir dosyayi
 * "oku" diyemez ama ayni klasordeki bir <script> dosyasini yukleyebilir.
 * Bu yuzden C tarafi her komuttan sonra su sekilde bir dosya yazar:
 *     window.SALON_DURUM = { "seq": 7, "saat": 600, ... };
 * salon_gui.html bu dosyayi yarim saniyede bir yeniden yukler.
 *
 * "Fosfor" (vurgu) nasil bulunur? Bir onceki komuttaki kayit listesini
 * saklariz, yenisiyle karsilastiririz (diff). Durumu degisen, yeni gelen
 * veya kaybolan her kayit ve onun salonu isaretlenir.
 */

typedef struct {
    int id;
    int oda;
    char durum;          /* 'A' aktif, 'P' beklemede, 'C' tamamlandi, 'X' iptal */
} GuiIz;

static GuiIz* g_onceki_iz = NULL;
static int    g_onceki_iz_adet = 0;
static bool   g_iz_var = false;
static long   g_gui_seq = 0;
static int    g_ek_vurgu[16];
static int    g_ek_vurgu_adet = 0;
static int    g_taslak_oda = -1;          /* [1] sihirbazi on izlemesi */
static int    g_taslak_bas = -1;
static int    g_taslak_bit = -1;
static bool   g_taslak_cakisma = false;
static char   g_mod[24] = "";
static char   g_bilgi_tur[16] = "";
static char   g_bilgi[260] = "";
static TimeSuggestion g_oneri[8];
static int    g_oneri_adet = 0;
static char   g_son_komut[256] = "";
static bool   g_ara_yazim = false;    /* komut bitmeden yapilan (ara adim) yazim mi? */

void panel_gui_mod(const char* mod) {
    snprintf(g_mod, sizeof(g_mod), "%s", mod ? mod : "");
}

void panel_gui_bilgi(const char* tur, const char* metin) {
    snprintf(g_bilgi_tur, sizeof(g_bilgi_tur), "%s", tur ? tur : "");
    snprintf(g_bilgi, sizeof(g_bilgi), "%s", metin ? metin : "");
}

void panel_gui_oneriler(const TimeSuggestion* oneriler, int adet) {
    int i;
    g_oneri_adet = 0;
    for (i = 0; i < adet && i < 8; i++) g_oneri[g_oneri_adet++] = oneriler[i];
}

static char durum_harf(ReservationStatus st) {
    switch (st) {
        case STATUS_ACTIVE:    return 'A';
        case STATUS_PENDING:   return 'P';
        case STATUS_COMPLETED: return 'C';
        case STATUS_CANCELLED: return 'X';
        default:               return '?';
    }
}

void panel_gui_vurgu_kayit(int res_id) {
    if (g_ek_vurgu_adet < 16) g_ek_vurgu[g_ek_vurgu_adet++] = res_id;
}

/* JSON metni icin guvenli yazim (tirnak, ters bolu, kontrol ve ASCII disi karakterler) */
static void json_metin(FILE* fp, const char* s) {
    fputc('"', fp);
    for (; s != NULL && *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { fputc('\\', fp); fputc(c, fp); }
        else if (c == '\n' || c == '\r') { /* satir sonunu at */ }
        else if (c < 0x20) fputc('?', fp);
        else if (c < 0x80) fputc(c, fp);
        else {                                   /* gecerli UTF-8 dizisi ise aynen yaz */
            int uz = (c >= 0xF0 && c < 0xF8) ? 4 : (c >= 0xE0) ? 3 : (c >= 0xC2 && c < 0xE0) ? 2 : 0, k;
            for (k = 1; k < uz; k++) if (((unsigned char)s[k] & 0xC0) != 0x80) { uz = 0; break; }
            if (uz == 0 || c >= 0xF8) { fputc('?', fp); continue; }
            fwrite(s, 1, (size_t)uz, fp);
            s += uz - 1;
        }
    }
    fputc('"', fp);
}

static void kayit_json(FILE* fp, const Reservation* r, char durum, bool ilk) {
    fprintf(fp, "%s\n  {\"id\":%d,\"oda\":%d,\"kul\":%d,\"bas\":%d,\"bit\":%d,\"onc\":%d,\"durum\":\"%c\"}",
            ilk ? "" : ",", r->id, r->room_id, r->user_id, r->start_min, r->end_min,
            r->priority, durum);
}

static const char* islem_adi(ActionType t) {
    switch (t) {
        case ACTION_CREATE:          return "CREATE";
        case ACTION_CANCEL:          return "CANCEL";
        case ACTION_AUTO_RESCHEDULE: return "AUTO_RESCHEDULE";
        default:                     return "?";
    }
}

static void yigin_json(FILE* fp, const ActionStack* st) {
    int i, ilk = 1;
    fputc('[', fp);
    for (i = 0; i <= st->top; i++) {
        const HistoryAction* a = &st->items[i];
        fprintf(fp, "%s{\"tip\":\"%s\",\"id\":%d,\"grup\":%d,\"once\":\"%c\",\"sonra\":\"%c\"}",
                ilk ? "" : ",", islem_adi(a->type), a->after_state.id, a->group_id,
                durum_harf(a->before_state.status), durum_harf(a->after_state.status));
        ilk = 0;
    }
    fputc(']', fp);
}

/* ================================================================== */
/* PERDE ARKASI: "Kod" ve "Depo" dugmeleri icin veri                   */
/* ================================================================== */
/*
 * "Kod" dugmesi: GUI'de gosterilen kod ELLE KOPYALANMADI. Program her
 * acilista gercek .c dosyalarini (kisi1_modul.c, kisi2_modul.c,
 * booking_engine.c) diskten okur, asagidaki listede adi gecen
 * fonksiyonlari satir numaralariyla birlikte bulup gui_kod.js'e yazar.
 * Yani dosyada bir satir degisirse, bir sonraki acilista GUI de degisir.
 */
#define GUI_KOD_DOSYASI "gui_kod.js"
#define KOD_SATIR_BOY   1024
#define KOD_MAX_SATIR   4000

typedef struct { const char* kart; const char* dosya; const char* fonk; } KodHedef;
static const KodHedef KOD_HEDEF[] = {
    { "k-avl",    "kisi1_modul.c",    "avl_insert" },
    { "k-avl",    "kisi1_modul.c",    "avl_insert_rec" },
    { "k-avl",    "kisi1_modul.c",    "avl_rebalance" },
    { "k-avl",    "kisi1_modul.c",    "avl_rotate_right" },
    { "k-avl",    "kisi1_modul.c",    "avl_rotate_left" },
    { "k-avl",    "kisi1_modul.c",    "avl_find" },
    { "k-avl",    "kisi1_modul.c",    "avl_delete_rec" },
    { "k-itv",    "kisi1_modul.c",    "itree_insert_rec" },
    { "k-itv",    "kisi1_modul.c",    "itree_has_conflict_rec" },
    { "k-itv",    "kisi1_modul.c",    "itree_update_max_end" },
    { "k-itv",    "kisi1_modul.c",    "itree_remove_rec" },
    { "k-heap",   "kisi2_modul.c",    "heap_push" },
    { "k-heap",   "kisi2_modul.c",    "heap_sift_up" },
    { "k-heap",   "kisi2_modul.c",    "heap_pop" },
    { "k-heap",   "kisi2_modul.c",    "heap_sift_down" },
    { "k-heap",   "kisi2_modul.c",    "heap_remove_by_id" },
    { "k-kuyruk", "kisi2_modul.c",    "wqueue_enqueue" },
    { "k-kuyruk", "kisi2_modul.c",    "wqueue_pop_fitting" },
    { "k-kuyruk", "kisi2_modul.c",    "wqueue_remove_by_id" },
    { "k-kuyruk", "kisi2_modul.c",    "wqueue_drop_expired" },
    { "k-yigin",  "kisi2_modul.c",    "stack_push" },
    { "k-yigin",  "kisi2_modul.c",    "stack_pop" },
    { "k-yigin",  "booking_engine.c", "system_undo" },
    { "k-yigin",  "booking_engine.c", "system_redo" },
    { "k-dij",    "kisi2_modul.c",    "graph_dijkstra" },
    { "k-dij",    "kisi2_modul.c",    "graph_min_distance" },
    { "k-dij",    "kisi2_modul.c",    "graph_add_edge" },
};

static bool kod_harf(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

/* Dosyayi satir satir bellege alir (satir sonundaki \r\n atilir). */
static char** kod_dosya_oku(const char* yol, int* out_n) {
    FILE* f = fopen(yol, "r");
    char tampon[KOD_SATIR_BOY];
    char** satir;
    int n = 0;
    *out_n = 0;
    if (f == NULL) return NULL;
    satir = (char**)malloc(sizeof(char*) * KOD_MAX_SATIR);
    if (satir == NULL) { fclose(f); return NULL; }
    while (n < KOD_MAX_SATIR && fgets(tampon, sizeof(tampon), f) != NULL) {
        size_t uz = strlen(tampon);
        bool tam = (uz > 0 && tampon[uz - 1] == '\n');
        while (uz > 0 && (tampon[uz - 1] == '\n' || tampon[uz - 1] == '\r')) tampon[--uz] = '\0';
        satir[n] = (char*)malloc(uz + 1);
        if (satir[n] == NULL) break;
        memcpy(satir[n], tampon, uz + 1);
        n++;
        if (!tam) {                      /* cok uzun satirin kalanini atla */
            int c;
            while ((c = fgetc(f)) != EOF && c != '\n') { }
        }
    }
    fclose(f);
    *out_n = n;
    return satir;
}

static void kod_dosya_birak(char** satir, int n) {
    int i;
    if (satir == NULL) return;
    for (i = 0; i < n; i++) free(satir[i]);
    free(satir);
}

/*
 * Fonksiyonun TANIMINI bulur (prototipini degil): satir basinda baslayan,
 * icinde "ad(" gecen ve ';' gelmeden '{' acan satir. Sonra suslu parantezleri
 * sayarak (yorum, metin ve karakter sabitlerindekileri saymadan) kapanan '}'
 * satirini bulur. Hemen ustundeki aciklama yorumunu da ekler.
 */
static bool kod_fonksiyon_bul(char** s, int n, const char* ad, int* out_bas, int* out_imza, int* out_bit) {
    size_t L = strlen(ad);
    int i, j, k;
    for (i = 0; i < n; i++) {
        const char* p = s[i];
        const char* q;
        int acilis = -1, derinlik = 0, bit = -1;
        bool blok_yorum = false;
        if (p[0] == ' ' || p[0] == '\t' || p[0] == '#' || p[0] == '/' || p[0] == '*' ||
            p[0] == '{' || p[0] == '}' || p[0] == '\0') continue;
        for (q = strstr(p, ad); q != NULL; q = strstr(q + 1, ad))
            if ((q == p || !kod_harf(q[-1])) && q[L] == '(') break;
        if (q == NULL) continue;
        /* imzadan sonra ilk gelen ';' mi '{' mi? */
        for (j = i; j < n && j < i + 8 && acilis < 0; j++) {
            const char* c = (j == i) ? q : s[j];
            for (; *c; c++) {
                if (*c == ';') { j = n; break; }
                if (*c == '{') { acilis = j; break; }
            }
        }
        if (acilis < 0) continue;            /* prototip ya da cagri: devam */
        /* suslu parantez esleme */
        for (j = acilis; j < n && bit < 0; j++) {
            const char* c = s[j];
            for (; *c && bit < 0; c++) {
                if (blok_yorum) { if (c[0] == '*' && c[1] == '/') { blok_yorum = false; c++; } continue; }
                if (c[0] == '/' && c[1] == '*') { blok_yorum = true; c++; continue; }
                if (c[0] == '/' && c[1] == '/') break;
                if (*c == '"' || *c == '\'') {
                    char t = *c;
                    for (c++; *c && *c != t; c++) if (*c == '\\' && c[1]) c++;
                    if (*c == '\0') break;
                    continue;
                }
                if (*c == '{') derinlik++;
                else if (*c == '}' && --derinlik == 0) bit = j;
            }
        }
        if (bit < 0) return false;
        /* ustteki yorum blogu (en fazla 30 satir) */
        k = i;
        if (k > 0) {
            const char* u = s[k - 1];
            size_t uz = strlen(u);
            while (uz > 0 && (u[uz - 1] == ' ' || u[uz - 1] == '\t')) uz--;
            if (uz >= 2 && u[uz - 2] == '*' && u[uz - 1] == '/') {
                int m;
                for (m = k - 1; m >= 0 && m >= i - 30; m--) {
                    if (strstr(s[m], "/*") != NULL) { k = m; break; }
                }
            } else {
                while (k > 0 && i - k < 30) {
                    const char* t = s[k - 1];
                    while (*t == ' ' || *t == '\t') t++;
                    if (t[0] == '/' && t[1] == '/') k--; else break;
                }
            }
        }
        *out_bas = k;
        *out_imza = i;
        *out_bit = bit;
        return true;
    }
    return false;
}

/* Kod satirini JSON metni olarak yazar: tab -> 4 bosluk, UTF-8 aynen. */
static void kod_satir_json(FILE* fp, const char* s) {
    fputc('"', fp);
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { fputc('\\', fp); fputc(c, fp); }
        else if (c == '\t') fputs("    ", fp);
        else if (c < 0x20) fputc(' ', fp);
        else if (c == '<') fputs("\\u003c", fp);
        else fputc(c, fp);
    }
    fputc('"', fp);
}

static void panel_kod_yaz(void) {
    size_t h, adet = sizeof(KOD_HEDEF) / sizeof(KOD_HEDEF[0]);
    const char* son_kart = "";
    char gecici[64];
    FILE* fp;
    snprintf(gecici, sizeof(gecici), "%s.tmp", GUI_KOD_DOSYASI);
    fp = fopen(gecici, "w");
    if (fp == NULL) return;
    fprintf(fp, "/* salon_paneli.c, program acilirken gercek .c dosyalarindan uretti - elle duzenlemeyin */\n");
    fprintf(fp, "window.SALON_KOD = {");
    for (h = 0; h < adet; h++) {
        const KodHedef* t = &KOD_HEDEF[h];
        int n = 0, bas = 0, imza = 0, bit = 0, i;
        char** s = kod_dosya_oku(t->dosya, &n);
        bool yeni_kart = strcmp(son_kart, t->kart) != 0;
        if (yeni_kart) fprintf(fp, "%s\n\"%s\":[", h ? "]," : "", t->kart);
        else fputc(',', fp);
        son_kart = t->kart;
        fprintf(fp, "{\"dosya\":\"%s\",\"ad\":\"%s\"", t->dosya, t->fonk);
        if (s == NULL) {
            fprintf(fp, ",\"yok\":\"dosya bulunamadi\"}");
        } else if (!kod_fonksiyon_bul(s, n, t->fonk, &bas, &imza, &bit)) {
            fprintf(fp, ",\"yok\":\"fonksiyon bulunamadi\"}");
        } else {
            fprintf(fp, ",\"bas\":%d,\"imza\":%d,\"satirlar\":[", bas + 1, imza + 1);
            for (i = bas; i <= bit; i++) {
                if (i > bas) fputc(',', fp);
                kod_satir_json(fp, s[i]);
            }
            fprintf(fp, "]}");
        }
        kod_dosya_birak(s, n);
    }
    fprintf(fp, "%s\n};\n", adet ? "]" : "");
    fclose(fp);
    remove(GUI_KOD_DOSYASI);
    rename(gecici, GUI_KOD_DOSYASI);
}

/*
 * "Depo" dugmesi: yapilarin bellekte GERCEKTEN nasil durdugu. Dugumlerin
 * adresleri, sol/sag/next isaretcileri, dizilerin indisleri ve kapasiteleri
 * calisan programin kendi belleginden okunur.
 */
static void adres_yaz(FILE* fp, const void* p) {
    if (p == NULL) fprintf(fp, "null");
    else fprintf(fp, "\"%llx\"", (unsigned long long)(size_t)p);
}

static void bellek_avl_yaz(FILE* fp, const AynaAVL* d, int* adet) {
    if (d == NULL || *adet >= 128) return;
    if ((*adet)++) fputc(',', fp);
    fprintf(fp, "{\"a\":"); adres_yaz(fp, d);
    fprintf(fp, ",\"id\":%d,\"h\":%d,\"l\":", d->res.id, d->height);
    adres_yaz(fp, d->left);  fprintf(fp, ",\"r\":");
    adres_yaz(fp, d->right); fputc('}', fp);
    bellek_avl_yaz(fp, d->left, adet);
    bellek_avl_yaz(fp, d->right, adet);
}

static void bellek_itv_yaz(FILE* fp, const AynaInterval* d, int* adet) {
    if (d == NULL || *adet >= 128) return;
    if ((*adet)++) fputc(',', fp);
    fprintf(fp, "{\"a\":"); adres_yaz(fp, d);
    fprintf(fp, ",\"id\":%d,\"oda\":%d,\"s\":%d,\"e\":%d,\"m\":%d,\"l\":",
            d->res.id, d->res.room_id, d->res.start_min, d->res.end_min, d->max_end);
    adres_yaz(fp, d->left);  fprintf(fp, ",\"r\":");
    adres_yaz(fp, d->right); fputc('}', fp);
    bellek_itv_yaz(fp, d->left, adet);
    bellek_itv_yaz(fp, d->right, adet);
}

static void bellek_yigin_yaz(FILE* fp, const ActionStack* st) {
    int i;
    fprintf(fp, "{\"items\":"); adres_yaz(fp, st->items);
    fprintf(fp, ",\"top\":%d,\"cap\":%d,\"eleman\":%d,\"dizi\":[", st->top, st->capacity, (int)sizeof(HistoryAction));
    for (i = 0; i <= st->top && i < 128; i++) {
        const HistoryAction* a = &st->items[i];
        fprintf(fp, "%s{\"a\":", i ? "," : ""); adres_yaz(fp, a);
        fprintf(fp, ",\"tip\":\"%s\",\"oid\":%d,\"once\":\"%c\",\"sid\":%d,\"sonra\":\"%c\",\"grup\":%d}",
                islem_adi(a->type), a->before_state.id, durum_harf(a->before_state.status),
                a->after_state.id, durum_harf(a->after_state.status), a->group_id);
    }
    fprintf(fp, "]}");
}

static void bellek_yaz(FILE* fp, const BookingSystem* sys) {
    const AynaAVL* avl_kok = (const AynaAVL*)(const void*)sys->avl_index.root;
    const AynaInterval* itv_kok = (const AynaInterval*)(const void*)sys->itree.root;
    const WaitNode* w;
    int i, j, adet;

    fprintf(fp, ",\n\"bellek\":{\"res\":%d", (int)sizeof(Reservation));

    fprintf(fp, ",\n\"avl\":");
    if (ayna_avl_say(avl_kok, 0) == sys->avl_index.count) {
        fprintf(fp, "{\"kok\":"); adres_yaz(fp, avl_kok);
        fprintf(fp, ",\"count\":%d,\"dugum\":%d,\"dugumler\":[", sys->avl_index.count, (int)sizeof(AynaAVL));
        adet = 0; bellek_avl_yaz(fp, avl_kok, &adet);
        fprintf(fp, "]}");
    } else fprintf(fp, "false");

    fprintf(fp, ",\n\"itv\":");
    if (ayna_itv_say(itv_kok, 0) == sys->itree.size) {
        fprintf(fp, "{\"kok\":"); adres_yaz(fp, itv_kok);
        fprintf(fp, ",\"size\":%d,\"dugum\":%d,\"dugumler\":[", sys->itree.size, (int)sizeof(AynaInterval));
        adet = 0; bellek_itv_yaz(fp, itv_kok, &adet);
        fprintf(fp, "]}");
    } else fprintf(fp, "false");

    fprintf(fp, ",\n\"heap\":{\"data\":"); adres_yaz(fp, sys->active_heap.data);
    fprintf(fp, ",\"size\":%d,\"cap\":%d,\"dizi\":[", sys->active_heap.size, sys->active_heap.capacity);
    for (i = 0; i < sys->active_heap.size && i < 128; i++) {
        const Reservation* r = &sys->active_heap.data[i];
        fprintf(fp, "%s{\"a\":", i ? "," : ""); adres_yaz(fp, r);
        fprintf(fp, ",\"id\":%d,\"oda\":%d,\"s\":%d,\"e\":%d}", r->id, r->room_id, r->start_min, r->end_min);
    }
    fprintf(fp, "]}");

    fprintf(fp, ",\n\"kuyruk\":{\"head\":"); adres_yaz(fp, sys->waitlist.head);
    fprintf(fp, ",\"tail\":"); adres_yaz(fp, sys->waitlist.tail);
    fprintf(fp, ",\"count\":%d,\"dugum\":%d,\"dugumler\":[", sys->waitlist.count, (int)sizeof(WaitNode));
    for (w = sys->waitlist.head, i = 0; w != NULL && i < 128; w = w->next, i++) {
        fprintf(fp, "%s{\"a\":", i ? "," : ""); adres_yaz(fp, w);
        fprintf(fp, ",\"id\":%d,\"oda\":%d,\"s\":%d,\"e\":%d,\"p\":%d,\"next\":",
                w->res.id, w->res.room_id, w->res.start_min, w->res.end_min, w->res.priority);
        adres_yaz(fp, w->next); fputc('}', fp);
    }
    fprintf(fp, "]}");

    fprintf(fp, ",\n\"undo\":"); bellek_yigin_yaz(fp, &sys->undo_stack);
    fprintf(fp, ",\n\"redo\":"); bellek_yigin_yaz(fp, &sys->redo_stack);

    /* Graf: komsuluk matrisi (adj_weight), 0 = koridor yok */
    fprintf(fp, ",\n\"graf\":{\"n\":%d,\"adj\":[", sys->room_graph.room_count);
    for (i = 0; i < sys->room_graph.room_count; i++) {
        fprintf(fp, "%s[", i ? "," : "");
        for (j = 0; j < sys->room_graph.room_count; j++)
            fprintf(fp, "%s%d", j ? "," : "", sys->room_graph.adj_weight[i][j]);
        fputc(']', fp);
    }
    fprintf(fp, "]}}");
}

void panel_gui_yaz(const BookingSystem* sys, const char* komut) {
    int n = 0, i, j, a, b, adet = 0, ilk;
    Reservation* kayit = kayitlari_al(sys, &n);
    GuiIz* simdi;
    const WaitNode* w;
    FILE* fp;
    char gecici[64];

    /* 1) Simdiki "iz" listesi: AVL'deki kayitlar + bekleme kuyrugundakiler */
    simdi = (GuiIz*)malloc(sizeof(GuiIz) * (size_t)(n + sys->waitlist.count + 1));
    if (simdi == NULL) { free(kayit); return; }
    for (i = 0; i < n; i++) {
        simdi[adet].id = kayit[i].id;
        simdi[adet].oda = kayit[i].room_id;
        simdi[adet].durum = durum_harf(kayit[i].status);
        adet++;
    }
    for (w = sys->waitlist.head; w != NULL; w = w->next) {
        bool zaten = false;
        for (j = 0; j < n; j++) if (kayit[j].id == w->res.id) { zaten = true; break; }
        if (zaten) continue;
        simdi[adet].id = w->res.id;
        simdi[adet].oda = w->res.room_id;
        simdi[adet].durum = 'P';
        adet++;
    }

    /* Ilk yazimda bir kez: gercek kaynak kodlari gui_kod.js'e (Kod dugmesi icin) */
    {
        static bool kod_yazildi = false;
        if (!kod_yazildi) { panel_kod_yaz(); kod_yazildi = true; }
    }

    if (komut != g_son_komut) snprintf(g_son_komut, sizeof(g_son_komut), "%s", komut ? komut : "");
    snprintf(gecici, sizeof(gecici), "%s.tmp", GUI_DURUM_DOSYASI);
    fp = fopen(gecici, "w");
    if (fp == NULL) { free(kayit); free(simdi); return; }

    g_gui_seq++;

    fprintf(fp, "/* salon_paneli.c tarafindan otomatik yazildi - elle duzenlemeyin */\n");
    fprintf(fp, "window.SALON_DURUM = {\n\"seq\":%ld,\"kapandi\":false,\"saat\":%d,\"salonSayisi\":%d,\n\"komut\":",
            g_gui_seq, sys->current_min, sys->room_count);
    json_metin(fp, komut);

    /* 2) Kenarlar (koridorlar): komsuluk matrisinin ust ucgeni */
    fprintf(fp, ",\n\"kenarlar\":[");
    ilk = 1;
    for (a = 0; a < sys->room_count; a++) {
        for (b = a + 1; b < sys->room_count; b++) {
            int wgt = sys->room_graph.adj_weight[a][b];
            if (wgt > 0 && wgt < GRAPH_INF) {
                fprintf(fp, "%s[%d,%d,%d]", ilk ? "" : ",", a, b, wgt);
                ilk = 0;
            }
        }
    }
    fprintf(fp, "],\n\"kayitlar\":[");

    /* 3) Kayitlar */
    ilk = 1;
    for (i = 0; i < n; i++) {
        kayit_json(fp, &kayit[i], durum_harf(kayit[i].status), ilk);
        ilk = 0;
    }
    for (w = sys->waitlist.head; w != NULL; w = w->next) {
        bool zaten = false;
        for (j = 0; j < n; j++) if (kayit[j].id == w->res.id) { zaten = true; break; }
        if (zaten) continue;
        kayit_json(fp, &w->res, 'P', ilk);
        ilk = 0;
    }

    /* 4) Senin (Kisi 2) veri yapilarin: heap dizisi, kuyruk sirasi, undo/redo */
    fprintf(fp, "],\n\"heap\":[");
    for (i = 0; i < sys->active_heap.size; i++) {
        fprintf(fp, "%s%d", i ? "," : "", sys->active_heap.data[i].id);
    }
    fprintf(fp, "],\n\"kuyruk\":[");
    for (w = sys->waitlist.head, i = 0; w != NULL; w = w->next, i++) {
        fprintf(fp, "%s%d", i ? "," : "", w->res.id);
    }
    fprintf(fp, "],\n\"undo\":");
    yigin_json(fp, &sys->undo_stack);
    fprintf(fp, ",\n\"redo\":");
    yigin_json(fp, &sys->redo_stack);

    /* 5) Secim ve en kisa yol */
    fprintf(fp, ",\n\"secili\":%d,\"secimYeni\":%s,\"yol\":[", g_secili,
            g_secim_yeni ? "true" : "false");
    for (i = 0; i < g_yol_adim; i++) fprintf(fp, "%s%d", i ? "," : "", g_yol[i]);
    fprintf(fp, "],\"yolMaliyet\":%d,\"yolYeni\":%s,\n", g_yol_maliyet,
            g_yol_yeni ? "true" : "false");

    /* 6) Degisimler (diff): onceki komuta gore ne degisti? */
    fprintf(fp, "\"degisim\":[");
    ilk = 1;
    if (g_iz_var) {
        for (i = 0; i < adet; i++) {
            char once = '-';
            for (j = 0; j < g_onceki_iz_adet; j++) {
                if (g_onceki_iz[j].id == simdi[i].id) { once = g_onceki_iz[j].durum; break; }
            }
            if (once != simdi[i].durum) {
                fprintf(fp, "%s{\"id\":%d,\"oda\":%d,\"once\":\"%c\",\"sonra\":\"%c\"}",
                        ilk ? "" : ",", simdi[i].id, simdi[i].oda, once, simdi[i].durum);
                ilk = 0;
            }
        }
        for (j = 0; j < g_onceki_iz_adet; j++) {        /* kaybolanlar (orn. suresi gecen talep) */
            bool var = false;
            for (i = 0; i < adet; i++) if (simdi[i].id == g_onceki_iz[j].id) { var = true; break; }
            if (!var) {
                fprintf(fp, "%s{\"id\":%d,\"oda\":%d,\"once\":\"%c\",\"sonra\":\"-\"}",
                        ilk ? "" : ",", g_onceki_iz[j].id, g_onceki_iz[j].oda, g_onceki_iz[j].durum);
                ilk = 0;
            }
        }
    }
    fprintf(fp, "],\n\"ekVurgu\":[");
    for (i = 0; i < g_ek_vurgu_adet; i++) fprintf(fp, "%s%d", i ? "," : "", g_ek_vurgu[i]);
    fprintf(fp, "],\n\"isimler\":{");
    for (i = 0; i < g_kul_adet; i++) {
        fprintf(fp, "%s\"%d\":", i ? "," : "", g_kul[i].id);
        json_metin(fp, g_kul[i].ad);
    }
    fprintf(fp, "},\n\"ara\":%s,\"mod\":", g_ara_yazim ? "true" : "false");
    json_metin(fp, g_mod);
    fprintf(fp, ",\"bilgiTur\":");
    json_metin(fp, g_bilgi_tur);
    fprintf(fp, ",\"bilgi\":");
    json_metin(fp, g_bilgi);
    fprintf(fp, ",\n\"oneriler\":[");
    for (i = 0; i < g_oneri_adet; i++) {
        fprintf(fp, "%s{\"oda\":%d,\"bas\":%d,\"bit\":%d,\"mesafe\":%d}", i ? "," : "",
                g_oneri[i].room_id, g_oneri[i].start_min, g_oneri[i].end_min, g_oneri[i].travel_cost);
    }
    fprintf(fp, "],\n\"taslak\":");
    if (g_taslak_oda >= 0) {
        fprintf(fp, "{\"oda\":%d,\"bas\":%d,\"bit\":%d,\"cakisma\":%s}",
                g_taslak_oda, g_taslak_bas, g_taslak_bit, g_taslak_cakisma ? "true" : "false");
    } else {
        fprintf(fp, "null");
    }
    perde_arkasi_yaz(fp, sys);
    bellek_yaz(fp, sys);
    fprintf(fp, "\n};\n");
    fclose(fp);

    /* Yarim yazilmis dosya okunmasin diye: once .tmp'ye yaz, sonra adini degistir */
    remove(GUI_DURUM_DOSYASI);
    rename(gecici, GUI_DURUM_DOSYASI);

    /* 7) Bir sonraki karsilastirma icin izi sakla, tek seferlik isaretleri sifirla */
    free(g_onceki_iz);
    g_onceki_iz = simdi;
    g_onceki_iz_adet = adet;
    g_iz_var = true;
    g_yol_yeni = false;
    g_secim_yeni = false;
    g_ek_vurgu_adet = 0;
    g_taslak_oda = -1;
    g_mod[0] = '\0';
    g_bilgi_tur[0] = '\0';
    g_bilgi[0] = '\0';
    g_oneri_adet = 0;
    free(kayit);
}

void panel_gui_kapat(void) {
    FILE* fp = fopen(GUI_DURUM_DOSYASI, "w");
    if (fp != NULL) {
        fprintf(fp, "window.SALON_DURUM = {\"seq\":%ld,\"kapandi\":true};\n", g_gui_seq + 1);
        fclose(fp);
    }
    free(g_onceki_iz);
    g_onceki_iz = NULL;
    g_onceki_iz_adet = 0;
}

void panel_gui_taslak(const BookingSystem* sys, int oda, int bas_dk, int bit_dk) {
    if (oda < 0 || oda >= sys->room_count) return;
    g_taslak_oda = oda;
    g_taslak_bas = bas_dk;
    g_taslak_bit = bit_dk;
    g_taslak_cakisma = (bas_dk >= 0 && bit_dk > bas_dk) &&
                       itree_has_conflict(&sys->itree, oda, bas_dk, bit_dk);
    panel_gui_ara_yaz(sys);
}

void panel_gui_ara_yaz(const BookingSystem* sys) {
    g_ara_yazim = true;
    panel_gui_yaz(sys, g_son_komut);
    g_ara_yazim = false;
}
