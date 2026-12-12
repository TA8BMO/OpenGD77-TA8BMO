# P25 Trunk Dinleme Planı — MD-UV380/390 PLUS 10W (All Mode)

Durum: 11 Aralık 2026, 17:36. T0 ve T1 yapıldı: alıcı `rfP25Tsbk`, `rfP25Follow`, `rfFecTrellis`; telsize bağlayan
katman `p25Trunk.c`, frekans değişimi `p25RxTest.c` (`trk...`). Yapay sistemle PC testi 13/13 (`sim/host/test_trunk.c`).
**Gerçek bir trunk sisteminde denenmedi.** Menü satırı listenin sonunda. Gönderme tarafı derlemede kapalı.

## 0. Özet

Yalnızca dinleme. Telsiz P25 Phase 1 trunk sisteminin kontrol kanalını tutar, konuşma başlayınca ses kanalına geçer,
bitince geri döner.

P25'te zaten kullandığımız RadioFoundry projesinde (MIT) bu işin iki ana parçası hazır:

- `p25_tsbk.c/.h`: kontrol kanalı mesajlarını ve kanal numaralarını çözer (28 KB kaynak).
- `p25_follow.c/.h`: kontrol kanalını arar, tutar, konuşmayı takip eder (46 KB kaynak).

Bizdeki `rfP25Rx.c` aynı projeden alındı ve trunk için yeri kapalı olarak duruyor (`CONFIG_P25_TRUNK`).

## 1. Sınırlar

- **Gönderme yok.** `P25_FOLLOW_TX` hiçbir zaman açılmaz, `send` kancası boş bırakılır. Trunk açıkken PTT yayına geçmez,
  "Trunk: dinleme" yazar. Sisteme kayıt ya da kanal isteği gönderilmez.
- **Şifreli konuşma yok.** `P25_FOLLOW_SKIP_ENC` her zaman açık: atlanır, ses verilmez.
- **Phase 2 (TDMA) yok.** Ses kanalı TDMA ise atlanır. Kontrol kanalı yine çözülebilir.
- **700/800 MHz yok.** Telsiz yalnızca VHF ve UHF alır; P25 trunk sistemlerinin çoğu başka ülkelerde 700/800 MHz'tedir.
- Doğrusal modülasyonlu (LSM/CQPSK) çok vericili sistemlerde alma kötü olabilir; alıcımız C4FM için.
- Dinleme izni kullanıcının sorumluluğundadır. Amatör ya da dinlemesine izin verilen sistemler için.

## 2. Telsizde ne görünecek

- Dijital Modlar menüsüne tek satır: **P25 Trunk: Kapalı / Seçili TG / Tüm TG**. Varsayılan Kapalı.
- Kontrol kanalının frekansı: o anki kanalın ya da VFO'nun frekansı. Ayrı liste yok.
- Ekranda: aranırken "KK araniyor", tutulunca sistem ve saha numarası, konuşmada TG ve arayan kimlik.
- Kapalıyken P25 modu bugünkü gibi çalışır.

## 3. Kod

1. İki dosya çifti lisans başlıklarıyla alınır, gönderme kısmı derlemeye girmeyecek şekilde kapatılır. Kod kodeğin
   arkasındaki flaşa gider (orada yer var).
2. `p25RxTest.c`: kontrol birimleri takipçiye verilir; `tune` isteği HR-C6000 görevinde uygulanır: AT1846S frekansı
   değişir, yumuşak modem sıfırlanır, `p25_follow_retuned` çağrılır.
3. Mod kapanınca, kanal değişince ya da menüden kapatılınca kanalın kendi frekansına dönülür.
4. Takip durumu mod arenasında (CCM), ana RAM kullanılmaz.

## 4. Riskler

| Risk | Olasılık | Not |
|---|---|---|
| Denenecek sistem bulunamaması | Yüksek | Havada doğrulamanın tek yolu gerçek bir sistem. Yoksa yalnızca PC sınaması kalır |
| Konuşmanın başının kaçması | Orta | Geçiş süresi bu telsizde ölçülmedi. Sistem duyuruyu tekrarladığı için geç de olsa girilir |
| Frekans kaldığı yerde kalması | Düşük | Her çıkış yolunda kanalın frekansına dönülür |
| Normal P25'in bozulması | Düşük | Trunk kapalıyken eski yol; PC'de karşılaştırılır |

## 5. Aşamalar

| Aşama | İş | Bitti sayılması için |
|---|---|---|
| T0 | Dosyaları al, PC'de yapay kontrol kanalı ve konuşma ile sına | Arama, takip, dönüş, şifreliyi atlama doğru |
| T1 | Telsize bağla, menü, ekran, derle | Derleme temiz, kodek yerinde, PTT kapalı |
| T2 | Kullanıcının denemesi | Normal P25 aynı; bir trunk sistemi varsa konuşma takip edilir |

## Kaynaklar

- https://github.com/RadioFoundry/RadioFoundry (MIT): `core/p25/p25_tsbk.*`, `core/p25/p25_follow.*`, `docs/spec/p25-trunking.md`
