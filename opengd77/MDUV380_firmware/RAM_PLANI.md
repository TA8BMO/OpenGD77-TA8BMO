# RAM Açma Planı — MD-UV380/390 PLUS 10W (All Mode)

Durum (9 Aralık 10:29 derlemesi):
- **Aşama 0 ve 1 kodlandı (07:34).** Kapsam: RAM sayfası, yığın taşması/heap bekçisi, menü tablosu flash'ta, pil grafiği tamponu yığında, korelatör kapalı, "YSF" yazısı. Ana RAM boşluğu 624 B → **1 768 B**, CCM 152 B → **1 552 B**.
- **Aşama 3 kodlandı (10:29).** Ortak alan (`modeArena.c/.h`, 10 072 B, CCM): P25/YSF + APRS çözücü + kaydedici çalışma tamponları. CCM boşluğu 1 552 B → **14 032 B** (+12 480 B), bin 3,4 KB küçüldü. Ana RAM 1 760 B (sahip baytı için 8 B).
- Aşama 2 ve 3b yapılmadı. Aşama 2 telsiz ölçümünü bekliyor.
- 0.3'teki derleme bütçesi ASSERT'i hâlâ kapalı: ana RAM boşluğu (1,7 KB) 4 KB eşiğinin altında. Aşama 3b'den sonra açılacak. Ayrıca build, ana klasördeki linker dosyasını kullanıyor; ASSERT eklemek için önce build'in bu çalışma kopyasının linker dosyasına yönlendirilmesi gerekiyor.
- Telsizde ölçüm bekleniyor. Her aşama ayrı derleme, ayrı test ve ayrı commit.
Hedefler:
1. Hiçbir özelliği kaybetmemek.
2. Telsizi daha sağlam yapmak (taşma tespiti, ölçüm).
3. NXDN/M17 gibi yeni modlar için kalıcı yer açmak.
4. Bir daha "yer yok" duvarına çarpmamak için derleme anında bekçi koymak.

---

## 1. Bugünkü tablo (23:54 derlemesi, ölçülmüş)

| Bellek | Boyut | Kullanılan | Boş |
|---|---|---|---|
| Ana RAM (DMA erişebilir) | 128 KB | .data 17 240 + .bss 111 672 + ISR yığını/heap rezervi 1 536 | **≈ 624 B** |
| CCM (yalnız işlemci, DMA erişemez) | 64 KB | .ccmram 44 792 + .ccmnoload 20 592 | **≈ 152 B** |
| Dahili flash | 976 KB | ≈ 790 KB | ≈ 200 KB |
| Harici SPI flash | 16 MB | ses kayıtları, sesli mesajlar, GPS kaydı | bol |

Sonuç: Sorun flash değil, **RAM**. Çinli firmware'in "3 kez yükleme" yöntemi flash (yazı tipi/dil) içindir, bizim derdimizi çözmez.

### En büyük RAM kullanıcıları

**Ana RAM**

| Nesne | Bayt | Ne zaman gerekli |
|---|---|---|
| screenBufData | 40 960 | Her zaman (ekran tamponu) |
| ucHeap (FreeRTOS) | 20 480 | Görev yığınları: defaultTask 8192, hrc6000 5000, beep 1000, idle 512, timer 1024 + kontrol blokları. Gerçek boşluk **ölçülmedi**. |
| satelliteDataNative | 11 900 | Uydu menüsü + uydu alarmı + APRS uydu işareti |
| codeplugContactsCache | 8 272 | Her zaman |
| ambebuffer_encode | 8 192 | Yalnız gönderimde (DMR/YSF TX, kayıt, hotspot). Her TX başında sıfırlanıyor. |
| USB tamponları | 4 × 2048 | CPS / hotspot bağlantısı |
| NMEARecordingBuffer | 4 096 | Yalnız GPS "kayıt" modunda |
| ambebuffer_decode | 2 028 | DMR alma |
| i2s Tx/Rx | 2 × 1280 | Ses DMA — dokunulmaz |
| menuFunctions | 960 | Menü tablosu, RAM'de değiştirilebilir duruyor |
| hist (pil grafiği) | 416 | Yalnız pil grafiği ekranında |

**CCM**

