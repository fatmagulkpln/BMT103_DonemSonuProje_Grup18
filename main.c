#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>     

#define MAKS_KAYIT 1000 /* Santral dosyasindan okuyabilecegimiz en fazla gorusme sayisi */
#define TEL_BOYUT 15    /* Telefon numarasi dizisi icin guvenli boyut (11 hane + null karakter + pay) */

/* Tek bir telefon gorusmesinin bilgilerini bir arada tutan yapi */
struct Gorusme {
    char arayan[TEL_BOYUT]; /* Aramayi baslatan telefon numarasi */
    char aranan[TEL_BOYUT]; /* Cagriyi alan telefon numarasi */
    double sure;            /* Gorusme suresi (dakika cinsinden ondalik sayi) */
};

/*
 * Girilen telefon numarasinin 031224666XX formatinda (11 haneli)
 * bir kampus numarasi olup olmadigini denetler.
 * Gecerliyse 1, degilse 0 dondurur.
 */
int telefonKontrolEt(const char *telefon) {
    /* Numara tam 11 karakter degilse (eksik veya fazlaysa) gecersizdir */
    if (strlen(telefon) != 11) {
        return 0;
    }

    /* Ilk 9 hane sabit "031224666" kampus onekiyle eslesmeli */
    if (strncmp(telefon, "031224666", 9) != 0) {
        return 0;
    }

    /*
     * 10. ve 11. haneler (indis 9 ve 10) rakam olmali.
     * unsigned char donusumu, negatif char degerlerinde isdigit'in
     * tanimsiz davranis uretmesini engellemek icindir.
     */
    if (!isdigit((unsigned char)telefon[9]) || !isdigit((unsigned char)telefon[10])) {
        return 0;
    }

    /* Tum kosullar saglandiysa kampus numarasidir */
    return 1;
}

/*
 * Dosyadan metin olarak okunan sureyi ("10,40" veya "10.40")
 * guvenli sekilde double turune cevirir.
 * Basariliysa 1 ve sonucu *sonuc adresine yazar, hataliysa 0 dondurur.
 */
int sureCevir(const char *metin, double *sonuc) {
    char kopya[64];         /* Virgulu noktaya cevirmek icin gecici metin dizisi */
    size_t uzunluk = strlen(metin); /* Gelen metnin karakter sayisi ('\0' haric) */

    /* Bos metin veya kopya dizisine sigmayacak kadar uzun metin reddedilir */
    if (uzunluk == 0 || uzunluk >= sizeof(kopya)) {
        return 0;
    }

    /* Ondalik ayiraci farkindan etkilenmemek icin virgulleri noktaya cevir */
    for (size_t i = 0; i < uzunluk; i++) {
        if (metin[i] == ',') {
            kopya[i] = '.';
        } else {
            kopya[i] = metin[i];
        }
    }
    kopya[uzunluk] = '\0'; /* C metinlerinin sonunu belirten null karakteri ekle */

    char *bitisAdresi = NULL;               /* Sayinin bittigi yeri tutacak isaretci */
    double deger = strtod(kopya, &bitisAdresi); /* Metni ondalik sayiya donustur */

    /* Hic sayi okunamamissa veya sonunda fazladan gecersiz karakter kalmissa hata */
    if (bitisAdresi == kopya || *bitisAdresi != '\0') {
        return 0;
    }

    /* Cevrilen degeri cagiran fonksiyondaki degiskene yaz */
    *sonuc = deger;
    return 1;
}

/*
 * Okunan tum gorusme kayitlarini tarayarak hedef telefon numarasi icin:
 * - toplam arama suresini
 * - toplam aranma suresini
 * - tek seferde en uzun konusulan sureyi ve karsi tarafin numarasini
 * hesaplar ve isaretciler (pointer) araciligiyla disariya aktarir.
 */
