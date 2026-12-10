# D-STAR Alma Planı — MD-UV380/390 PLUS 10W (All Mode)

Durum: 11 Aralık 2026. Faz 0-2 yapıldı (00:36 derlemesi), PC'deki sınama 17/17 geçti. Telsizde çağrı işareti, mesaj ve ses alındı (Faz 3).

Plandan farklı yapılanlar:
- D-STAR ortak çerçeveleyiciyi kullanmıyor; `rfDstar.c` kendi bitlerini kendisi çerçeveliyor (senkron 21 çerçevede bir).
- `rfNxdn`/`rfYsf` yerine P25'in ses çekirdeği kodeğin arkasına taşındı; kodeğin altında yaklaşık 5 KB yer açıldı.
- Mod arenası 18216'dan 18344 bayta çıktı (CCM).

## 0. Özet

D-STAR **alma** bu telsize donanım değişikliği olmadan eklenebilir.
- Sinyal yolu hazır: HR-C6000'in FM kopyası → yazılım modem → çerçeveleyici (P25/YSF/NXDN/M17'de çalışıyor).
- Ses çözücü de hazır bulundu: telsizde zaten kullandığımız RadioFoundry projesinde `mbe2400`,
  "D-STAR'ın ses çerçeveleriyle uyumlu", MIT lisanslı. Kodlayıcısı da içinde; ileride gönderme için büyük kolaylık.

Yeni yazılacak kısım: 2 seviyeli (GMSK) sinyalin modeme tanıtılması (altyapısı var, denenmedi), başlık çözücü, yavaş veri, ekran.
En belirsiz nokta modem (Bölüm 4, risk 1). Bu yüzden planda ilk denenen şey o.

Kapsam dışı: gönderme, hızlı veri (DV Fast Data), DD kipi (1,2 GHz), GPS/D-PRS gösterimi.

## 1. D-STAR nedir (kaynak koddan okunan değerler)