| Nesne | Bayt | Ne zaman gerekli |
|---|---|---|
| screenNotificationBufData | 10 240 | Bildirim penceresinin altındaki ekranı saklamak için |
| hdlc (APRS çözücü) | 9 088 | Yalnız analog FM'de APRS çözme açıkken |
| Ses kaydedici (vrList 5376, vrPcm 2560, vrPend 576, vrPage 256, vrPatch 256) | 9 024 | Analog modda kayıt/oynatma |
| P25/YSF (pv 4896, p25ov 2892, p25t 2280) | 10 068 | Yalnız P25 veya YSF modu açıkken |
| audioAndHotspotDataBuffer | 4 800 | DMR ses / hotspot |
| callsList (Son Duyulanlar) | 4 608 | Her zaman |
| SPI_Flash_sectorbuffer | 4 096 | Her flash yazımında |
| aprsLog | 2 080 | APRS istasyon listesi |
| ambeData | 2 052 | Sesli mesajlar |
| logRecKeyName + logRecKeyFreq | 2 016 | TX ekranı kayıt tarayıcısı |
| tableOfContents | 1 472 | Sesli mesajlar |
| ax (eski korelatör yolu) | 1 432 | Fiilen ölü kod (yalnız p25tCapture kapalıyken) |
| melody_generic | 1 024 | Melodi çalma — **dokunmuyoruz**, açıklama aşağıda |

---

## 2. Temel fikir

Telsiz aynı anda **tek bir modda** çalışır: ya analog FM (APRS çözücü, ses kaydı), ya DMR, ya P25, ya YSF. Bugün her modun tamponu sürekli ayrı yer tutuyor. Bu yaklaşık **28 KB CCM** eder ve büyük kısmı boş bekliyor.

Plan üç adımda ilerler:

1. **Ortak çalışma alanı (arena):** Birbirini dışlayan modların tamponlarını CCM'de tek bir alanda üst üste koymak. Yaklaşık 14,7 KB CCM boşalır (24 820 B yerine 10 068 B).
2. **Boşalan CCM'ye taşıma:** DMA kullanmayan büyük ana-RAM nesnelerini (ör. uydu verisi 11,9 KB) boşalan CCM'ye taşımak. Bu taşıma ana RAM'de yer açar ve davranış hiç değişmez.
3. **Bekçiler:** Derleme ve çalışma anında bekçiler eklemek. Bütçe aşılırsa derleme hata versin, yığın taşarsa telsiz bunu ekranda söylesin.

---

## 3. Aşamalar

### Aşama 0 — Ölç ve bekçi koy (risk: çok düşük, kazanç: güvenlik)

Önce ölçmeden hiçbir şeyi küçültmüyoruz.