void gorusmeleriAnalizEt(const struct Gorusme *kayitlar,
                         int kayitSayisi,
                         const char *hedefTelefon,
                         double *toplamArama,
                         double *toplamAranma,
                         double *enUzunSure,
                         char *enUzunTelefon,
                         int *gorusmeVarMi) {
    /* Baslangic degerlerini sifirla */
    *toplamArama = 0.0;
    *toplamAranma = 0.0;
    *enUzunSure = -1.0; /* 0.0 sureli kayitlar bile ilk eslesmede secilebilsin diye */
    *gorusmeVarMi = 0;
    enUzunTelefon[0] = '\0';

    /* Kayit dizisini isaretci aritmetigi kullanarak tek tek gez */
    for (int i = 0; i < kayitSayisi; i++) {
        const struct Gorusme *aktif = kayitlar + i;

        /* Hedef numara arayan tarafsa toplam arama suresine ekle */
        if (strcmp(aktif->arayan, hedefTelefon) == 0) {
            *toplamArama += aktif->sure;
            *gorusmeVarMi = 1;

            /* Simdiye kadarki en uzun gorusmeyi gectiyse kaydi guncelle */
            if (aktif->sure > *enUzunSure) {
                *enUzunSure = aktif->sure;
                strcpy(enUzunTelefon, aktif->aranan);
            }
        }

        /* Hedef numara aranan tarafsa toplam aranma suresine ekle */
        if (strcmp(aktif->aranan, hedefTelefon) == 0) {
            *toplamAranma += aktif->sure;
            *gorusmeVarMi = 1;

            /* Simdiye kadarki en uzun gorusmeyi gectiyse kaydi guncelle */
            if (aktif->sure > *enUzunSure) {
                *enUzunSure = aktif->sure;
                strcpy(enUzunTelefon, aktif->arayan);
            }
        }
    }
}

int main(void) {
    const char *dosyaAdi = "santral.txt";
    FILE *dosya = fopen(dosyaAdi, "r"); /* Dosyayi sadece okuma modunda ac */

    /* Dosya acilamazsa kullaniciyi bilgilendirip programi sonlandir */
    if (dosya == NULL) {
        printf("Hata!! %s bulunamadi veya acilamadi.\n", dosyaAdi);
        return 1;
    }

    struct Gorusme kayitlar[MAKS_KAYIT]; /* Okunan gorusmeleri saklayan dizi */
    int kayitSayisi = 0;                 /* Gecerli olarak okunan satir sayisi */
    char satir[256];                     /* Dosyadan satir satir okuma tamponu */

    /* Satir sonu/virgul/bozuk satir sorunlarini azaltmak icin fgets ile oku */
    while (kayitSayisi < MAKS_KAYIT && fgets(satir, sizeof(satir), dosya) != NULL) {
        char arayan[TEL_BOYUT];
        char aranan[TEL_BOYUT];
        char sureMetni[64];
        double sure = 0.0;

        /* Satirdan 3 alan ayikla ve sureyi guvenli sekilde sayiya cevir */
        if (sscanf(satir, "%14s %14s %63s", arayan, aranan, sureMetni) == 3 &&
            sureCevir(sureMetni, &sure)) {
            strcpy(kayitlar[kayitSayisi].arayan, arayan);
            strcpy(kayitlar[kayitSayisi].aranan, aranan);
            kayitlar[kayitSayisi].sure = sure;
            kayitSayisi++;
        }
    }

    fclose(dosya); /* Isimiz bitince dosyayi kapat */

    char girilenTelefon[20];

    /* Kullanici gecerli bir kampus numarasi girene kadar tekrar iste */
    while (1) {
        printf("Telefon numarasini giriniz:\n");
        if (scanf("%19s", girilenTelefon) != 1) {
            return 1; /* Girdi akisi okunamazsa cik */
        }

        if (telefonKontrolEt(girilenTelefon) == 1) {
            break; /* Gecerli numara alindi, donguden cik */
        }

        printf("Hata!! Bu telefon numarasi kampuse ait degildir.\n");
    }

    /* Analiz sonuclarini tutacak degiskenler */
    double toplamArama = 0.0;
    double toplamAranma = 0.0;
    double enUzunSure = 0.0;
    char enUzunTelefon[TEL_BOYUT];
    int gorusmeVarMi = 0;

    /* Kayitlar uzerinde istatistikleri hesapla */
    gorusmeleriAnalizEt(kayitlar,
                        kayitSayisi,
                        girilenTelefon,
                        &toplamArama,
                        &toplamAranma,
                        &enUzunSure,
                        enUzunTelefon,
                        &gorusmeVarMi);

    /* Sonuclari ekrana yazdir */
    printf("-----------\n");
    if (gorusmeVarMi == 0) {
        printf("Bu telefon numarasi hic gorusme yapmamistir\n");
    } else {
        printf("%s numarali telefon\n", girilenTelefon);
        printf("Toplam arama suresi : %.2f\n", toplamArama);
        printf("Toplam aranma suresi : %.2f\n", toplamAranma);
        printf("Bir defada en uzun sure konusulan telefon : %s (%.2f dk)\n",
               enUzunTelefon,
               enUzunSure);
    }

    return 0;
}