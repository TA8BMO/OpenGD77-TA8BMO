# TA8BMO All Mode – Simülasyon test ortamı

Telsize hiç dokunmadan firmware'i bilgisayarda test etmek için. İki katman var:

1. **Host testleri (PC'de C):** firmware'in kendi C dosyaları (mod arenası, APRS çözücü, P25, YSF) PC derleyicisiyle derlenip sentetik ve kayıtlı sinyallerle beslenir. Saniyeler sürer.
2. **Firmware simülasyonu (Renode):** derlenmiş 10W PLUS ELF dosyası, öykünülmüş bir STM32F405 üzerinde olduğu gibi çalışır. Telsizin ekranı, tuşları, PTT, SPI flash, AT1846S, ADC ve I2S ses hattı modellenmiştir. Bir betik telsizi bir kullanıcı gibi kullanır. Birkaç dakika sürer.

Hiçbir şey yayın yapmaz: "TX" adımları yalnızca sanal AT1846S'in yazmacını kontrol eder.

## Çalıştırma

```powershell
.\run_tests.ps1
```

Sadece host testleri (hızlı):

```powershell
.\run_tests.ps1 -SkipRenode
```

Sadece firmware simülasyonu:

```powershell
.\run_tests.ps1 -SkipHost
```

Tüm paket yaklaşık 7 dakika sürer (host testleri ~10 s, gerisi Renode). Şu anki durum: **105 kontrol, hepsi geçiyor**.

Sonuç `out\report.txt` dosyasına yazılır: her satır `[PASS]`, `[FAIL]` veya `[INFO]`, her test grubunun sonunda `[SUMMARY]`, en sonda `TOTAL`. Çıkış kodu başarısız kontrol sayısıdır (0 = hepsi geçti).

Ekran görüntüleri `out\ui_*.png`, ses dosyaları `out\*.wav` olarak kaydedilir.

## Gerekenler

### Tarayıcıdan firmware'i deneme

Proje kökündeki `Sanal-Telsiz.cmd` dosyası Node.js ile yerel paneli başlatır ve tarayıcıyı açar. Renode ve 10 W Plus ELF yolları aşağıdaki tabloda verilmiştir. Panelin adresi `http://127.0.0.1:8776/`. Node.js dışında bir npm paketi gerekmez.

**Firmware’i dene** düğmesi her oturum için ayrı bir sanal telsiz açar. İlk açılış bu bilgisayarda yaklaşık iki dakika sürebilir. Ön panel ve büyütülmüş görünüm aynı LCD'yi ve tuş takımını kullanır. Yeşil tuş seçer, kırmızı geri döner. Klavyede yukarı/aşağı ön panel oklarını, sol/sağ kadranı çalıştırır. Uzun basma için tuşu basılı tutabilir veya **Uzun bas** seçeneğini kullanabilirsin. **Birlikte bas** seçildikten sonra SK1 veya SK2'ye ve ardından ikinci tuşa basılır.

Sayfayı yenilemek aynı sekmedeki telsize geri döner. Oturumu bitirmek veya 20 dakika bağlantısız kalmak o oturumun ayarlarını siler. Yeni oturum iki örnek kanallı başlangıç kodplug'uyla açılır. Simülatörün donanım sınırları aşağıda listelenmiştir.

Web sunucusu yalnızca loopback adresini dinler. Paylaşılan kurulumda aynı origin altında HTML, `/radio.js` ve `/api/radio` yollarının Node servisine yönlendirilmesi ve genel alan adının `SIM_WEB_HOST` ile tanımlanması gerekir. `SIM_WEB_PORT` yerel portu değiştirir. Statik GitHub Pages barındırması tek başına Renode sürecini çalıştırmaz.

| Araç | Varsayılan yer | Değiştirmek için |
|---|---|---|
| gcc (w64devkit) | `%USERPROFILE%\sim_tools\w64devkit\bin\gcc.exe` | `$env:SIM_GCC` |
| Renode 1.17 (portable) | `%USERPROFILE%\sim_tools\renode_unzip\*\renode.exe` | `$env:SIM_RENODE` |
| arm-none-eabi-gdb | STM32CubeIDE içinde (`C:\ST\...`) | `$env:SIM_GDB` |
| Firmware ELF | `..\MDUV380_10W_PLUS_FW\MDUV380_firmware.elf` | `$env:SIM_ELF` (boşluksuz yol) |

gdb yalnızca ELF'ten adres ve menü numaralarını okumak için kullanılır. Böylece firmware yeniden derlenip değişkenler yer değiştirse de test çalışır. Renode testi, **son derlenmiş** ELF'i çalıştırır: önce firmware'i derleyin.

## Neler test ediliyor

### Host testleri
- **arena** (23): mod arenasının sahiplik kuralları; APRS, kayıt cihazı ve P25/YSF; 1000 rastgele kesme ve ana döngü sırası; hizalama ve boyut.
- **aprs** (16): AFSK 1200 paketleri (temiz, mesaj, ack id), gürültü taraması, arena paylaşımı (kayıt sırasında yazmama, P25'in yarıda kestiği paketi çözmeme), telsizin kendi benchmark'ı.
- **p25** (37): IMBE kodlayıcı → çağrı vericisi → C4FM modülasyon → yazılım modem → çerçeveleyici → P25 alıcı zinciri. Temiz, gürültülü (SNR 21/15/10 dB), DC kayması, ±150 ppm saat hatası, geç katılma, NAC filtresi ve gerçek bir P25 kaydı (`testdata\p25_cap2_sig.wav`, TG 10200).
- **ysf** (13): YSF V/D çerçeveleri (başlık, 40 iletişim çerçevesi, sonlandırıcı), FICH, DG-ID, çağrı işareti, AMBE+2 ses kanalları, gürültü ve frekans/saat hataları.

### Firmware simülasyonu (Renode, `renode\ui_test.resc`)
1. Boş flash ile ilk açılış: "Settings Updated" mesajı.
2. Yeşil (OK) → dil menüsü → yeşil → VFO ekranı.
3. Batarya okuması (ADC → 7.4 V), AT1846S alışta.
4. Yeşil → ana menü, aşağı ok → imleç kayar, kırmızı → VFO ekranına dönüş (ekran öncekiyle aynı).
5. Boş kod planındaki VFO "Sadece Rx" olarak gelir: PTT → "HATA / Sadece Rx", verici açılmaz; hata ekranı kendiliğinden kapanır.
6. VFO normal yapılınca PTT → TX ekranı (TOT sayacıyla), AT1846S verici biti açık / alıcı kapalı; PTT bırakılınca alışa ve VFO ekranına dönüş.
7. Ayarların SPI flash'a yazıldığı.

## Dosyalar

| Dosya | Ne |
|---|---|
| `run_tests.ps1` | Hepsini derler, çalıştırır, raporu yazar |
| `host\sim_common.*` | Test çerçevesi (PASS/FAIL, WAV okuma/yazma, rastgele sayı) ve firmware'in beklediği globaller |
| `host\sim_c4fm.*` | C4FM modülatörü (P25 ve YSF için, gürültü / DC / saat hatası) |
| `host\test_*.c` | Host testleri |
| `host\stubs\` | Donanım başlıklarının PC sürümleri |
| `testdata\` | Telsizden alınmış gerçek kayıtlar |
| `renode\boot.resc` | Makineyi kurar ve ELF'i yükler |
| `renode\ui_test.resc` | Kullanıcı senaryosu |
| `renode\stm32f405.repl` | STM32F405 (Renode'un stm32f4.repl'inden, Antmicro MIT) |
| `renode\mduv380_board.repl` | Telsizin kartı: hangi model nereye bağlı |
| `renode\HX8353E.cs` | 160×128 renkli ekran (PNG kaydı, ekran farkı) |
| `renode\MDUV380Keys.cs` | Tuş matrisi, yan tuşlar, PTT |
| `renode\W25Q128.cs` | SPI flash |
| `renode\AT1846S.cs` | Alıcı-verici çipi (I2C) |
| `renode\STM32F4_ADCSim.cs` | ADC: batarya, ses, mikrofon, sıcaklık |
| `renode\STM32F4_DMAQ.cs` | DMA (dairesel ve çift tampon modlarıyla) |
| `renode\STM32F4_SPIQ.cs` | SPI denetleyicisi (bayt kaybetmeyen) |
| `renode\MDUV380_I2S.cs` | HR-C6000 ile ses hattı: I2S saati ve ses DMA'sı, WAV giriş/çıkış |

## Renode'u elle kullanmak

`sim` klasöründen:

```powershell
& "$env:USERPROFILE\sim_tools\renode_unzip\renode_1.17.1-portable\renode.exe" --console -e "include @renode/boot.resc"
```

Monitör komutlarından bazıları:

```
emulation RunFor "5"
keys Press "GREEN"      (tuşlar: 0-9 STAR HASH GREEN RED UP DOWN SK1 SK2 PTT PTT_EXT)
keys Release "GREEN"
lcd SaveScreen @C:/yol/ekran.png
adc1 Battery 2400       (pil gerilimini düşür)
i2s3 LoadRxWav @C:/yol/ses.wav     (alıcıya 8 kHz mono ses ver)
i2s3 SaveTxWav @C:/yol/cikis.wav   (firmware'in çaldığı sesi kaydet)
i2c3.at1846s GetRegister 0x30
```

Bir tuşun algılanması için en az 0.2 s basılı tutulması gerekir: firmware tuşu 20 taramadan sonra kabul eder.

## Sınırlar

- **HR-C6000 modellenmedi:** bit-bang SPI yazmaçları sıfır okunur. DMR yolu bu yüzden simülasyonda çalışmaz. FM, menüler ve arayüz çalışır.
- AT1846S yalnızca yazmaç düzeyinde: RF, RSSI ve ses yolu yok (RSSI elle ayarlanabilir).
- Renode gerçek zamandan yaklaşık 15-20 kat yavaştır. Telsizin 1 saniyesi ≈ 15-20 s sürer.
- Kalibrasyon ve PA tabloları test edilmez ve değiştirilmez.
- Simülasyon, gerçek telsizde yapılacak son kontrolün yerini tutmaz.