**0.1 "Bellek" bilgi ekranı.** Radyo Bilgileri altına bir menü maddesi eklenir; tuş kombinasyonu yok. Gösterdikleri:
- Heap: şu an boş ve şimdiye kadarki en düşük (`xPortGetFreeHeapSize`, `xPortGetMinimumEverFreeHeapSize`).
- Her görevin yığın yüksek su işareti (`uxTaskGetStackHighWaterMark`; zaten derlemede açık).
- Ana yığın (ISR, 1 KB) için boyama yöntemiyle kalan pay.
- Arena sahibi (Aşama 3'ten sonra).

**0.2 Taşma tespiti açılır:**
- `configCHECK_FOR_STACK_OVERFLOW 2` ve `configUSE_MALLOC_FAILED_HOOK 1`.
- Kanca fonksiyonu sessizce kilitlenmek yerine ekrana "YIĞIN TAŞTI: <görev adı>" yazar ve güvenli şekilde durur.
- Bugün bu kapalı; taşma olursa telsiz rastgele davranır ve sebebi bulunamaz.

**0.3 Derleme bütçesi:**
- Linker betiğine `ASSERT` eklenir: ana RAM'de en az **4 KB**, CCM'de en az **2 KB** boş kalmazsa derleme hata verir.
- Derleme sonunda en büyük 25 nesneyi ve bir önceki derlemeye göre farkı yazan küçük bir rapor (`build.log` içine) eklenir.

**0.4 Kullanıcı testi:** Bu sürümü yükleyip her modda (FM, DMR, P25, YSF, APRS, kayıt, hotspot, uydu) birkaç dakika kullanıp Bellek ekranındaki değerleri okumanı isteyeceğim. Aşama 2'deki küçültmeler **bu ölçümlere göre** yapılacak.

> Not: 0.3'teki eşik şu an tutmaz (624 B boş var). Bu yüzden ASSERT, Aşama 1–3 bittikten sonra devreye alınır. 0.1 ve 0.2 hemen gelir.

### Aşama 1 — Sıfır riskli kazançlar (≈ 2,5 KB)

| İş | Kazanç | Neden güvenli |
|---|---|---|
| `menuFunctions` tablosunu `const` yapıp flash'a almak. Yalnız çalışma anında değişen `exitCallback` alanını ayrı küçük bir diziye ayırmak. | ≈ 700 B ana RAM | Tablo içeriği aynı kalır; derleyici yanlış yazmayı yakalar. |
| Pil grafiğindeki `static hist[]` dizisini görev yığınına almak. defaultTask 8 KB, 0.1 ölçümüyle doğrulanacak. | 416 B ana RAM | Yalnız o ekran açıkken kullanılıyor. |
| Ölü korelatör yolu `ax`'ı kaldırmak. | 1 432 B CCM | Önce çağrı zinciriyle ölü olduğu kanıtlanır, sonra kaldırılır. P25/YSF/DMR alma testiyle doğrulanır. |
| Ekranda "C4FM" yerine **"YSF"** yazmak (istediğin değişiklik). | — | 3 karakterlik kutuya da tam sığar. |

**Bilerek dokunmadıklarımız:**
- `melody_generic` (1 KB): CPS'ten girilen açılış melodisi 255 notaya kadar çıkabiliyor. Küçültürsek uzun melodiler kesilir.
- `callsList`, `aprsLog`, `codeplugContactsCache`: Bunlar kullanıcıya doğrudan fayda veriyor; küçültmek göz çıkarmak olur.
- `i2s` ses DMA tamponları.
- Hiçbir TX gücü, kalibrasyon ya da PA tablosu.

### Aşama 2 — Ölçüme göre doğru boyutlandırma (≈ 4–8 KB ana RAM)

**2.1 FreeRTOS heap.** Hesaba göre görevler ≈ 16,5 KB kullanıyor; 20 KB heap'te ≈ 3–4 KB boşta duruyor olabilir. Aşama 0 ölçümünde görülen *en düşük* boş değer + **1 KB güvenlik payı** bırakılarak heap küçültülür. Görev yığınları da aynı kuralla, yani yüksek su işareti + en az %25 pay ile ayarlanır. Hiçbir yığın bu payın altına inmez.

**2.2 GPS kayıt tamponu (4 KB → 256 B).**
- Bugün NMEA verisi 4 KB RAM'de toplanıp sektör sektör yazılıyor.
- Yeni yöntem: sektör başına gelince bir kez **sil**, sonra 256 B'lık sayfalar halinde **programla**.
- Flash aşınması aynı kalır (sektör başına yine tek silme).
- Kazanç ≈ 3,8 KB.
- Risk orta-düşük: yeni bir "ekle" fonksiyonu gerekir.
- Test: GPS kayıt modunda 30 dk iz + CPS ile okuma.

**2.3 USB tamponları (4 × 2 KB).**
- Hangisinin gerçekten kullanıldığı denetlenecek. Örneğin CDC sürücüsünün kendi Tx tamponu ile `usbComSendBuf` aynı işi yapıyor olabilir.
- Gereksiz olan küçültülür, CPS paket boyutu korunur.
- Kazanç 0–4 KB.
- Risk orta, çünkü CPS ile kod planı okuma/yazma bozulmamalı. Test: tam codeplug okuma + yazma + hotspot.

### Aşama 3 — Mod arenası (en büyük kazanç: ≈ 14,7 KB CCM)

CCM'de tek bir `modeArena` alanı açılır; boyutu içindeki en büyük kullanıcı kadardır (≈ 10,1 KB). Sahipler:

| Sahip | Bugünkü yer | Ne zaman |
|---|---|---|
| Dijital mod çalışma alanı (P25 / YSF, ileride NXDN / M17) | 10 068 B | P25/YSF modu açıkken |
| APRS çözücü (`hdlc`) | 9 088 B | Analog FM + APRS çözme |
| Ses kaydedici çalışma tamponları (vrPcm, vrPend, vrPage, vrPatch) | 3 648 B | Kayıt/oynatma sırasında |
| TX ekranı kayıt tarayıcısı (logRec) | 2 016 B | O ekran açıkken |

**Güvenlik kuralları:**
1. **Sahiplik fonksiyonları:** `arenaAcquire(sahip)` / `arenaRelease(sahip)`. Arena doluysa ve öncelik düşükse NULL döner; çağıran özellik bunu kibarca ele alır (örneğin APRS çözme o an bekler).
2. **Önceliklendirme:**
   - Kayıt başlarsa APRS çözücüye "bırak" haberi gider; çözücü yarım paketi atıp sıfırlanır. Bugün de kayıt sırasında çözücü zaten çalışmıyor.
   - Kayıt bitince çözücü arenayı geri alır.
3. **Derleme kontrolü:** Her sahibin yapısı için `_Static_assert(sizeof(x) <= MODE_ARENA_SIZE)`. Biri büyürse derleme durur.
4. **Hata ayıklama kontrolü:** Her erişimde "sahibi ben miyim" denetimi yapılır. Bellek ekranı sahibi gösterir.
5. **Arenada kalmayanlar:**
   - `vrList` (kayıt listesi) arenaya girmez; kalıcı olması gerekiyor.
   - DMA tamponları CCM'ye hiç girmez, çünkü DMA CCM'yi göremez.

**Uygulanan hali (9 Aralık 10:29):**
- Linker dosyasına dokunulmadı. `modeArenaMem[10 072]` CCM'de (`.ccmnoload`, 8 bayt hizalı). Her sahip kendi yapısını makroyla bu diziye yerleştiriyor ve `_Static_assert` ile boyutu kontrol ediyor.
- Sahipler: DIGITAL (p25t + pv + p25ov = 10 068 B), APRS (`hdlc`, 9 088 B), RECORDER (vrPcm + vrPend + vrPage = 3 392 B).
- Kural: DIGITAL ve RECORDER alanı yalnızca ana döngüden alır ve bırakır; birbirini reddeder (RAM sayfasındaki "ref" sayacı). APRS en düşük öncelikli: I2S kesmesinde alan boşsa alır ve çözücüleri sıfırlar; diğer ikisi istediği an geri alır.
- P25/YSF'yi HR-C6000 görevi kapatırsa (FM'e geçiş, hotspot), alan ana döngüde (`p25ModeUiTick`) bırakılır. Böylece ekran p25t'yi okurken alan başkasına geçmez.
- FM'den hemen P25'e geçilirse ve kayıt hâlâ sürüyorsa, `voiceRecorderYieldArena()` kaydı düzgünce kapatır.
- **Alana alınmayanlar:**
  - `logRec*` (2 016 B): Kayıt listesi ekranı açıkken kaydedici kayıt yapabiliyor; çakışır.
  - `vrPatch` (256 B): Silme ve geç gelen arayan bilgisi kayıt dışında da kullanılıyor.