| Konu | Değer | Kaynak |
|---|---|---|
| Hız | 4800 bit/s, 2 seviye (bit = sembol). Sapma: yaygın bilinen ±1200 Hz, **doğrulanmalı** | MMDVM (24 kHz'de 5 örnek/sembol) |
| Çağrı başı senkronu | 24 bit `55 76 50`, en çok 2 hata | MMDVM DStarRX |
| Başlık | 660 bit (41 bayt, 1/2 evrişim kodu, 4 durumlu Viterbi, serpiştirme, karıştırma, CRC) | MMDVM DStarRX |
| Ses çerçevesi | 96 bit = 20 ms: 72 bit ses + 24 bit yavaş veri | MMDVM |
| Veri senkronu | 24 bit `AA B4 68` (havadaki sıra), her **21 çerçevede** bir (420 ms) | MMDVM DStarRX |
| Çağrı sonu | 48 bit `55 55 55 55 C8 7A` | MMDVM |
| Ses | 3600 x 2400 (2400 ses + 1200 hata düzeltme). DMR'nin kodlayıcısı (3600 x 2450) ile **uyumsuz** | mbelib |
| Yavaş veri | Başlığın tekrarı (tip 0x50) ve 20 harflik mesaj (tip 0x40-0x43) | MMDVMHost |

Başlıkta bize gerekenler: arayan (MYCALL), aranan (URCALL: CQCQCQ, reflektör, çağrı işareti), RPT1/RPT2.

## 2. Telsizin durumu (ölçülmüş, 10 Aralık 20:45 derlemesi)

| Bellek | Boş | D-STAR almanın ihtiyacı (tahmin) |
|---|---|---|
| Dahili flash, toplam | ≈ 136 KB | ≈ 15-25 KB |
| Flash, AMBE kodeğinin **altı** | **≈ 0,8 KB, dolu sayılır** | 0: her şey kodeğin arkasına (`.hiconst`) |
| CCM | ≈ 10,7 KB | ≈ 0: mod arenası içinde (P25 ses çözücüsünün yeri) |
| Ana RAM | dokunulmaz | 0 |

Altı dolu bölge yüzünden, mevcut dosyalara eklenecek küçük kodların bile yeri hesaplanmalı. Gerekirse
`rfNxdn.c` / `rfYsf.c` gibi hız istemeyen parçalar, M17'de yaptığımız gibi arkaya taşınır. Linker dosyası değişmez.

## 3. Nasıl yapılacak

### 3.1 Modem (en önce)
- Yeni hava profili: 4800 sembol/s, 2 seviye. Modem ve çerçeveleyicide 2 seviyeli kip **zaten yazılı**
  (`levels == 2`), ama bu telsizde hiç kullanılmadı.
- İki senkron kalıbı: çağrı başı ve veri senkronu. İkisi de 24 sembol; çerçeveleyicinin üst sınırı da 24.
- Senkron 21 çerçevede bir geldiği için arada zamanlama tutulur (modem bunu bugün de yapıyor).
  "Kayıp" sınırı buna göre uzun seçilir: yaklaşık 3 senkron aralığı (≈ 1,3 s).
- GMSK'da tek başına gelen bitlerin genliği düşer. Senkron eşleştirme toleransı yalnız bu profilde gevşetilir;
  diğer modların ayarına dokunulmaz.

### 3.2 Bağlantı katmanı: yeni dosya `rfDstar.c/.h`
- Başlık: karıştırma çöz → serpiştirme çöz → Viterbi → CRC. Yumuşak değerler kullanılır.
- **Geç giriş:** çağrının ortasında açılırsa veri senkronuyla başlar, ses hemen çalar; çağrı işareti yavaş verideki
  başlık tekrarından, gönderiyorsa, sonradan gelir. Başlık CRC'si tutmazsa da aynı yol kullanılır.
- 20 harflik mesaj: yavaş veriden, Son Duyulanlar'a.
- Çağrı sonu kalıbı görülünce ses hemen kesilir (kuyruk hışırtısı olmaz).
- Sıfırdan yazılır; MMDVM (GPL) yalnız değerleri doğrulamak için okunur, kod alınmaz.

### 3.3 Ses
- RadioFoundry'den `mbe2400` dosyaları, lisans başlıklarıyla birlikte alınır (MIT; içindeki mbelib tabloları ISC).
- P25'in ses sentez çekirdeği (`rfMbeSynth.c`) ortak; `mbe2400` için iki ek seçenek açılması gerekiyor
  (`CONFIG_MBE_OPTS`). Bu P25 sesini **değiştirmemeli**: önce/sonra çıktısı birebir karşılaştırılır.
- Hatalı çerçevede son iyi çerçeve tekrarlanır, uzarsa susar (P25'teki gibi).

### 3.4 Ekran ve tuşlar
- Mod döngüsü: FM → DMR → P25 → YSF → NXDN → M17 → **D-STAR** → FM.
- TG bandı: çağrı yokken "Sadece alma", çağrıda aranan (ör. "CQCQCQ").
- "Son:" satırı ve Son Duyulanlar: arayanın çağrı işareti, varsa mesajı.
- PTT: gönderme olmadığı için "Sadece alma" yazar, hiçbir şey yayınlamaz.
- DMR, FM ve diğer modların davranışı değişmez.

## 4. Riskler

1. **Modem (orta).** FM kopyası 8 kHz: bir bite 1,67 örnek düşüyor. 4FSK modlarda yetti; 2 seviyede pay daha
   fazla, ama 420 ms boyunca senkronsuz tutunması gerekiyor. Faz 1 bunu sesten önce sınar; olmazsa orada durulur.
2. **Bit yönü (düşük).** "1" yukarı mı aşağı mı sapma, kâğıtta karışabiliyor. Gerekirse tek işaret değişir.
3. **Flash alt bölgesi (orta).** Bölüm 2. Derlemede hemen görülür, sessiz bozulma yapmaz.
4. **Ses kalitesi (düşük-orta).** `mbe2400` bu telsizde hiç denenmedi; projesi D-STAR'ı destekli mod olarak saymıyor.
5. **Patent/marka.** Eski AMBE'nin patent durumu için hukuki doğrulama yapılmadı. Kişisel kullanım dışında
   dağıtılacaksa ayrıca bakılmalı.

## 5. Aşamalar

| Faz | İş | Bitti sayılması için |
|---|---|---|
| 0 | `mbe2400` dosyalarını al (indirme izni gerekli), flash'a yerleştir, P25 sesinin aynı kaldığını göster | Derlenir, P25 çıktısı birebir aynı |
| 1 | Modem profili + `rfDstar.c`; PC'de yapay GMSK sinyaliyle kısa sınama (gürültülü, kaymalı, geç girişli) | Başlık ve çerçeveler hatasız |
| 2 | Telsize bağla: mod döngüsü, ses, ekran, Son Duyulanlar, PTT reddi | Tek bin |
| 3 | Sen telsizde denersin | Aşağıdaki kontrol listesi |

Fazlar 0-2 bir arada yapılır; sen **bir kere** flaşlarsın. Simülatör (Renode) çalıştırılmaz; PC'deki kısa sınama kalır,
çünkü modemi telsizde kör denemek çok daha fazla tur demektir.

### Telsizde kontrol listesi
1. Pi-Star'da D-STAR açılır ve kayıt istemeyen bir reflektöre (XLX / DCS) bağlanır. Ayarı senin iznin ve girişinle.
2. Telsiz D-STAR modunda: birisi konuşunca ses, çağrı işareti ve "CQCQCQ" görünmeli.
3. Konuşma ortasında moda geç: ses yarım saniye kadar içinde gelmeli.
4. DMR, P25 ve FM eskisi gibi çalışmalı.

## 6. Gönderme planı (11 Aralık 2026)

Durum: G0 ve G1 yapıldı (01:03 derlemesi). PC sınaması 21/21 geçti. Yayında Yankı denemesi geçti: hotspot çağrıyı çözdü, ses normal geldi. Bağlan/Ayrıl ve reflektörde konuşma henüz denenmedi (G2).

Plandan farklı yapılanlar:
- Menüde iki değil dört satır var: DST Modül, DST Refl., DST Refl.No, DST Refl.Mod.
- Hedef kaydedilmez; mod her açıldığında CQCQCQ ile başlar. Böylece yanlışlıkla bağlan komutu gitmez.
- D-STAR ayarları ayrı bir kayıtta. P25/NXDN/YSF kaydının biçimi değişmedi, taşıma gerekmedi.

### 6.1 Sinyal: en büyük soru, hesapla olumlu

Telsizin çipi D-STAR'ın GMSK sinyalini üretmiyor; her biti 4 seviyeli kipin iki dış seviyesiyle (±1200 Hz) göndereceğiz.
Bu şekil hesapla gerçek D-STAR ile karşılaştırıldı (gürültüsüz, 20 000 rastgele bit, 12,5 kHz ara frekans süzgeci):

| | Gerçek D-STAR (GMSK BT 0,5) | Telsizin sinyali (RRC 0,2) |
|---|---|---|
| Alıcıda en kötü bit payı (~3 kHz süzgeç) | 861 Hz | 949 Hz |
| Alıcıda en kötü bit payı (1 bit toplama) | 689 Hz | 853 Hz |
| %99 bant genişliği | 4,95 kHz | 5,68 kHz |
| En yüksek sapma | 1200 Hz | 2306 Hz |

Yani alıcı için bit payı gerçek D-STAR'dan kötü değil; bant biraz daha geniş ama 12,5 kHz kanala sığıyor.
Bu bir hesaptır: çipin süzgecinin tam RRC 0,2 olduğu varsayıldı ve hotspot'un demodülatörü basitleştirildi. Kesin cevap telsizde.

- Hız 4800 sembol/sn, yani P25/M17 ile aynı; her bit bir sembol. 20 ms'lik çerçeve 96 bit = 24 bayt FIFO.
- "1" biti +3 tarafında (almada doğrulandı).
- Sapma `ptxScale` ile yalnızca çağrı süresince; kalibrasyon ve güç tabloları değişmez.
- Hotspot'ta D-STAR için otomatik frekans düzeltmesi yok. NXDN/M17'deki "NXDN Frk" düzeltmesi (sizde +250 Hz) burada da uygulanır.

### 6.2 Hotspot'un kabul şartları (MMDVMHost ve ircDDBGateway kodundan)

- **RPT1** hotspot'un çağrı işareti + modülüyle birebir aynı olmalı ("TA8BMO B" gibi); değilse çağrı reddedilir.
- **RPT2** çağrı işareti + "G" olmalı; değilse çağrı ağa gitmez, komutlar da çalışmaz.
- Başlıkta "röle üzerinden" bayrağı açık olmalı; kapalıysa çağrı reddedilir.
- **UR** alanı hedefi belirler:
  - `CQCQCQ` konuşma
  - 8. harf `E` yankı, `I` bağlantı bilgisi, `U` ayrıl
  - `DCS001CL` gibi: ilk 6 harf reflektör, 7. modül, 8. `L` bağlan
- REF reflektörleri D-STAR kaydı ister. Denemede DCS ya da XRF. XLX adlarının sizin Pi-Star'ınızda çalışıp çalışmadığına telsizde bakılacak.

### 6.3 Telsizde ne görünecek

PTT çalışır, TG bandı hedefi yazar. # tuşu hedef listesini açar (M17'deki gibi):
**CQCQCQ, Yankı, Bilgi, Reflektöre bağlan, Ayrıl**.

- Yankı, Bilgi, Bağlan ve Ayrıl seçiliyken kısa bir PTT yeter. Bağlan, Ayrıl ve Bilgi'den sonra hedef kendiliğinden CQCQCQ'ya döner.
- Menu -> Seçenekler -> Dijital Modlar'a iki satır:
  - **DSTAR Modül**: A-E, varsayılan B (Pi-Star'ın 70 cm için alışılmış modülü)
  - **DSTAR Refl.**: tür (DCS/XRF/REF/XLX), numara, modül
- Çağrı işareti telsizde yazılı olan. Boşsa ya da 7 harften uzunsa PTT nedenini yazar, yayın yapılmaz.
- Varsayım: hotspot'un çağrı işareti telsizinkiyle aynı (sizde TA8BMO).

### 6.4 Kod

1. `rfDstar.c`: başlık kurma (CRC, evrişimli kod, karıştırma, serpiştirme), ses çerçevesi + yavaş veri, her 21 çerçevede senkron,
   bitiş deseni. Yavaş veride 20 harflik mesaj ve tekrar başlık; konuşma ortasında girenler çağrı işaretini görsün.
2. `p25RxTest.c`: `dtxBegin / dtxVoice / dtxEnd`, M17'nin yolunun aynısı. Ses `mbe2400_enc_frame` ile; mikrofon seviye denetimi P25'inki.
3. `digModes`: hedef, modül ve reflektör alanları. Kayıt biçimi değişiyor: eski kayıttan P25/NXDN TG, NAC, RAN ve DG-ID taşınacak, silinmeyecek.
4. Ekran: hedef listesi, iki menü satırı, PTT neden mesajları.

Bellek: ana RAM kullanılmaz. Kodlayıcı alanı mod arenasında, almanın ses alanıyla ortak; arena büyürse CCM'de yaklaşık 10 KB boş yer var.

### 6.5 Aşamalar

| Aşama | İş | Bitti sayılması için |
|---|---|---|
| G0 | Gönderilecek bitler PC'de kurulur, kendi alıcımızla çözülür | Başlık, ses ve bitiş hatasız; başlık CRC'si doğru |
| G1 | Telsize bağlama, menü, derleme | Derleme temiz, ses kodeği yerinde, tek bin |
| G2 | Sizin denemeniz, düşük güç | Aşağıdaki liste |

Tek bin, tek yükleme. Ayrı bir deneme sürümü yok: ilk yankı denemesi zaten sinyalin çözülüp çözülmediğini gösterir.

### 6.6 Telsizde kontrol listesi

1. Güç en düşük (250 mW). DSTAR Modül, Pi-Star'daki D-STAR modülüyle aynı olsun.
2. Hedef **Yankı**: 3-4 sn konuşun. Sesiniz geri gelmeli.
3. Hedef **Bağlan**, kayıt istemeyen bir DCS ya da XRF: hotspot bağlandığını söylemeli.
4. Hedef **CQCQCQ**: normal konuşma. Sonra **Ayrıl**.
5. DMR, P25 ve FM'de kısa birer PTT: eskisi gibi olmalı.

Olmazsa Pi-Star kaydı nedeni ayırır:

| Kayıtta | Anlamı |
|---|---|
| Hiç satır yok | Sinyal çözülmüyor: önce frekans düzeltmesi, sonra sapma |
| `wrong repeater` | Modül ya da çağrı işareti yanlış |
| `transmission lost` | Başlık geçti, çerçeve akışı bozuk |
| `end of transmission`, düşük BER, ses bozuk | Ses kodlayıcısı ya da bit sırası |

### 6.7 Riskler

| Risk | Olasılık | Önlem |
|---|---|---|
| Hotspot sinyali çözemez | Düşük-orta | Hesap olumlu; frekans ve sapma ayarlanabilir. İkisi de yetmezse gönderme bırakılır, alma kalır |
| Frekans kayması | Orta | NXDN'de ölçülen düzeltme kullanılır |
| Ses kalitesi orta | Orta | Kodlayıcı PC'de düzgün; gerçek mikrofonla denenmedi |
| Diğer modların bozulması | Düşük | Yalnızca `p25mDstar` yollarına ekleme; menü kaydı taşınır |

## Kaynaklar
- https://github.com/RadioFoundry/RadioFoundry/tree/main/core/mbe
- https://github.com/g4klx/MMDVM (DStarDefines.h, DStarRX.cpp), https://github.com/g4klx/MMDVMHost (DStarDefines.h, DStarSlowData.cpp)
- https://github.com/szechyjs/mbelib (ambe3600x2400.c)
- https://www.jarl.org/English/7_dstar/STD6_0_E.pdf (resmî standart; kod yazılırken açılacak)
- Gönderme: MMDVMHost `DStarControl.cpp`, MMDVM_HS `ADF7021.cpp/.h`, ircDDBGateway `Common/RepeaterHandler.cpp` (GPL, yalnızca okundu)
