# TA8BMO Link

Uzaktan telsiz: telsiz evde bilgisayara USB ile bağlı, sen telefondan dinler, konuşur, kanal değiştirir, frekans girer ve telsizin kendi ekranını görürsün.

```
Telsiz (Link firmware) ──USB── PC (bridge.py) ──internet/Tailscale── Telefon (tarayıcı)
```

## Neler var
- **RX sesi:** squelch açıkken alınan ses telefona gelir (FM; DMR'de hoparlöre giden ses).
- **TX sesi:** telefonun mikrofonu telsizden gönderilir. Ses, telsizin bip pininden (PC8) PWM ile HR-C6000'in mikrofon girişlerine verilir. Gerçek mikrofon bu sırada kapalıdır.
- **PTT:** büyük düğme (masaüstünde boşluk tuşu).
- **Tuşlar:** Yeşil, Kırmızı, ▲▼, 0-9, *, #, SK1, SK2, Turuncu ve kanal düğmesi. Basılı tuttuğun süre aynen gider, yani uzun basma da çalışır.
- **Frekans girişi** (VFO ekranında).
- **Telsizin ekranı** canlı olarak gösterilir.

## Güvenlik
- Telsiz, PC'den en az saniyede bir "PTT" duymazsa yayını kendisi keser. İnternet ya da USB koparsa telsiz yayında kalmaz.
- Köprü de, telefondan 0,8 saniye PTT gelmezse bırakır.
- Bir yayın en fazla 3 dakika sürer (telsizin kendi TOT ayarı da geçerli). Tekrar göndermek için PTT'yi bırakıp yeniden basmak gerekir.
- Sayfa şifreyle korunur. **Şifresiz internete açma.**
- TX gücü, kalibrasyon ve PA ayarları değişmedi; PTT telsizin normal gönderme ekranından geçer.

## Kurulum
1. Telsize `OpenMDUV380_TA8BMO_LINK_...bin` yükle (10W Plus ya da 5W, kendi modelin).
2. PC'ye Python 3 kur, sonra:
   ```
   pip install pyserial aiohttp
   ```
3. Telsizi programlama kablosuyla PC'ye tak. CPS'i kapat (port boş olmalı).
4. Köprüyü başlat:
   ```
   python bridge.py --password GIZLI_SIFRE
   ```
   Telsiz ekranında "USB link bagli" yazar.
5. Aynı evde: telefondan `http://PC-ADI:8080` aç. Windows güvenlik duvarı sorarsa izin ver.

### Dışarıdan erişim ve mikrofon (HTTPS)
Tarayıcılar mikrofonu yalnızca HTTPS sayfalarında açar. En kolay yol [Tailscale](https://tailscale.com) (ücretsiz):
1. PC'ye ve telefona Tailscale kur, aynı hesapla giriş yap.
2. PC'de: `tailscale serve --bg 8080`
3. Çıkan `https://pc-adi.xxxx.ts.net` adresini telefonda aç.

Bu yolla modemde port açmaya gerek kalmaz ve adres yalnızca senin cihazlarından görülür.

## Ayarlar
- **Mikrofon** kaydırıcısı: TX ses seviyesi. İlk denemede düşük güçte, başka bir telsizle dinleyerek ayarla.
- **Hoparlör** kaydırıcısı: telefondaki ses seviyesi.
- `--screen-interval 0.4`: ekran yenileme aralığı (saniye). Mobil veride 1.0 yapabilirsin.
- `--port COM5`: port otomatik bulunmazsa elle ver.

## QMX+ HF (QRP Labs QMX / QMX+)
QMX USB ile bağlıysa köprü onu kendisi bulur (CAT portu + USB ses kartı); sayfanın üstündeki **QMX+ HF** sekmesinden kullanılır. Gerekli paketler: `pip install numpy sounddevice` (BASLAT.cmd kurar).
- **Şelale:** QMX IQ moduna alınır (CAT `Q91;`), 48 kHz genişliğinde spektrum ve şelale görünür. Bir sinyale dokun: telsiz o frekansa gider. Kırmızı çizgi telsizin frekansı, mavi gölge dinlenen bant. QMX'in 12 kHz ara frekanslı yapısı yüzünden telsiz frekansı şelalenin ortasında değil, sağ kenara 12 kHz uzaklıktadır (ölçüldü: IQ merkezi = telsiz frekansı − 12 kHz, LSB ve USB'de aynı).
- **Dinleme:** USB / LSB / CW / AM demodülasyonu köprüde yapılır, ses telefona gelir.
- **Konuşma (SSB):** yalnızca LSB / USB'de. BAS-KONUŞ'a (veya uygulamada ses kısma tuşuna) basınca köprü IQ modunu kapatır, SSB ses kaynağını USB yapar (`SS0;`), mikrofon sesini QMX'in ses kartına verir ve `TX;` gönderir. Bırakınca `RX;`, ses kaynağı ve IQ modu eski hâline döner. Yayın sırasında şelale durur. PTT 0,8 s yenilenmezse yayın biter; en fazla 3 dakika.
- Köprü kapanınca (pencereyi kapatmak dahil) QMX alışa alınır ve IQ modu eski hâline getirilir; WSJT-X gibi programlar normal çalışır. WSJT-X açıkken CAT portunu o kullandığı için köprü QMX'e bağlanamaz.
- İlk yayını yapay yükle (dummy load) ya da düşük güçte, başka bir alıcıdan dinleyerek dene; ses seviyesi sayfadaki **Mikrofon** kaydırıcısıyla ayarlanır.
- QMX menüsünde SSB ses kaynağını **Auto** yaparsan köprü her yayında kaynağı değiştirmek zorunda kalmaz.
- `--qmx-port COM7`: port otomatik bulunmazsa; `--no-qmx`: QMX desteğini kapat.

## Android uygulaması (ses tuşu ile PTT)
Telefonun tarayıcısı ses tuşlarını sayfaya vermez. `TA8BMO-Link.apk` aynı sayfayı bir uygulama içinde açar ve **ses kısma tuşunu PTT yapar**: basılı tuttuğun sürece yayın, bırakınca alış. Ses kısılmaz. Ekrandaki BAS-KONUŞ da çalışmaya devam eder.
- Kurulum: APK'yı telefona at, aç; "bilinmeyen kaynaklardan yükleme" iznini bir kez ver.
- İlk açılışta Link adresini (https) sorar. Geri tuşu menüsünden adres değiştirilir veya sayfa yenilenir.
- Mikrofon iznini ilk BAS-KONUŞ girişinde ister. Uygulama arka plana geçerse PTT bırakılır. Uygulama açıkken ekran kapanmaz.
- Derleme: `android/build.sh` (Gradle yok; JDK 17 ve Android SDK platform 34 + build-tools 34.0.0 gerekir). İmza anahtarı repo dışında tutulur; güncellemeler aynı anahtarla imzalanmalıdır.

## Notlar
- Kablo takılıyken yayın yapılıyor. 10W'ta RF'in USB'ye geri dönmesine karşı kabloya ferrit tak; ilk denemeleri düşük güçte yap.
- FM TX yolu ton testinde temiz çıktı. DMR'de uzaktan konuşma aynı girişten geçtiği için çalışmalı, ama henüz denenmedi.
- Link firmware'i yalnızca Türkçe'dir. Dahili kılavuz ve diğer diller yer açmak için çıkarıldı. CPS ile kodplug okuma/yazma aynen çalışır (köprü kapalıyken).

## Kararlılık
- Bridge çalıştığı sürece bilgisayar uykuya geçmez (ekran kapanabilir). Uyku USB'yi, Tailscale'i ve bridge'i birden keser.
- Telsizden 2,5 sn veri gelmezse bridge linki yeniden kurar (HELLO). 15 sn hiç cevap yoksa portu kapatıp yeniden açar. Telefona "telsiz bekleniyor" gider.
- Bridge sayfaya en az 2 sn'de bir mesaj yollar. Sayfa 7 sn bir şey duymazsa (ağ değişti, bağlantı ölü) kendiliğinden yeniden bağlanır.
- Her şey, saatiyle, bridge.py'nin yanındaki `link_log.txt` dosyasına da yazılır (5 MB'ta `link_log_eski.txt` olur). Python çökerse nerede çöktüğü de buraya yazılır.
- BASLAT.cmd, yanlış ayar (çıkış kodu 2: kısa şifre vb.) dışında her kapanışta bridge'i yeniden başlatır.
- Telsiz yayındayken USB kopuyorsa (Windows "USB aygıtı tanınmadı", Kod 10/43) sebep RF'tir: kabloya ferrit, anteni bilgisayardan uzaklaştırmak, arka USB portu.