- Gerçek kazanç: planlanan 14,7 KB yerine **12,5 KB**.

**Önce doğrulanacaklar (kod yazmadan) — yapıldı:**
- APRS çözücünün DMR/P25/YSF modunda kesinlikle çalışmadığı: doğrulandı. Yakalama yalnızca `RADIO_MODE_ANALOG` iken çalışıyor (`fiveToneDecodeTick`); P25/YSF ise `RADIO_MODE_DIGITAL` ister.
- Kaydedicinin dijital modda kayıt yapıp yapmadığı: yapmıyor (`canRecord` yalnızca analog). Oynatma da alana dokunmuyor.
- Hotspot modunun bu tamponlara dokunmadığı: dokunmuyor. Hotspot başlayınca P25 modu kendini kapatıyor (`p25mHandBack`).

Bu yapı **NXDN ve M17 için yerin kendisidir**. Yeni modlar arenaya girer ve ek RAM istemez. Bütçe bekçisi de taşmayı derlemede yakalar.

### Aşama 3b — Boşalan CCM'ye taşıma (≈ 12 KB ana RAM, davranış değişmez)

Arena ≈ 14,7 KB CCM açınca (önceki 1,5 KB boşlukla toplam ≈ 16,3 KB), DMA kullanmayan ana-RAM nesneleri CCM'ye taşınır:
- `satelliteDataNative` (11 900 B): yalnız işlemci hesap yapıyor.
- Gerekirse `gpsData`, `menuDataGlobal` gibi küçükler.

