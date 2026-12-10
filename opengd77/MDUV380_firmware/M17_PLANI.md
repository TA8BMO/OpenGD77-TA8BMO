# M17 Planı — MD-UV380/390 PLUS 10W (All Mode)

Durum: 10 Aralık 2026. Bu belge yalnızca plandır; kod yazılmadı.

## 0. Özet

M17 bu telsize **donanım değişikliği olmadan** eklenebilir. İki yol da bugün P25, YSF ve NXDN'de çalışıyor:
- **Alma:** HR-C6000'in FM kopyası (8 kHz ayırıcı örnekleri) → yazılım modem → çerçeveleyici.
- **Gönderme:** HR-C6000'in "fiziksel katman" 4FSK gönderimi. 4800 sembol/s, DMR dibit eşlemesi; M17 de aynı eşlemeyi kullanıyor.

Yeni ve büyük olan tek parça **Codec2 3200** ses kodlayıcısı.

En büyük dış risk teknik değil:
- **MMDVM projesi (G4KLX) M17'yi Temmuz 2025'te kaldırdı.**
- Pi-Star'daki M17'nin hâlâ çalıştığı, kod yazılmadan önce doğrulanmalı (Faz 0.1).

---

## 1. Telsizin bugünkü durumu (ölçülmüş, 10 Aralık 03:38 derlemesi)