## Protokol (geliştiriciler için)
Çerçeve: `0xA5, tür, uzunluk, veri…, toplam` (toplam = tür + uzunluk + veri baytları, 8 bit). İlk çerçeve HELLO (0x10) olmalıdır; ondan önce port CPS içindir. Ayrıntılar `application/source/functions/link.c` başındaki açıklamada.

| Yön | Tür | Veri |
|---|---|---|
| PC→telsiz | 0x01 ses | µ-law, 8 kHz |
| | 0x02 PTT | [1/0], basılıyken en az saniyede bir |
| | 0x03 tuş | [kod][SK1=1, SK2=2, Turuncu=4][süre/10 ms] |
| | 0x04 düğme | [işaretli adım] |
| | 0x05 frekans | u32 LE, 10 Hz birimi |
| | 0x06 ekran iste · 0x07 ping · 0x08 bitir · 0x10 HELLO | |
| Telsiz→PC | 0x81 ses | µ-law, 8 kHz |
| | 0x82 durum | bayraklar, RSSI, RX/TX frekansı, pil, tampon, kanal adı, menü |
| | 0x83 ekran | [no][başlangıç pikseli u16][bayrak] + [adet, renk yüksek bayt, renk düşük bayt]… |
| | 0x90 HELLO | [sürüm][1 = 10W Plus] |