Kod mantığına dokunulmaz, yalnız bellek bölgesi değişir. Ana RAM boşluğu ≈ 0,6 KB'den **≈ 15–20 KB**'ye çıkar.

### Aşama 4 — İsteğe bağlı, daha derin (sadece gerekirse)

| İş | Kazanç | Risk | Not |
|---|---|---|---|
| Bildirim penceresi altını saklamak yerine yeniden çizmek | 10 KB CCM | Orta (görsel kusur olabilir) | Ekranlar zaten yeniden çizilebiliyor; titreme kontrol edilmeli. |
| Uydu verisini küçük "kep" + istenince yeniden hesaplanan tahminler olarak tutmak | ≈ 6–8 KB | Orta | Uydu alarmı bozulmamalı. |
| `ambebuffer_encode` (8 KB) alanını TX dışında ortak kullanmak | 8 KB | **Yüksek** | Önermiyorum; TX ile alma çakışırsa ses bozulur. |
| `vrList`'i SPI flash'tan sayfa sayfa okumak | 5 KB CCM | Orta | Kayıt listesi kaydırırken hafif gecikme. |

---

## 4. Beklenen sonuç

| Aşama | Ana RAM | CCM | Özellik kaybı |
|---|---|---|---|
| Bugün | 0,6 KB boş | 0,15 KB boş | — |
| 0 | aynı | aynı | yok (ölçüm + bekçi eklenir) |
| 1 | +1,1 KB | +1,4 KB | yok |
| 2 | +4 – 8 KB | — | yok |
| 3 + 3b | +12 KB | +6 KB (taşıma sonrası kalan) | yok |
| **Toplam** | **≈ 17–21 KB boş** | **≈ 7–8 KB boş** | **yok** |

Aşama 4'e muhtemelen hiç gerek kalmaz. Yedek olarak duruyor.

---

## 5. "Bir daha yaşamamak" için kalıcı kurallar

1. **Derleme bütçesi:** Ana RAM'de < 4 KB veya CCM'de < 2 KB boş kalırsa derleme hata verir.
2. Yeni özellik eklerken RAM ihtiyacı önce yazılır. 256 B'tan büyük her `static` tampon için şu soru sorulur: arenaya girebilir mi, `const` olabilir mi, SPI flash'ta durabilir mi?
3. Yeni dijital mod (NXDN, M17, …) **yalnız arenayı** kullanır.
4. Yığın taşması ve heap tükenmesi her zaman ekrana yazılır; sessiz kilitlenme olmaz.
5. Her sürümde Bellek ekranından kısa bir kontrol yapılır.

---

## 6. Test listesi (her aşamadan sonra)

Her aşama sonrası sen yüklersin; ben yüklemem. TX testleri düşük güçte ya da yapay yükle yapılır.

- [ ] Açılış: melodi, logo, sesli mesaj
- [ ] FM alma/gönderme, CTCSS/DCS, tarama
- [ ] DMR alma/gönderme, TS1/TS2, Son Duyulanlar, kontak adları
- [ ] P25 alma/gönderme (Pi-Star)
- [ ] YSF alma/gönderme, DG-ID, çağrı işareti
- [ ] APRS: işaret gönderme + çözme + istasyon listesi
- [ ] Ses kaydedici: kayıt, liste, oynatma
- [ ] Hotspot modu
- [ ] GPS: konum + kayıt modu (Aşama 2 sonrası özellikle)
- [ ] Uydu menüsü, tahmin, alarm (Aşama 3b sonrası özellikle)
- [ ] CPS: codeplug tam okuma + yazma (Aşama 2 sonrası özellikle)
- [ ] Bellek ekranı: heap ve yığın değerleri payların üstünde
- [ ] 30 dk karışık kullanım, kilitlenme yok

## 7. Geri dönüş

- Her aşama ayrı commit olur.
- Sorun çıkarsa bir önceki commit'ten aynı bin yeniden derlenir.
- Kalibrasyon ve codeplug bu işlerden etkilenmez; yalnız firmware değişir.

## 8. Önerilen sıra

1. Aşama 0 + Aşama 1 (YSF yazısı dahil): tek sürüm, sen yükleyip ölçümleri okursun.
2. Ölçümlere göre Aşama 2.
3. Aşama 3 + 3b.
4. Bundan sonra NXDN, ardından M17.
