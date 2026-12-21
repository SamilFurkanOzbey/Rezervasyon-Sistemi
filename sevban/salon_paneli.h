/*
 * salon_paneli.h
 * Kisi 2 - Gorsel Salon Paneli (konsol icin canli salon haritasi)
 *
 * Ne yapar?
 *   Ana menunun HEMEN YANINA, salonlari kutu kutu cizen canli bir harita koyar.
 *   Her kutuda: salon su an DOLU mu BOS mu, kimde ve ne zamana kadar,
 *   gunluk doluluk seridi (08:00-20:00) ve bekleme sirasindaki talep sayisi gorunur.
 *   Her komuttan sonra harita yeniden cizilir; durumu degisen salon sari "*" ile isaretlenir.
 *
 * Etkilesim:
 *   s <no>   : Salon secer. Secili salon kalin cerceveyle cizilir ve altina
 *              ayrintili salon karti basilir (gunluk program, bekleyenler,
 *              komsu salonlar, Dijkstra ile diger salonlara en kisa yollar).
 *              [1] Rezervasyon Yap sihirbazinda Enter'a basinca secili salon kullanilir.
 *   panel    : Konsol haritasini acar / kapatir (varsayilan: kapali, cunku GUI var).
 *              panel ascii | panel utf8 : cizim karakterleri.
 *
 * Onemli: Bu dosya HICBIR veri yapisini degistirmez; sadece okur ve cizer.
 *   - Kayitlar : AVL agacinin inorder ciktisi (avl_export_inorder)      O(n)
 *   - Bekleyen : Bekleme kuyrugu bagli listesinin uzerinde yurume        O(w)
 *   - Koridor  : Graf komsuluk matrisi (adj_weight)                      O(V^2)
 *   - Yol      : graph_dijkstra + graph_reconstruct_path                 O(V^2)
 */

#ifndef SALON_PANELI_H
#define SALON_PANELI_H

#include <stdbool.h>
#include <stddef.h>
#include "kisi3_sozlesme.h"

/* Konsolu hazirlar (Windows'ta UTF-8 cizim karakterleri icin kod sayfasini ayarlar). */
void panel_konsol_hazirla(bool renk_aktif);

/* Menu satirlarini (sol) ve salon haritasini (sag) yan yana basar.
 * Terminal dar ise haritayi menunun altina basar. Panel kapaliysa sadece menuyu basar. */
void panel_menu_ile_yazdir(const BookingSystem* sys, const char* const* menu_satirlari, int satir_sayisi);

/* "s" komutu: salon secimi + ayrintili salon karti. no < 0 ise secimi kaldirir. */
void panel_salon_sec(const BookingSystem* sys, int salon_no);

/* Secili salon numarasi (secim yoksa -1). */
int  panel_secili_salon(void);

/* Son bulunan en kisa yolu haritada isaretlemek icin kaydeder. */
void panel_yol_kaydet(const int* yol, int adim, int maliyet);

/* "panel" komutu: arg NULL ise ac/kapa, "ascii" / "utf8" ise cizim karakterlerini degistirir. */
void panel_komutu(const char* arg);

/* ---------------- GUI koprusu (salon_gui.html icin) ----------------
 * Her komuttan sonra programin o anki durumunu "gui_durum.js" dosyasina yazar.
 * salon_gui.html bu dosyayi yarim saniyede bir okur ve degisen salonlari,
 * kayitlari ve koridorlari FOSFORLA isaretler. GUI hicbir hesap yapmaz,
 * butun is C tarafinda (cmd) yapilir; GUI sadece gosterir. */
#define GUI_DURUM_DOSYASI "gui_durum.js"

/* komut: kullanicinin cmd'ye yazdigi satir (orn. "book 0 101 09:30 10:30" veya "1") */
void panel_gui_yaz(const BookingSystem* sys, const char* komut);

/* Bir sonraki GUI yazimi icin ek fosfor isareti (orn. "find 3" -> kayit #3) */
void panel_gui_vurgu_kayit(int res_id);

/* [1] sihirbazi sirasinda anlik on izleme: kullanici salon numarasini girince
 * (bas/bit = -1) salon hafifce isaretlenir; saat araligini da girince cizelgede
 * taslak cubuk cizilir. Cakisma kontrolu interval tree ile C tarafinda yapilir. */
void panel_gui_taslak(const BookingSystem* sys, int oda, int bas_dk, int bit_dk);
/* Rezervasyon talebinden hemen ONCE cagrilir: interval agacindaki cakisma
 * sorgusunun adimlarini (bakilan/atlanan dugumler) GUI icin kaydeder. */
void panel_gui_itv_sorgu(const BookingSystem* sys, int oda, int bas_dk, int bit_dk);

/* Komut sirasindaki ara adimlari GUI'de gostermek icin:
 *  panel_gui_mod     : "liste-all" / "liste-active" / "liste-waitlist" / "iptal-sec"
 *  panel_gui_bilgi   : tur = "hata" veya "kaydet", metin = kullaniciya gosterilecek aciklama
 *  panel_gui_oneriler: salon doluyken motorun sundugu alternatif bos zamanlar
 *  panel_gui_ara_yaz : komut bitmeden (kullanici cevap beklerken) pencereyi hemen gunceller */
void panel_gui_mod(const char* mod);
void panel_gui_bilgi(const char* tur, const char* metin);
void panel_gui_oneriler(const TimeSuggestion* oneriler, int adet);
void panel_gui_ara_yaz(const BookingSystem* sys);

/* Program kapanirken GUI'ye "cmd kapandi" bilgisini yazar. */
void panel_gui_kapat(void);

/* ---------------- Kullanici adlari ----------------
 * Ortak sozlesmede (common.h) kullanici bir SAYI (user_id). Sozlesmeyi bozmamak icin
 * isimleri burada kucuk bir "defter"de tutuyoruz: isim <-> numara.
 * Kullanici sadece adini yazar, numarayi sistem kendisi verir.
 * Defter "kullanicilar.csv" dosyasinda saklanir (id,isim). */
#define KULLANICI_DOSYASI "kullanicilar.csv"

void        panel_kullanicilari_yukle(const char* dosya);
/* Isme ait numarayi dondurur; isim yeni ise yeni numara verir ve dosyaya ekler (-1: gecersiz isim). */
int         panel_kullanici_id(const BookingSystem* sys, const char* isim);
/* Numaranin ismi; defterde yoksa "Kullanici 105" gibi bir metin. */
const char* panel_kullanici_adi(int user_id);
/* Konsoldan okunan metni UTF-8'e cevirir (Windows'ta Turkce harfler icin). */
void        panel_girdi_utf8(char* metin, size_t boyut);
/* Metnin ekranda kapladigi sutun sayisi (UTF-8 ve renk kodlari dahil dogru sayar). */
int         panel_gorunen_genislik(const char* metin);

#endif /* SALON_PANELI_H */