| Bellek | Boş |
|---|---|
| Ana RAM (DMA erişebilir) | **≈ 20,1 KB** (20 648 B) |
| CCM (yalnız işlemci) | **≈ 18,7 KB** (19 152 B) |
| Dahili flash | **≈ 153 KB** (156 908 B; 976 KB'nin 842 KB'si dolu, 310 KB'si AMBE codec yeri) |
| Mod arenası (CCM) | 10 072 B; bugün P25/YSF/NXDN'nin |

### M17'nin oturacağı hazır parçalar

| Parça | Bugün | M17'de |
|---|---|---|
| HR-C6000 fiziksel katman TX | P25/YSF/NXDN'de çalışıyor | Aynen kullanılır. Sapma 2400 Hz (0x45/0x46 çifti ölçeklenir, kalibrasyona dokunulmaz) |
| FM kopyası → `rfAirSoftmodem` → `rfAirFramer` | P25/YSF/NXDN almada çalışıyor; yumuşak değer de veriyor | M17 senkron kalıpları için yeni bir "air profile" |
| K=5, r=1/2 evrişim kodu + Viterbi (`rfNxdn.c`) | NXDN'de çalışıyor. Polinomlar M17 ile **birebir aynı** (g1 = 1+D³+D⁴, g2 = 1+D+D²+D⁴) | Yumuşak karara ve 244 adıma genişletilir; delme (P1/P2) eklenir |
| Golay(24,12) (`rfFecGolay.c`) | P25'te | LICH |
| Ses hattı: mikrofon → 20 ms / 160 örnek → seviye kontrolü → kodlayıcı; çözücü → hoparlör | P25 IMBE yolu | Codec2 3200 de 20 ms / 160 örnek / 8 kHz: **birebir oturur** |
| `allModeTest.c`: M17 test gönderimi (preamble, LSF, 1 s Codec2 sessizliği, EOT) | Kodda var, menüye bağlı değil | Faz 0.4: Codec2'ye yatırım yapmadan önce fiziksel katman doğrulaması |
| `tools/allmode/gen_test_frames.py`: M17 LSF, LICH, serpiştirme, karıştırma | Var | Test vektörü kaynağı |
| Mod arenası (`modeArena`) | Var | M17, DIGITAL sahibi olarak girer |
| NXDN Frk / NXDN Tara | Yeni | Bulunan taşıyıcı kayması M17'ye de uygulanır |

---

## 2. Dış dünya: M17'nin 2026'daki durumu

- **MMDVM M17'yi kaldırdı (Temmuz 2025).**
  - MMDVMHost'tan M17 kodu çıktı; M17Gateway ve M17Client da depodan kaldırıldı.
  - WPSD tabanlı M17 hotspot'ları uyarısız bozuldu.
  - M17 Project kendi çatallarını (MMDVM_HS, MMDVMHost) sürdürüyor; MMDVMHost çatalı "donmuş" durumda.
- **Pi-Star (4.1.8, pano 20261121).**
  - Yapılandırma sayfasında "M17 Mode" hâlâ görünüyor.
  - İçindeki MMDVMHost ikili dosyasında M17'nin kalıp kalmadığı **bilinmiyor**.
- **Hotspot ürün yazılımı (MMDVM_HS v1.5.2, TCXO 14,7456 MHz).**
  - M17 alıcısı var. ADF7021'de M17 için AFC kapalı (REG10 0x049E472A, NXDN ile aynı).
  - Fark sapmada: M17'nin iç sembolü 800 Hz. Frekans kayması toleransı bu yüzden NXDN'den yaklaşık **2,3 kat geniş** (±800 Hz'e karşı ±350 Hz).
- **Alternatif hotspot yazılımları.** İkisi de Pi-Star'ın yerine, ayrı SD kartta çalışır:
  - `m17-gateway` (DK1MI kurulum betiği + pano): MMDVM modem destekliyor, ama M17 Project'in MMDVM_HS çatalı ürün yazılımını istiyor.
  - `mspot` (N7TAE): şimdilik CC1200 HAT; MMDVM desteği ayrı bir dalda.
- **Spec.**
  - Sahada kullanılan sürüm **v2.x** (v2.0, Ağustos 2025).
  - v3 taslağı (Kasım 2025) TYPE alanını geriye uyumsuz biçimde değiştiriyor. Eylül 2026'da geriye uyumlu bir alternatif önerildi; v3 kesinleşmedi.
- **v2 TYPE alanı:**

  | Bit | Anlam |
  |---|---|
  | 0 | Paket/akış (1 = akış) |
  | 1–2 | Veri türü (10 = Codec2 3200 ses) |
  | 3–4 | Şifreleme türü |
  | 5–6 | Şifreleme alt türü |
  | 7–10 | CAN |
  | 11 | İmzalı |
  | 12–15 | Ayrılmış |

  Bizim gönderimimiz: `0x0005 | (CAN << 7)`. Mevcut üreteç de bunu kullanıyor.
- **Bağlantı komutları** hedef çağrı işaretiyle verilir:
  - `M17-XXX A`: 9 karakter, modül harfi 9. karakter.
  - `ECHO`, `UNLINK`, `INFO`/`STATUS`.
  - Bu adlar gateway'den gateway'e değişiyor; **Pi-Star'da hangilerinin çalıştığı doğrulanacak.**

---

## 3. Mimari kararlar (öneri)

**K1. Donanım modu yok.**
- Alma: FM kopyası + yazılım modem. Gönderme: HR-C6000 fiziksel katmanı.
- OpenRTX aynı telsizde M17 için donanım modifikasyonu istiyor. Bizde gerekmiyor, çünkü bu iki yol P25/YSF ile sahada kanıtlandı.

**K2. Spec v2.x ile gönder, almada hoşgörülü ol.**
- Akış senkronu (0xFF5D) geldiyse, TYPE alanı tanınmasa bile Codec2 3200 varsayılıp ses denenir. Böylece v3'e geçen bir istasyon da büyük olasılıkla duyulur.
- Şifreli yayın: ses kapatılır, ekranda "ŞİFRELİ" yazar.
- Codec2 1600 (ses+veri, spec'te kullanımdan kalkıyor): "desteklenmiyor" yazar.

**K3. Codec2: resmi kütüphanenin yalnızca 3200 kısmı (LGPL-2.1).**
- Bit düzeyinde uyumlu başka bir uygulama yok. Sıfırdan yazmak uyumluluğu riske atar.
- Kütüphanede yapılacak değişiklikler (LGPL gereği değişiklik listesiyle birlikte):
  - `malloc` yerine arena ayırıcısı.
  - Büyük yığın dizileri (512 noktalı karmaşık FFT tamponları, her biri 4 KB) arenadaki ortak bir karalama alanına.
  - FFT ikizfaktör (twiddle) tabloları RAM yerine flash'ta `const`. Ham kiss_fft bunları RAM'de hesaplıyor, yaklaşık 15–20 KB.
  - Yalnızca `float`; `double` kullanılmaz (`-Wdouble-promotion` ile denetlenir). Aksi halde FPU'suz yazılım emülasyonu hem yavaşlar hem flash yer.

**K4. RAM.**
- M17, mod arenasına DIGITAL sahibi olarak girer; ana RAM'e dokunulmaz.
- Telsiz aynı anda hem gönderip hem almadığı için Codec2 kodlayıcı ve çözücü durumu aynı bellekte üst üste durur. Bu, bugün IMBE'de yapılanın aynısı ("its scratch was the encoder's").
- Arena 10 KB'den ölçülen ihtiyaca göre **≈ 16–20 KB**'ye büyür. CCM'de 18,7 KB boş; "en az 2 KB pay" kuralı korunur.

**K5. Kod yerleşimi.**
- `rfM17.c/.h`: bağlantı katmanı. Saf C, RTOS'suz, PC'de test edilebilir.
- `rfCodec2/`: kütüphane alt kümesi + LICENSE + değişiklik listesi.
- `p25RxTest.c`: NXDN'de yapıldığı gibi yalnızca `DIG_M17` türü ve bağlayıcı kod.

**K6. Frekans.**
- NXDN taramasında bulunan taşıyıcı kayması, ortak "Dijital Frk" değeri olarak M17'ye de uygulanır.
- P25/YSF bugün çalıştığı için onlara dokunulmaz.

**K7. Kimlik.**
- Kaynak çağrı işareti: codeplug'daki "Callsign" (`radioName`, en çok 8 karakter). Boşsa gönderim reddedilir ve "Çağrı işareti yok" yazar.
- Hedef: Radyo Seç. menüsünde düzenlenebilir bir hedef listesi. Öneri 8 kayıt; varsayılanlar `@ALL`, `ECHO`, `UNLINK` ve bir `M17-XXX A` şablonu.
- CAN: menüden 0–15, varsayılan 0. Pi-Star'daki CAN ile aynı olmalı.
- Saklama yeri Faz 0'da seçilir: ayarlar tamponu ya da harici SPI flash (16 MB, bol yer).

**K8. Arayüz.**
- Mod döngüsüne eklenir: FM → DMR → P25 → YSF → NXDN → **M17** → FM.
- Ayarlar tuş kombinasyonu ile değil, menüden yapılır.
- Ekranda: büyük kaynak çağrı işareti, hedef, CAN, META metni, sinyal/hata göstergesi. GNSS bilgisi gelirse karşı istasyonun mesafesi ve yönü (telsizin GPS'i var).
- Son Duyulanlar listesine çağrı işaretiyle kayıt.

**K9. Bilerek kapsam dışı:**
- Şifreleme: amatör kullanımda uygun değil.
- Codec2 1600 ile gönderme.
- Paket/SMS gönderme: hotspot ürün yazılımı paket kipini desteklemiyor.
- v3 TYPE alanıyla gönderme.
- Hotspot modunda M17.

---

## 4. Bütçe (tahmin; Faz 0.3'te ölçülecek)

| Kalem | Flash | Arena (CCM) |
|---|---|---|
| Codec2 3200 alt kümesi (kod + kod kitapları + const FFT tabloları) | 30–45 KB | durum 6–10 KB (TX/RX üst üste) |
| Codec2 karalama alanı (yığından taşınan FFT tamponları) | — | ≈ 8 KB |
| rfM17 (FEC, çerçeveleme, yumuşak Viterbi karar tablosu) | 6–8 KB | ≈ 1,5 KB |
| Ortak alıcı (yazılım modem, çerçeveleyici, ekran sayaçları) | mevcut | ≈ 2,3 KB (mevcut) |
| Mikrofon/PCM tamponları | mevcut | ≈ 2,9 KB (mevcut) |
| Arayüz + menü + sesli komutlar | 2–4 KB | — |
| **Toplam** | **≈ 40–55 KB / 153 KB boş** | **≈ 16–20 KB (bugün 10 KB)** |

**İşlemci.**
- OpenRTX, Codec2 3200'ü aynı işlemcide (STM32F405, 168 MHz, FPU) gerçek zamanlı çalıştırıyor; işlemci yeterli.
- Yine de ölçülecek: kodlama süresi zaten `ptx.encMaxMs` ile tutuluyor.

**Kabul ölçütleri:**
- Bir çerçevenin (20 ms) kodlanması ≤ 8 ms, çözülmesi ≤ 5 ms.
- Arena büyüdükten sonra CCM'de ≥ 2 KB boş kalır.

---

## 5. Fazlar

### Faz 0 — Doğrulama (yeni kod yok ya da çok az)

**0.1 Pi-Star'da M17 var mı?**
- Pi-Star'a şifreyi sen girersin, gerisine ben bakarım.
- M17 Mode açılır. MMDVMHost başlangıç logunda M17 parametrelerine ve M17Gateway'in çalışıp çalışmadığına bakılır. `ECHO` desteği olup olmadığı kontrol edilir.
- Sonuç A, çalışıyor: devam.
- Sonuç B, çalışmıyor: karar gerekir (bölüm 7, madde 3).

**0.2 NXDN taramasının sonucu.**
- Telsizin taşıyıcı kayması öğrenilir.
- Kayma ±400 Hz içindeyse M17 için ek bir önlem gerekmez.

**0.3 Codec2'yi PC'de ölç.**
- Kaynak kodu indirmek için izin gerekiyor (bölüm 7, madde 2).
- Yalnız 3200 modu derlenir. Ölçülenler:
  - toplam `malloc`;
  - `-fstack-usage` ile en derin yığın;
  - `arm-none-eabi-gcc -Os` ile nesne boyutları.
- Referans `c2enc`/`c2dec` çıktıları test vektörü olarak saklanır.

**0.4 Fiziksel katman kanıtı (birkaç satır kod).**
- Mevcut M17 test gönderimi bir menü maddesine bağlanır.
- Pi-Star logunda `M17, received RF ... from TA8BMO to @ALL` görülürse sapma, frekans, preamble, LSF, LICH, serpiştirme ve karıştırma doğru demektir.
- Bu tek test, Codec2'ye zaman harcamadan önce yapılır.

**Faz 0 çıkışı:** Pi-Star M17 hazır, PHY kanıtlı ve Codec2 bütçesi ölçülmüş. Bunlardan biri tutmazsa plan burada yeniden değerlendirilir.

### Faz 1 — Masa başı (telsiz gerekmez)

**1.1 `rfM17` modülü.**
- CRC-16 (polinom 0x5935, başlangıç 0xFFFF) ve base-40 çağrı işareti kodlama/çözme.
- LSF paketleme ve LICH (6 parça + Golay).
- Evrişim kodu ve P1/P2 delme; yumuşak Viterbi (`rfNxdn` Viterbi'sinden genelleştirilir).
- QPP serpiştirici (N = 368), karıştırıcı, çerçeve kurma/çözme, EOT.

**1.2 Codec2 3200 alt kümesi + arena bağlayıcısı** (K3'teki değişikliklerle).

**1.3 PC testleri (`sim/host/test_m17.c`).**
- `gen_test_frames.py` ve bağımsız referans çerçeveleriyle bire bir karşılaştırma.
- Codec2, PC'deki referans kütüphaneyle karşılaştırılır. Kodlayıcı bitleri birebir; çözücü çıkışı SNR ile.

**1.4 Uçtan uca benzetim.** Zincir:
1. PCM → Codec2 → M17 çerçeveleri.
2. HR-C6000 benzeri şekillendirme (RRC 0,2; M17'nin 0,5'i yerine).
3. 8 kHz FM ayırıcı + gürültü + ±800 Hz kayma.
4. Yazılım modem → M17 RX → Codec2 → PCM.

Kabul ölçütleri:
- ±600 Hz kaymada, temiz sinyalde 0 bit hatası.
- Gürültülüde geç giriş (LICH'ten LSF) çalışır.
- Yanlış senkron oranı: 10 dakikalık gürültüde 0 sahte çağrı.

**1.5 Renode.**
- M17 başla/dur; arena `_Static_assert`; yığın bekçisi.
- Mevcut 129 testin tamamı geçmeye devam eder.

### Faz 2 — Telsize entegrasyon (gönderme + alma tek sürümde)

**2.1 Alma.**
- `DIG_M17` türü ve M17 air profile'ı: LSF, STR, PKT, BERT ve EOT senkronları.
- Yanlış senkrona karşı çerçeve periyodu denetimi (192 sembol).
- LSF ve LICH ile geç giriş; ses kuyruğu; Codec2 çözme.

**2.2 Gönderme.**
- Sıra: 40 ms preamble → LSF → akış çerçeveleri (40 ms'de 2 Codec2 çerçevesi) → son çerçeve bayrağı → EOT.
- Sapma 2400 Hz; Dijital Frk uygulanır.

**2.3 Menü, ekran ve sesli komutlar** (CAN, hedef listesi).

**2.4 Tanı satırı.**
- Ekranda: senkron sayısı, LSF CRC, Viterbi hata ölçüsü ve kodlama süresi (ms).
- Amaç, tek bir testin sonucunu tek bakışta okuyabilmek.

**2.5 "M17 Öz Test" menüsü.**
- RF kullanmadan, telsizin içinde Codec2 + FEC döngüsü çalıştırılır.
- Çerçeve başına süreyi ölçer ve "GEÇTİ"/"KALDI" yazar.

### Faz 3 — Sahada test (en fazla iki oturum)

**Oturum 1 (≈ 5 dakika).**
1. M17 Öz Test → ekranın fotoğrafı.
2. Hedef `ECHO` (Pi-Star'da varsa), PTT'ye bas, 5 saniye konuş, bırak; geri gelen sesi dinle.
- Bu tek PTT gönderme ve almayı birlikte doğrular. Pi-Star logunu ben okurum.

**Oturum 2 (gerekirse).**
- Bir reflektör modülüne bağlan, bir görüşmeyi dinle, kısa bir yanıt ver.

### Faz 4 — İsteğe bağlı ekler

- META metni gönderme ve alma.
- GNSS: telsizin GPS konumunu gönderme (v2.0 metrik biçim); karşı istasyonun mesafe ve yönünü gösterme.
- Son Duyulanlar listesi, tarama/çift izleme, BERT (SDR ile ölçüm için).
- Paket/SMS alma.

---

## 6. Riskler ve önlemler

| Risk | Olasılık | Etki | Önlem |
|---|---|---|---|
| Pi-Star'ın MMDVMHost'unda M17 yok | Orta | Yüksek: test yolu kalmaz | Faz 0.1'de kod yazılmadan önce bakılır. B planı: ayrı SD kartta m17-gateway |
| Codec2 RAM'i arenaya sığmaz | Orta | Yüksek | Faz 0.3 ölçümü; TX/RX üst üste; FFT tabloları flash'ta; tamponlar yığın yerine arenada |
| Codec2 bit uyumsuzluğu (platform float farkı) | Düşük | Orta | PC referansıyla bit-bit karşılaştırma; çözücüde SNR ölçütü |
| 8 sembollük kısa senkronda sahte çağrı | Orta | Düşük | 192 sembol periyot denetimi, LICH Golay, LSF CRC; gürültü testi |
| HR-C6000 şekillendirmesi RRC 0,2 (M17'de 0,5) | Düşük | Düşük | ADF7021 kendi süzgecini kullanıyor; benzetimde ölçülür; P25 aynı durumda çalışıyor |
| Telsizin taşıyıcı kayması (NXDN'deki gibi) | Düşük | Orta | M17 toleransı 2,3 kat geniş; ortak Dijital Frk |
| FM kopyasında 2400 Hz sapmada kırpılma | Düşük | Orta | YSF bugün 2700 Hz ile çalışıyor; ham yakalama + PC çözümüyle doğrulanır |
| Spec değişikliği (v3) | Orta | Düşük | v2 ile gönder, almada hoşgörülü ol (K2) |
| Lisans (LGPL-2.1) | — | Orta | Bölüm 7, madde 1 |
| Yığın taşması (Codec2 FFT tamponları) | Orta | Yüksek | Tamponlar arenada; yığın bekçisi açık; Renode ve "Bellek" ekranı |

---

## 7. Kararını istediğim noktalar

1. **Codec2 lisansı (LGPL-2.1).**
   - Kaynak GitHub'da açık olduğu sürece LGPL'nin "yeniden bağlanabilirlik" şartı sağlanıyor.
   - Kütüphanenin LICENSE dosyası ve değişiklik listesi eklenir; web yükleyiciye kaynak bağlantısı konur.
   - Codec2 olmadan M17 sesi yok. Onaylıyor musun?
2. **İndirme izni.** Faz 0.3 için Codec2 kaynak kodu (GitHub, drowe67/codec2, son sürüm arşivi). Kesin dosya adını ve boyutunu indirmeden önce söyleyeceğim.
3. **Pi-Star'da M17 yoksa** hangisi?
   - (a) Ayrı bir SD kartta m17-gateway kurulumu. Pi-Star kartına dokunulmaz, ama hotspot ürün yazılımının M17 Project çatalına güncellenmesi gerekebilir.
   - (b) M17'yi şimdilik ertelemek.
4. **Hedef listesi.** Öneri: 8 kayıt, menüden düzenlenebilir.

---

## 8. Kalıcı kurallar (bu iş için)

- Dokunulmayacaklar:
  - TX gücü, kalibrasyon ve PA tabloları;
  - linker betiği;
  - ana RAM;
  - DMR, FM, APRS, P25, YSF ve NXDN davranışı.
- Her faz ayrı derleme ve ayrı commit. Commit ancak sen istediğinde yapılır.
- Bin yalnız masaüstündeki test klasörüne gider; önceki sürüm `_ONCEKI_xxxx` olarak saklanır.
- Gönderme testleri düşük güçte ya da yapay yükle yapılır. Telsizi sen yüklersin.
- Önerilen sıra: Faz 0 → Faz 1 → Faz 2 (gönderme + alma tek sürüm) → Faz 3 → (istersen) Faz 4.
