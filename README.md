<div align="center">

<a href="https://ta8bmo.github.io/OpenGD77-TA8BMO/"><img src="docs/img/hero.png" alt="TA8BMO All Mode: DMR, FM, P25, YSF, NXDN, M17 and D-STAR on one handheld, and on your phone" width="100%"></a>

# TA8BMO All Mode

**Seven modes on one handheld. And the whole radio on your phone, with one QR code.**

Free firmware for the TYT MD-UV380 / MD-UV390, Retevis RT3S and Baofeng DM-1701, based on OpenGD77.

[![Latest release](https://img.shields.io/github/v/release/TA8BMO/OpenGD77-TA8BMO?label=release&color=0f3d33)](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/TA8BMO/OpenGD77-TA8BMO/total?color=0f3d33)](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases)
[![Stars](https://img.shields.io/github/stars/TA8BMO/OpenGD77-TA8BMO?style=flat&color=e2711d)](https://github.com/TA8BMO/OpenGD77-TA8BMO/stargazers)
![Languages](https://img.shields.io/badge/menu%20languages-9-0f3d33)

### [⚡ Flash the firmware](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html) &nbsp;·&nbsp; [💻 PC program](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO.exe) &nbsp;·&nbsp; [📱 Android app](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO-Link.apk) &nbsp;·&nbsp; [🛠 Web CPS](https://ta8bmo.github.io/OpenGD77-TA8BMO/cps.html)

[Türkçe](#türkçe) · [Español](#español) · [Русский](#русский) · [Deutsch](#deutsch) · [Français](#français) · [Português](#português) · [Polski](#polski) · [Italiano](#italiano)

</div>

> ⭐ **We are on the way to 1,000 stars.** If the project is useful to you, press **Star** at the top of this page. It costs nothing, and it is how other hams find it.

## Your radio, on your phone

<img src="flasher/img/link.gif" alt="Plug the radio in, scan the code, listen, hold to talk" width="100%">

1. **Open [TA8BMO.exe](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO.exe)** on your PC and plug the radio in with its programming cable. One file, nothing to install.
2. **Scan the QR code** on the screen with the **[Android app](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO-Link.apk)**. No account, no router settings, no port forwarding.
3. **Listen and talk from anywhere.** You see the radio's real screen, press its real keys, and the volume-down key is your PTT.

On an iPhone, scan the same code with the camera: it opens in the browser. A second code is **listen-only**, for friends.

The PC program can do more:

- **Channels:** the Web CPS, without internet.
- **Load firmware:** keeps the file and flashes the radio even when you are offline.
- **APRS iGate:** the packets your radio hears appear on aprs.fi. Receive only.
- **Updates itself**, and so does the Android app. Every update is signed.

[Everything about the apps, with questions and answers](https://ta8bmo.github.io/OpenGD77-TA8BMO/telefon.html)

> Transmitting remotely is for licensed amateurs, under the rules of your country. Use an **outdoor antenna**: next to the PC, RF drops the USB connection.

## What the radio can do

<table>
<tr>
<td align="center" width="33%"><img src="flasher/img/ab_vfo.png" width="100%"><br><b>A/B dual watch</b><br>two channels at once, now in every mode</td>
<td align="center" width="33%"><img src="docs/img/sms_inbox.png" width="100%"><br><b>DMR SMS</b><br>inbox, replies, ready-made texts</td>
<td align="center" width="33%"><img src="docs/img/fox_hunt.png" width="100%"><br><b>Fox hunt</b><br>level, graph, peak and distance</td>
</tr>
<tr>
<td align="center"><img src="flasher/img/menu_dial.png" width="100%"><br><b>Menu: Dial</b></td>
<td align="center"><img src="flasher/img/menu_scale.png" width="100%"><br><b>Menu: Scale</b></td>
<td align="center"><img src="flasher/img/menu_keypad.png" width="100%"><br><b>Menu: Keypad</b></td>
</tr>
</table>

| Mode | Receive | Transmit | Notes |
| --- | :---: | :---: | --- |
| DMR | ✅ | ✅ | Tier II, talkgroup kept per channel, SMS |
| FM | ✅ | ✅ | 5-Tone, DTMF, CTCSS/DCS |
| P25 | ✅ | ✅ | Phase 1. Trunk listening is experimental |
| YSF (C4FM) | ✅ | ✅ | DN and VW, DG-ID, Wires-X page |
| NXDN | ✅ | ✅ | 4800, and 9600 with half-rate voice |
| M17 | ✅ | ✅ | Codec2 voice |
| D-STAR | ✅ | ✅ | Reflector, module, repeater callsign |
| **ALL** | ✅ | ✅ | Finds the mode by itself; you answer in the mode heard last |

- **SSTV:** receives pictures from the space station and other hams, keeps them in a gallery, sends them, and follows Doppler by itself
- **APRS:** automatic beacons, stations nearby, message box, digipeater
- **Repeaters nearby**, band scope up to ±5 MHz, Near Signal finder, DMR finder, priority scan, RX recorder, Morse
- **Your own shortcuts** on SK1, SK2 and the red key, a short introduction at first start, Help in the menu
- **Nine menu languages:** English, Turkish, Spanish, Russian, German, French, Portuguese, Polish, Italian
- TX power, calibration, PA and RF tables are **untouched**

## Supported radios

| Radio | Also sold as | File to choose |
| --- | --- | --- |
| TYT MD-UV390 Plus 10W | | **Plus 10W** |
| TYT MD-UV380 / MD-UV390 (5W) | Retevis RT3S | **5W** |
| Baofeng DM-1701 | Retevis RT84 | **DM-1701** |

> **Use the right file.** Never flash one model's file on another model. The single-band TYT MD-380 / MD-390 are **not** supported.

## Flash it in two minutes

Open **[the web loader](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** in Chrome or Edge, or use *Load firmware* in the PC program. You only need the programming cable; the file DMR voice needs is already included.

1. **Update mode:** radio off, cable in, then hold **PTT and the side key just above it** while turning it on. The screen stays blank.
2. **Pick** the version, your model and the menu language.
3. Press **Connect radio**, then **Flash firmware**. When it says done, unplug the cable and power-cycle the radio.

Your channels stay. **On Windows, once per computer:** with the radio in update mode, run `TA8BMO_Driver_Setup.cmd` from the loader page and choose **1**. It changes only the radio in update mode; option **2** brings the old driver back. Linux and macOS need nothing.

## Web CPS

**[Read, edit and write your codeplug in the browser](https://ta8bmo.github.io/OpenGD77-TA8BMO/cps.html).** Channels, zones, contacts from RadioID, repeater lists, CSV, the radio's colours, SSTV pictures, APRS and shortcut settings. It downloads a backup before every write and never touches the calibration.

## What's new in v2.1

- **The PC program and the new Android app:** connect with a QR code, no Tailscale, no Python
- **A/B in every mode**, and the automatic **ALL** mode
- **SSTV** receive, gallery and transmit; **DMR SMS** with a new set of screens
- **Automatic APRS**, stations nearby, message box, digipeater, a window when a station is heard
- **Repeaters nearby** from a list you load in the Web CPS
- **Key shortcuts**, introduction, Help, a "not saved" notice, priority scan, net reminder, battery page with time left
- **New screens** for fox hunt and the DMR finder; band scope up to ±5 MHz
- **D-STAR transmit audio** no longer cuts the low part of the voice; loudness of the digital modes evened out
- **5-Tone** calls go out at a lower level, so other radios and repeaters should not clip them
- **Wires-X** page for YSF, **NXDN 9600**, optional **DMR AES-256** (up to four keys, chosen per channel)
- On 25 December the radio greets you. You can switch it off: Radio > General options

**Changed keys:** on a DMR channel a short press of `*` now writes an SMS; hold `*` to change the timeslot. A long press of the red key in a settings page now drops your changes, as a short one does.

DMR SMS with other brands, the digipeater, Wires-X, NXDN 9600 and AES are brand new: please [tell us how they work for you](https://github.com/TA8BMO/OpenGD77-TA8BMO/issues). Encryption is not allowed on the amateur bands in most countries; using AES is your own responsibility.

Older versions are in the [changelog](CHANGELOG.md).

<details>
<summary><b>D-STAR through a repeater</b></summary>

1. Main menu > Radio > Digital Modes > **DST Rptr**: choose **Ch. name**, then give the channel the repeater's
   callsign as its name (for example `BI4SVJ`), or type the callsign there. The Web CPS has the same setting
   under **Radio settings**.
2. Set **DST Module** to the repeater's module (A, B, C...).
3. The channel needs the repeater's shift: RX and TX frequencies that differ.

For your own hotspot leave **DST Rptr** on **Hotspot**. To pick a target (CQ, echo, info, link, unlink, VIS ON, VIS OFF)
press **#** on a D-STAR channel, then confirm with the green key and press PTT once.

</details>

## Known limitations

- A/B listens to its two sides in turn, so the very start of a call can be missed. A side set to ALL or to P25 trunking is not shared: then only the selected side is heard.
- P25 Phase 2 (TDMA) is not supported.
- The official OpenGD77 CPS does not know the new channel modes and shows them as DMR. Writing from it also resets the 5-Tone ANI settings. Use the Web CPS.

## Safety

- This is a hobby build: use it at your own risk and keep a backup of your codeplug.
- **Never transmit with the programming cable connected.** The one exception is the phone connection, which is made for it: lowest power and an outdoor antenna.
- To go back, pick an older version in the loader, or flash the official OpenGD77.

<details>
<summary><b>Questions and answers</b></summary>

**Does it work on the Retevis RT3S?**
Yes, the RT3S is the same radio as the TYT MD-UV380: use the **5W** file.

**The OpenGD77 CPS firmware loader crashes Windows (blue screen).**
The old desktop loader uses ST's STTub30 kernel driver, which can crash Windows when
the USB connection drops for a moment. Use the web loader with the WinUSB driver,
and a USB port on the back of the PC without a hub.

**The loader stops with "state null" during erase.**
The USB connection dropped. The radio is safe: update mode is in the processor's
ROM and is never erased. Move the cable to another port (or try another cable),
enter update mode again and flash again.

**How do I change the transmit power?**
Hold SK2 and press Up or Down on the channel or VFO screen, or go to main menu > Radio > Radio options > Power.
A channel with its own power in Channel Details keeps that one.

**How do I reset all settings?**
Hold SK2 while you switch the radio on. This restores the default settings; your channels, zones and contacts stay.

**Windows warns me about TA8BMO.exe.**
The program has no paid certificate. Press "More info", then "Run anyway". Its checksum is in `SHA256SUMS.txt` on the release page.

**DMR has no voice.**
The AMBE codec is missing. Flash with the web loader, which adds it for you.

</details>

## Credits

Based on [OpenGD77](https://www.opengd77.com), originally conceived by Kai DG4KLU
and developed by Roger VK3KYY with Daniel F1RMB, Alex DL4LEX, Colin G4EML and many
others. My starting point was [jamarju's fork](https://github.com/jamarju/opengd77).
Polish menus from OpenGD77's translation (SQ7PTE), with thanks to M0SQQ for his Polish work.

Third-party components (mbelib, codec2, KISS FFT and others) are listed with their
licences in [THIRD_PARTY_LICENSES.txt](flasher/THIRD_PARTY_LICENSES.txt), which also
comes with every release. The codec2 source as used here is in the release
(`TA8BMO_AllMode_codec2_source.zip`).

Some voice coding methods (IMBE/AMBE) may be covered by patents in some
countries. Check what applies where you live.

## License

**The firmware source of v2.1 is in the [opengd77](opengd77) folder**, without the D-STAR mode: D-STAR is only in the
official releases. The PC program and the Android app are in [apps](apps) (GPL-3.0).

- My own parts of the firmware: [LICENSE-TA8BMO.txt](opengd77/LICENSE-TA8BMO.txt). You may use and change them, also a
  single mode or screen, but **the credit stays**: `Based on TA8BMO All Mode - github.com/TA8BMO/OpenGD77-TA8BMO` on the
  Credits screen, in the README and on the download page. Changed versions publish their source and carry their own name.
- OpenGD77: [license.txt](opengd77/license.txt).

**Commercial use is not allowed.** If you pass on a binary, pass on the license texts with it.

The Windows program and the Android app are open source, under a licence of their own: [GPL-3.0 with author attribution](apps/NOTICE). Their code is in the [apps](apps) folder.

## Support

The firmware and the programs are free and will stay free. **[⭐ A star](https://github.com/TA8BMO/OpenGD77-TA8BMO)** helps most: on to 1,000. You can also share the project with your club, repeater group or on social media, or [☕ buy me a coffee](https://buymeacoffee.com/ta8bmo). A donation is a gift and comes with no licence, support or warranty.

Bugs and ideas: [open an issue](https://github.com/TA8BMO/OpenGD77-TA8BMO/issues). Please write your model, the firmware version and the mode.

<a href="https://star-history.com/#TA8BMO/OpenGD77-TA8BMO&Date"><img src="https://api.star-history.com/svg?repos=TA8BMO/OpenGD77-TA8BMO&type=Date" alt="Star history" width="70%"></a>

73 de TA8BMO

---

# Türkçe

**Tek el telsizinde yedi mod. Üstelik tek bir QR koduyla telsizin tamamı telefonunuzda.**

TYT MD-UV380 / MD-UV390, Retevis RT3S ve Baofeng DM-1701 için OpenGD77 tabanlı, ücretsiz yazılım: DMR, FM, P25, YSF, NXDN, M17 ve D-STAR.

**[⚡ Yazılımı yükle](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** · **[💻 Bilgisayar programı](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO.exe)** · **[📱 Android uygulaması](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO-Link.apk)** · **[🛠 Web CPS](https://ta8bmo.github.io/OpenGD77-TA8BMO/cps.html)**

> ⭐ **Hedefimiz 1.000 yıldız.** Proje işinize yaradıysa sayfanın üstündeki **Star** düğmesine basın. Ücretsizdir ve başka amatörlerin bizi bulmasını sağlar.

### Telsiziniz telefonunuzda

1. Bilgisayarda **[TA8BMO.exe](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO.exe)**'yi açın, telsizi programlama kablosuyla takın. Tek dosya, kurulum yok.
2. Ekrandaki **QR kodunu [Android uygulamasıyla](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO-Link.apk) okutun.** Hesap, modem ayarı ve port açma gerekmez.
3. **Nerede olursanız olun dinleyin ve konuşun.** Telsizin gerçek ekranını görür, gerçek tuşlarına basarsınız; ses kısma tuşu PTT olur.

iPhone'da aynı kodu kamerayla okutun, tarayıcıda açılır. İkinci kod **yalnız dinleme** içindir.

Bilgisayar programı ayrıca kodplug düzenler, yazılımı internetsiz de yükler, APRS iGate olur ve kendini günceller. [Ayrıntılar ve sorular](https://ta8bmo.github.io/OpenGD77-TA8BMO/telefon.html)

> Uzaktan yayın yalnızca lisanslı amatörler içindir. **Dış anten kullanın:** anten bilgisayara yakınsa RF, USB bağlantısını koparır.

### Telsiz neler yapabiliyor

- **Yedi mod ve ALL:** ALL modu gelen modu kendisi bulur, son duyduğu modda yanıtlarsınız
- **A/B çift dinleme** artık bütün modlarda
- **SSTV:** uzay istasyonundan ve amatörlerden gelen resimleri alır, galeriye kaydeder, gönderir, Doppler'i kendisi izler
- **DMR SMS:** gelen kutusu, yanıt, hazır metinler
- **APRS:** otomatik konum, yakındaki istasyonlar, mesaj kutusu, tekrarlayıcı (digipeater)
- **Yakındaki röleler**, ±5 MHz'e kadar band scope, Yakın Sinyal, DMR bulucu, tilki avı, öncelikli tarama, RX kayıt, mors, 5-Ton, DTMF
- **Kendi kısayollarınız**, ilk açılışta tanıtım, menüde Yardım, dokuz menü dili
- TX gücüne, kalibrasyona, PA'ya ve RF tablolarına **dokunulmadı**

### Desteklenen telsizler

| Telsiz | Diğer adı | Seçilecek dosya |
| --- | --- | --- |
| TYT MD-UV390 Plus 10W | | **Plus 10W** |
| TYT MD-UV380 / MD-UV390 (5W) | Retevis RT3S | **5W** |
| Baofeng DM-1701 | Retevis RT84 | **DM-1701** |

> **Doğru dosyayı seçin.** Bir modelin dosyasını başka bir modele yüklemeyin. Tek bantlı TYT MD-380 / MD-390 desteklenmez.

### İki dakikada yükleme

Chrome ya da Edge'de **[web yükleyiciyi](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** açın ya da bilgisayar programındaki *Yazılım yükle* bölümünü kullanın.

1. **Yükleme modu:** telsiz kapalıyken kabloyu takın, **PTT ile hemen üstündeki yan tuşa** basılı tutarak açın. Ekran boş kalır.
2. Sürümü, modelinizi ve menü dilini **seçin**.
3. **Telsizi bağla**'ya, sonra **Firmware'i yükle**'ye basın. "Tamamlandı" yazınca kabloyu çıkarıp telsizi kapatıp açın.

Kanallarınız silinmez. **Windows'ta bilgisayar başına bir kez:** telsiz yükleme modundayken sayfadaki `TA8BMO_Driver_Setup.cmd` dosyasını çalıştırıp **1**'i seçin.

### v2.1'de yeni

- **Bilgisayar programı ve yeni Android uygulaması:** QR koduyla bağlantı; Tailscale ve Python gerekmez
- **A/B'de bütün modlar** ve otomatik **ALL** modu
- **SSTV** alma, galeri ve gönderme; yeni ekranlarıyla **DMR SMS**
- **Otomatik APRS**, yakındaki istasyonlar, mesaj kutusu, tekrarlayıcı, istasyon duyulunca pencere
- Web CPS'ten yüklenen listeyle **yakındaki röleler**
- **Kısayol tuşları**, tanıtım, Yardım, "Kaydedilmedi" uyarısı, öncelikli tarama, net hatırlatıcı, kalan süreyi gösteren pil sayfası
- **Tilki avı** ve **DMR bulucu** için yeni ekranlar
- **D-STAR gönderme sesi** artık sesin alt kısmını kesmiyor; dijital modların ses seviyeleri dengelendi
- **5-Ton** daha kısık gidiyor; başka telsizlerde ve rölelerde kırpılmaması için
- YSF için **Wires-X** sayfası, **NXDN 9600**, isteğe bağlı **DMR AES-256** (dört anahtara kadar, kanal başına)
- 25 Aralık'ta telsiz sizi karşılar. Kapatmak için: Telsiz > Genel Seçenekler > Özel gün

**Değişen tuşlar:** DMR kanalında `*` tuşuna kısa basmak artık SMS yazar, TS değiştirmek için basılı tutun. Ayar sayfasında kırmızıya uzun basmak da artık değişiklikleri geri alır.

Başka marka telsizlerle DMR SMS, tekrarlayıcı, Wires-X, NXDN 9600 ve AES çok yeni: nasıl çalıştığını [bize yazın](https://github.com/TA8BMO/OpenGD77-TA8BMO/issues). Şifreleme çoğu ülkede amatör bantlarda yasaktır; AES kullanmanın sorumluluğu size aittir.

<details>
<summary><b>D-STAR rölesi kullanma</b></summary>

1. Ana menü > Telsiz > Dijital Modlar > **DST Röle**: **Kanal adı** seçip kanala rölenin çağrı adını verin (örneğin
   `BI4SVJ`) ya da çağrı adını orada yazın. Aynı ayar Web CPS'te **Telsiz ayarları** sekmesindedir.
2. **DST Modül**'ü rölenin modülü yapın (A, B, C...).
3. Kanalda rölenin kayması olmalı: RX ve TX frekansları farklı.

Kendi hotspot'unuz için **DST Röle** ayarını **Hotspot**'ta bırakın. Hedef seçmek için (CQ, yankı, bilgi, bağlan,
ayrıl, VIS ON, VIS OFF) D-STAR kanalında **#** tuşuna basın, yeşil tuşla onaylayın ve PTT'ye bir kez basın.

</details>

### Güvenlik

- Hobi amaçlı bir sürümdür: risk sizde, kodplug yedeğinizi alın.
- **Programlama kablosu takılıyken asla yayın yapmayın.** Tek istisna, bunun için yapılmış telefon bağlantısı: en düşük güç ve dış anten.
- Geri dönmek için yükleyicide eski bir sürümü seçin ya da resmi OpenGD77'yi yükleyin.

<details>
<summary><b>Sık sorulanlar</b></summary>

**Retevis RT3S'te çalışır mı?**
Evet, RT3S, TYT MD-UV380 ile aynı telsizdir: **5W** dosyasını seçin.

**OpenGD77 CPS ile yüklerken bilgisayar mavi ekran veriyor.**
Eski masaüstü yükleyici ST'nin STTub30 çekirdek sürücüsünü kullanır; USB bağlantısı bir an
koptuğunda Windows'u çökertebilir. Web yükleyiciyi WinUSB sürücüsüyle ve bilgisayarın
arkasındaki bir USB portuyla (çoklayıcı olmadan) kullanın.

**Yükleyici silme sırasında "state null" diye duruyor.**
USB bağlantısı koptu. Telsiz güvende: yükleme modu işlemcinin ROM'undadır, hiç silinmez.
Kabloyu başka bir porta takın (ya da başka kablo deneyin), yeniden yükleme moduna alıp yükleyin.

**Gönderme gücünü nasıl değiştiririm?**
Kanal ya da VFO ekranında SK2 basılıyken Yukarı/Aşağı'ya basın ya da ana menü > Telsiz >
Radyo Seç. içindeki Güç satırını kullanın. Kanal Ayrıntıları'nda kendi gücü olan kanal onu kullanmaya devam eder.

**Bütün ayarları nasıl sıfırlarım?**
Telsizi açarken SK2'yi basılı tutun. Varsayılan ayarlar geri gelir; kanallar, zonlar ve kişiler silinmez.

**DMR'da ses yok.**
AMBE codec eksik. Web yükleyiciyle yükleyin; codec'i kendisi ekler.

</details>



### Destek

Yazılım ve programlar ücretsiz, öyle de kalacak. En büyük destek **[⭐ bir yıldız](https://github.com/TA8BMO/OpenGD77-TA8BMO)**: hedef 1.000. Projeyi kulübünüzle, röle grubunuzla ya da sosyal medyada paylaşabilir, isterseniz [☕ bir kahve ısmarlayabilirsiniz](https://buymeacoffee.com/ta8bmo). Bağış bir hediyedir; karşılığında lisans, destek ya da garanti verilmez.

Hata ve öneriler için [issue açın](https://github.com/TA8BMO/OpenGD77-TA8BMO/issues): modelinizi, yazılım sürümünü ve modu yazın.

73 de TA8BMO

---

# Español

Firmware gratuito basado en OpenGD77 para TYT MD-UV380 / MD-UV390, Retevis RT3S y Baofeng DM-1701 / Retevis RT84, con menús en español. **DMR, FM, P25, YSF, NXDN, M17, D-STAR.**

- **Tu radio en el teléfono:** [TA8BMO.exe](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO.exe) · [Android APK](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO-Link.apk). Conecta la radio al PC, escanea el código QR y escucha, mira la pantalla y habla desde el móvil. Sin cuenta ni abrir puertos.
- **[Cargar el firmware desde el navegador](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** (Chrome / Edge). Enciende la radio con **PTT + la tecla lateral justo encima**, elige versión, modelo e idioma. El RT3S usa el archivo 5W. No cargues el archivo de un modelo en otro.

No se ha tocado la potencia ni la calibración; aun así, úsalo bajo tu responsabilidad. Para transmitir desde el teléfono usa una antena exterior y potencia baja. Licencia OpenGD77: **prohibido el uso comercial**. ⭐ Si te resulta útil, dale una estrella: vamos a por las 1.000.

# Русский

Бесплатная прошивка на основе OpenGD77 для TYT MD-UV380 / MD-UV390, Retevis RT3S и Baofeng DM-1701 / Retevis RT84, меню на русском. **DMR, FM, P25, YSF, NXDN, M17, D-STAR.**

- **Рация в телефоне:** [TA8BMO.exe](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO.exe) · [Android APK](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO-Link.apk). Подключите рацию к компьютеру, отсканируйте QR-код и слушайте, смотрите экран и говорите с телефона. Без учётной записи и настройки роутера.
- **[Прошить из браузера](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** (Chrome / Edge). Включите рацию, удерживая **PTT + боковую кнопку над ней**, выберите версию, модель и язык. Для RT3S выберите файл 5W. Не загружайте файл одной модели в другую.

Мощность и калибровка не изменены; используйте на свой риск. Для передачи с телефона нужны наружная антенна и малая мощность. Лицензия OpenGD77: **коммерческое использование запрещено**. ⭐ Если прошивка полезна, поставьте звезду: наша цель 1000.

# Deutsch

Kostenlose Firmware auf Basis von OpenGD77 für TYT MD-UV380 / MD-UV390, Retevis RT3S und Baofeng DM-1701 / Retevis RT84, mit deutschen Menüs. **DMR, FM, P25, YSF, NXDN, M17, D-STAR.**

- **Dein Funkgerät auf dem Handy:** [TA8BMO.exe](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO.exe) · [Android APK](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO-Link.apk). Gerät an den PC stecken, QR-Code scannen, dann vom Handy aus hören, das Display sehen und sprechen. Ohne Konto und ohne Portfreigabe.
- **[Im Browser flashen](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** (Chrome / Edge). Beim Einschalten **PTT + die Seitentaste direkt darüber** halten, dann Version, Modell und Sprache wählen. Das RT3S nimmt die 5W-Datei. Nie die Datei eines Modells in ein anderes laden.

Leistung und Kalibrierung sind unverändert; Nutzung auf eigenes Risiko. Zum Senden vom Handy eine Außenantenne und kleine Leistung verwenden. OpenGD77-Lizenz: **keine kommerzielle Nutzung**. ⭐ Wenn es dir hilft, gib uns einen Stern: Ziel sind 1.000.

# Français

Firmware gratuit basé sur OpenGD77 pour TYT MD-UV380 / MD-UV390, Retevis RT3S et Baofeng DM-1701 / Retevis RT84, avec menus en français. **DMR, FM, P25, YSF, NXDN, M17, D-STAR.**

- **Votre radio sur le téléphone :** [TA8BMO.exe](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO.exe) · [Android APK](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO-Link.apk). Branchez la radio au PC, scannez le code QR, puis écoutez, voyez l’écran et parlez depuis le téléphone. Sans compte ni ouverture de port.
- **[Flasher depuis le navigateur](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** (Chrome / Edge). Allumez la radio en tenant **PTT + la touche latérale juste au-dessus**, puis choisissez version, modèle et langue. Le RT3S utilise le fichier 5W. Ne chargez jamais le fichier d’un modèle sur un autre.

La puissance et la calibration ne sont pas modifiées ; utilisation à vos risques. Pour émettre depuis le téléphone, antenne extérieure et faible puissance. Licence OpenGD77 : **usage commercial interdit**. ⭐ Si le projet vous est utile, mettez une étoile : objectif 1 000.

# Português

Firmware gratuito baseado no OpenGD77 para TYT MD-UV380 / MD-UV390, Retevis RT3S e Baofeng DM-1701 / Retevis RT84, com menus em português. **DMR, FM, P25, YSF, NXDN, M17, D-STAR.**

- **O seu rádio no telemóvel:** [TA8BMO.exe](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO.exe) · [Android APK](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO-Link.apk). Ligue o rádio ao PC, leia o código QR e ouça, veja o ecrã e fale a partir do telemóvel. Sem conta e sem abrir portas.
- **[Gravar a partir do navegador](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** (Chrome / Edge). Ligue o rádio com **PTT + a tecla lateral logo acima**, depois escolha versão, modelo e idioma. O RT3S usa o ficheiro 5W. Nunca grave o ficheiro de um modelo noutro.

A potência e a calibração não foram alteradas; use por sua conta e risco. Para transmitir do telemóvel, use antena exterior e baixa potência. Licença OpenGD77: **uso comercial proibido**. ⭐ Se for útil, deixe uma estrela: a meta são 1.000.

# Polski

Darmowy firmware oparty na OpenGD77 dla TYT MD-UV380 / MD-UV390, Retevis RT3S oraz Baofeng DM-1701 / Retevis RT84, z menu po polsku. **DMR, FM, P25, YSF, NXDN, M17, D-STAR.**

- **Twoje radio w telefonie:** [TA8BMO.exe](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO.exe) · [Android APK](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO-Link.apk). Podłącz radio do komputera, zeskanuj kod QR i słuchaj, patrz na ekran i mów z telefonu. Bez konta i bez otwierania portów.
- **[Wgraj z przeglądarki](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** (Chrome / Edge). Włącz radio, trzymając **PTT + boczny przycisk tuż nad nim**, potem wybierz wersję, model i język. RT3S używa pliku 5W. Nie wgrywaj pliku jednego modelu do innego.

Moc i kalibracja nie zostały zmienione; używasz na własne ryzyko. Do nadawania z telefonu użyj anteny zewnętrznej i małej mocy. Licencja OpenGD77: **zakaz użytku komercyjnego**. ⭐ Jeśli projekt jest przydatny, daj gwiazdkę: cel to 1000.

# Italiano

Firmware gratuito basato su OpenGD77 per TYT MD-UV380 / MD-UV390, Retevis RT3S e Baofeng DM-1701 / Retevis RT84, con menu in italiano. **DMR, FM, P25, YSF, NXDN, M17, D-STAR.**

- **La tua radio sul telefono:** [TA8BMO.exe](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO.exe) · [Android APK](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest/download/TA8BMO-Link.apk). Collega la radio al PC, inquadra il codice QR e ascolta, guarda lo schermo e parla dal telefono. Senza account e senza aprire porte.
- **[Carica dal browser](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** (Chrome / Edge). Accendi la radio tenendo **PTT + il tasto laterale appena sopra**, poi scegli versione, modello e lingua. L’RT3S usa il file 5W. Non caricare il file di un modello su un altro.

Potenza e calibrazione non sono state toccate; lo usi a tuo rischio. Per trasmettere dal telefono usa un’antenna esterna e bassa potenza. Licenza OpenGD77: **vietato l’uso commerciale**. ⭐ Se ti è utile, lascia una stella: puntiamo a 1.000.
