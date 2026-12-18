# TA8BMO All Mode — OpenGD77 firmware for the TYT MD-UV390 / MD-UV380

**DMR, FM, P25, YSF, NXDN, M17 and D-STAR on one radio.** Based on OpenGD77.
Flash it from your browser, pick the menu language, edit the codeplug on the web,
and use your radio from your phone.

[![Latest release](https://img.shields.io/github/v/release/TA8BMO/OpenGD77-TA8BMO?label=release)](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/TA8BMO/OpenGD77-TA8BMO/total)](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases)
[![Stars](https://img.shields.io/github/stars/TA8BMO/OpenGD77-TA8BMO?style=flat)](https://github.com/TA8BMO/OpenGD77-TA8BMO/stargazers)

**[⚡ Flash from the browser](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** ·
**[🛠 Web CPS](https://ta8bmo.github.io/OpenGD77-TA8BMO/cps.html)** ·
**[📱 Phone app](https://ta8bmo.github.io/OpenGD77-TA8BMO/telefon.html)** ·
**[📦 Releases](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest)**

*Türkçe aşağıda · Español, Русский, Deutsch: short summaries at the end. Menus also in French and Portuguese.*

> ⭐ If this firmware is useful to you, please give the repository a star. It helps
> other hams find it.

<table>
<tr>
<td align="center"><img src="flasher/img/ab_vfo.png" width="320"><br>A/B: two frequencies at once</td>
<td align="center"><img src="flasher/img/menu_keypad.png" width="320"><br>Main menu: Keypad</td>
</tr>
<tr>
<td align="center"><img src="flasher/img/menu_dial.png" width="320"><br>Main menu: Dial</td>
<td align="center"><img src="flasher/img/menu_scale.png" width="320"><br>Main menu: Scale</td>
</tr>
<tr>
<td align="center" colspan="2"><img src="flasher/img/settings.png" width="320"><br>Display options: pick the menu look</td>
</tr>
</table>

## Modes

| Mode | Receive | Transmit | Notes |
| --- | :---: | :---: | --- |
| DMR | ✅ | ✅ | Tier II, as in OpenGD77 |
| FM | ✅ | ✅ | 5-Tone, DTMF, CTCSS/DCS |
| P25 | ✅ | ✅ | Phase 1 (FDMA). Trunk listening is experimental |
| YSF (C4FM) | ✅ | ✅ | DGID. Receives DN and VW, transmits DN |
| NXDN | ✅ | ✅ | Talkgroup and RAN |
| M17 | ✅ | ✅ | Codec2 voice |
| D-STAR | ✅ | ✅ | Reflector and module |

Each channel keeps its own mode and settings. Set the mode on the radio
(Channel Details) or in the Web CPS.

## Baofeng DM-1701 (test version)

> **TEST version, errors are possible.** I do not own a DM-1701. The build starts and shows its screens in my simulator, but nothing has been tried on a real DM-1701: receiving, transmitting and the digital modes may be faulty. Back up your original firmware and your codeplug.

A build of TA8BMO All Mode for the Baofeng DM-1701 (RT84) is available as a [pre-release](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/tag/v2.0.3-dm1701-test). It is based on v2.0.3 (the v2.0.4 fixes are not in it) and has a Turkish menu only. Flash it with the [web loader](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html): **Choose my own file…**, pick the downloaded file, choose the model **Baofeng DM-1701**. The loader-mode keys shown on the page are the MD-UV390's; check your DM-1701's manual. Please report what works and what does not in an [issue](https://github.com/TA8BMO/OpenGD77-TA8BMO/issues).

## What's new in v2.0.4

A fix release, made from your reports. Tested in my simulator, not on the air yet: please tell me how it works for you.

- **D-STAR transmit audio:** hissing sounds such as "s" and "sh" went out much too loud, heard as loud, harsh
  crackle on other radios
- **A/B with DMR and a hotspot:** less of the beginning of a call is lost. After a long idle carrier a few seconds
  can still be missed
- **Receive from 360 MHz:** 360-380 MHz is **receive only**. The radio does not transmit there, whatever the settings
- **NXDN Frk:** a negative value no longer changes the menu look. If you had set it below -8 or above 15, please
  check the value after updating
- **More free space** in the radio for future features

## What's new in v2.0.3

A fix release, made from your reports. Tested in my simulator, not on the air yet: please tell me how it works for you.

- **D-STAR audio:** the receiver now fits the signal a repeater or hotspot sends (BT 0.35), which it often
  could not follow before
- **Zone and VFO scan:** a fault could stop the scan resuming on a timer after a call
- **YSF (C4FM):** receives voice in **VW** (full rate) too. Transmit stays DN. Your callsign is now sent the way
  Yaesu radios expect it in DN
- **DMR finder:** shows calls on both timeslots and one after another, without waiting up to 10 seconds between
  them, and shows private calls too
- **A/B with DMR:** less of the beginning of a call is lost when the radio changes sides
- **D-STAR targets VIS ON and VIS OFF:** whether the repeater network's lists show your callsign
- **Digital Modes menu:** each mode's items are together
- **Filters:** switching the radio off on the DMR finder or Near Signal screen no longer leaves the DMR filters off
- **Web CPS:** select and delete many channels, contacts, TG lists or zones at once, with undo; find invalid
  frequencies and DMR IDs with one click; set the D-STAR repeater callsign

## What's new in v2.0.2

A fix release, made from your reports. Thank you!

- **M17:** the receiver needs about 40% less of the processor, and a lost voice frame fades out instead of
  leaving a hole. This should cure the choppy audio; not tried with a real M17 signal yet
- **D-STAR repeaters:** new setting **DST Rptr** (main menu > Radio > Digital Modes) for the repeater's callsign
- **Timeslot:** one set by hand with the * key no longer carries over to other channels
- **VFO:** VFO A and VFO B each keep their own mode
- **A/B with DMR:** calls are picked up sooner, so less of their beginning is lost
- **Power:** now also in main menu > Radio > Radio options. SK2 + Up/Down still works
- **Web CPS:** deleting the first zone no longer makes the codeplug read-only, and codeplugs with the old
  16-channel zones are converted and can be edited
- **Screen:** APRS and CTCSS no longer overlap; long texts shortened in every menu language

## Coming in v2.1

- **A/B with all modes:** P25, YSF, NXDN, M17 and D-STAR channels in A/B dual watch, next to FM and DMR
- **Automatic "ALL" mode:** hear any mode on one frequency, and transmit in the mode heard last
- **Colour editor in the Web CPS:** choose the screen colours on your computer
- **Optimisation:** less processor load and smoother operation

This is the plan, not a promise of a date. Ideas are welcome in the
[issues](https://github.com/TA8BMO/OpenGD77-TA8BMO/issues).

## What's new in v2.0.1

- **M17:** voice decoding needs far less processor time, and a decoder that falls behind can
  no longer lock up the radio. Not tried with a real M17 signal yet: reports are welcome
- **Voice prompts:** menu names without a recording are silent instead of playing a wrong sound
- **Safe Pwr-On:** the radio now shows "Hold SK1 at start" before it switches off again

## What's new in v2.0

- **All Mode:** P25, YSF, NXDN, M17 and D-STAR next to DMR and FM, set per channel
- **A/B dual watch:** two channels or frequencies at once, both on screen. The last
  station heard stays on screen; DMR shows the timeslot and colour code
- **New look:** three main menu designs (Keypad, Dial, Scale), new channel and VFO screens
- **Band scope** and **Near Signal** (finds the strongest transmission nearby)
- **Link:** with the radio on a PC, listen, see its screen and talk from your phone
- **One menu language per file:** Turkish, English, Spanish, Russian, German, French or Portuguese (Brazil),
  picked in the web loader. Changing the language keeps your channels
- **APRS:** a separate TX frequency for beacons (for example 144.390), also from DMR channels
- **Fixes:**
  - FM repeaters that opened but got no audio after PTT (the 5-Tone decoder cut the microphone)
  - DMR on the non-selected A/B side shown as an empty signal
  - GPS that could stop finding a fix until power-off

Everything from v1.2 is still there: 5-Tone ANI and selective call, DTMF, Morse,
APRS receive and messages, RX recorder, fox hunt, repeater tone test, the built-in manual.

## Flashing

Open **[the web loader](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** in
Chrome or Edge on a computer. You only need the programming cable. The MD-9600
donor that DMR voice needs is already included.

1. **Update mode:** radio off, cable in, then hold **PTT and the top side key**
   while turning it on. The screen stays blank.
2. **Pick** the version, your model (**Plus 10W** or **5W**) and the menu language.
3. Press **Connect radio**, choose the radio, then **Flash firmware**. When it says
   done, unplug the cable and power-cycle the radio.

**Windows, once per computer:** the browser reaches the radio through the WinUSB
driver. With the radio in update mode, download `TA8BMO_Driver_Setup.cmd` from the
loader page, double-click it, answer "Yes" and choose **1**. It changes only the
radio in update mode (USB 0483:DF11). Option **2** in the same tool brings back the
old driver. Linux and macOS need nothing.

> **Use the right file.** The Plus 10W file is only for the MD-UV390 Plus 10W.
> The 5W file is for the ordinary MD-UV390 and MD-UV380. Never flash one model's
> file on the other.

The `.bin` files are also on the
[Releases](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest) page.

## Web CPS

**[ta8bmo.github.io/OpenGD77-TA8BMO/cps.html](https://ta8bmo.github.io/OpenGD77-TA8BMO/cps.html)**:
read and write the codeplug in the browser, edit channels, zones and contacts,
import contacts from RadioID, use CSV. Tick the boxes in a list to delete many records at once. It downloads a backup before every write
and never touches the calibration. In **Radio settings** you choose how each VFO
starts: where it was left at power-off, or always on a frequency you set.

## D-STAR through a repeater

1. Main menu > Radio > Digital Modes > **DST Rptr**: choose **Ch. name**, then give the channel the repeater's
   callsign as its name (for example `BI4SVJ`), or type the callsign there. The Web CPS has the same setting
   under **Radio settings**.
2. Set **DST Module** to the repeater's module (A, B, C...).
3. The channel needs the repeater's shift: RX and TX frequencies that differ.

For your own hotspot leave **DST Rptr** on **Hotspot**. To pick a target (CQ, echo, info, link, unlink, VIS ON, VIS OFF)
press **#** on a D-STAR channel, then confirm with the green key and press PTT once.

## Phone app (TA8BMO Link)

Leave the radio connected to a PC at home and use it from your phone: listen, see
its screen, and talk.

- **Android:** `TA8BMO-Link.apk` from Releases (not on the Play Store). The volume key is the PTT.
- **iPhone:** open the address in Safari and choose **Add to Home Screen**.
- **From away:** over [Tailscale](https://tailscale.com), with no port forwarding.

> **Use an outdoor (roof) antenna with Link.** You transmit with the USB cable plugged in;
> with the antenna near the PC, RF drops the USB connection while transmitting.

The step-by-step setup, including Tailscale, is on the
**[phone page](https://ta8bmo.github.io/OpenGD77-TA8BMO/telefon.html)**.

## Known limitations

- I develop on the 10W radio. The 5W file is built from the same code, and users report that it works on the 5W.
- A/B dual watch works with FM and DMR. The other digital modes in A/B are planned for v2.1.
- P25 Phase 2 (TDMA) is not supported. Encrypted calls are not played in any mode.
- P25 trunk listening has only been tested against a simulated system.
- The official OpenGD77 CPS and older firmware do not know the new channel modes:
  All Mode channels show up there as DMR. Writing a codeplug from the official CPS
  also resets the 5-Tone ANI settings. Use the Web CPS for these.

## Safety

- TX power, calibration, the PA and the RF tables are untouched. Even so, this is a
  hobby build: use it at your own risk and keep a backup of your codeplug.
- Never transmit with the programming cable connected. The one exception is Link, which is
  made for it: lowest power and an outdoor antenna, as described above.
- To go back, pick **Classic v1.2** in the loader, or flash the official OpenGD77.

## FAQ

**The OpenGD77 CPS firmware loader crashes Windows (blue screen).**
The old desktop loader uses ST's STTub30 kernel driver, which can crash Windows when
the USB connection drops for a moment. Use the web loader with the WinUSB driver,
and a USB port on the back of the PC without a hub.

**The loader stops with "state null" during erase.**
The USB connection dropped. The radio is safe: update mode is in the processor's
ROM and is never erased. Move the cable to another port (or try another cable),
enter update mode again and flash again.

**How do I change the transmit power?**
Hold SK2 and press Up or Down on the channel or VFO screen, or go to main menu > Radio > Radio options > Power
(from v2.0.2). A channel with its own power in Channel Details keeps that one.

**DMR has no voice.**
The AMBE codec is missing. Flash with the web loader, which adds it for you.

## Credits

Based on [OpenGD77](https://www.opengd77.com), originally conceived by Kai DG4KLU
and developed by Roger VK3KYY with Daniel F1RMB, Alex DL4LEX, Colin G4EML and many
others. My starting point was [jamarju's fork](https://github.com/jamarju/opengd77).

Third-party components (mbelib, codec2, KISS FFT and others) are listed with their
licences in [THIRD_PARTY_LICENSES.txt](flasher/THIRD_PARTY_LICENSES.txt), which also
comes with every release. The codec2 source as used here is in the release
(`TA8BMO_AllMode_codec2_source.zip`).

Some voice coding methods (IMBE/AMBE) may be covered by patents in some
countries. Check what applies where you live.

## License

The OpenGD77 license applies: see [license.txt](opengd77/license.txt).
**Commercial use is not allowed.** If you pass on a binary, pass on the license
texts with it. The `opengd77` folder in this repository holds the source of v1.2. The source
of v2.0 and later is not published at the moment.

## Support

The firmware is free and will stay free. If it helps you, you can
[☕ buy me a coffee](https://buymeacoffee.com/ta8bmo). A donation is a gift and
comes with no licence, support or warranty. A star on GitHub helps too.

Bugs and ideas: [open an issue](https://github.com/TA8BMO/OpenGD77-TA8BMO/issues).
Please write your model (10W/5W), the firmware version and the mode.

73 de TA8BMO

---

# Türkçe

**TA8BMO All Mode**, TYT MD-UV390 / MD-UV380 için OpenGD77 tabanlı bir yazılım.
**DMR, FM, P25, YSF, NXDN, M17 ve D-STAR tek telsizde.** Tarayıcıdan yüklenir,
menü dili yüklerken seçilir, kodplug web'den düzenlenir, telsiz telefondan kullanılır.

**[⚡ Tarayıcıdan yükle](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** ·
**[🛠 Web CPS](https://ta8bmo.github.io/OpenGD77-TA8BMO/cps.html)** ·
**[📱 Telefon uygulaması](https://ta8bmo.github.io/OpenGD77-TA8BMO/telefon.html)** ·
**[📦 Sürümler](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest)**

> ⭐ Yazılım işinize yaradıysa depoya yıldız verin. Başka amatörlerin bulmasına yardımcı olur.

### Modlar

| Mod | Alma | Gönderme | Not |
| --- | :---: | :---: | --- |
| DMR | ✅ | ✅ | OpenGD77'deki gibi Tier II |
| FM | ✅ | ✅ | 5-Ton, DTMF, CTCSS/DCS |
| P25 | ✅ | ✅ | Phase 1 (FDMA). Trunk dinleme deneysel |
| YSF (C4FM) | ✅ | ✅ | DGID. DN ve VW alır, DN gönderir |
| NXDN | ✅ | ✅ | TG ve RAN |
| M17 | ✅ | ✅ | Codec2 ses |
| D-STAR | ✅ | ✅ | Yansıtıcı ve modül |

Her kanal kendi modunu ve ayarlarını saklar. Mod telsizde (Kanal Ayrıntıları) ya da
Web CPS'te seçilir.

### Baofeng DM-1701 (test sürümü)

> **TEST sürümüdür, hatalar olabilir.** Elimde DM-1701 yok. Yazılım simülatörde açılıyor ve ekranları görünüyor, ama gerçek bir DM-1701'de hiçbir şey denenmedi: alma, gönderme ve dijital modlar hatalı olabilir. Orijinal yazılımınızı ve kodplug'ınızı yedekleyin.

TA8BMO All Mode'un Baofeng DM-1701 (RT84) için bir derlemesi [ön sürüm](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/tag/v2.0.3-dm1701-test) olarak yayında. v2.0.3 tabanlıdır (v2.0.4 düzeltmeleri içinde yok) ve yalnızca Türkçe menüsü vardır. [Web yükleyici](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html) ile yüklenir: **Kendi dosyamı seç…**, indirdiğiniz dosyayı seçin, modeli **Baofeng DM-1701** yapın. Sayfadaki yükleme modu tuşları MD-UV390 içindir; DM-1701'in kılavuzuna bakın. Ne çalışıyor ne çalışmıyor, bir [kayıt açarak](https://github.com/TA8BMO/OpenGD77-TA8BMO/issues) bildirin.

### v2.0.4'te yeni

Bildirimlerinizle hazırlanan bir düzeltme sürümü. Simülatörümde denendi, yayında henüz denenmedi: sizde nasıl
çalıştığını yazın.

- **D-STAR gönderme sesi:** "s", "ş" gibi hışırtılı sesler çok yüksek gidiyordu; karşı telsizlerde güçlü, kaba bir
  cızırtı olarak duyuluyordu
- **A/B, DMR ve hotspot:** çağrının başı daha az kayboluyor. Taşıyıcı uzun süre boş kaldıktan sonra yine birkaç
  saniye kaçabilir
- **360 MHz'den dinleme:** 360-380 MHz **yalnızca dinleme** içindir. Telsiz bu aralıkta hiçbir ayarla gönderme yapmaz
- **NXDN Frk:** eksi değer artık menü görünümünü değiştirmiyor. -8'den küçük ya da 15'ten büyük bir değer
  kullanıyorsanız güncellemeden sonra kontrol edin
- Yeni özellikler için telsizde **daha fazla boş yer**

### v2.0.3'te yeni

Bildirimlerinizle hazırlanan bir düzeltme sürümü. Simülatörümde denendi, yayında henüz denenmedi: sizde nasıl
çalıştığını yazın.

- **D-STAR sesi:** alıcı artık rölelerin ve hotspot'ların gönderdiği sinyale (BT 0.35) uyuyor; önceden bunu çoğu
  zaman izleyemiyordu
- **Bölge ve VFO taraması:** bir hata, çağrıdan sonra taramanın süre dolunca sürmesini engelleyebiliyordu
- **YSF (C4FM):** **VW** (tam hız) ses de alınıyor. Gönderme DN olarak kalıyor. DN'de çağrı adınız artık Yaesu
  telsizlerin beklediği biçimde gidiyor
- **DMR bulucu:** iki zaman dilimindeki çağrıları arka arkaya gösteriyor, aralarında 10 saniyeye kadar beklemiyor;
  özel çağrıları da gösteriyor
- **A/B ve DMR:** taraf değişirken çağrının başı daha az kayboluyor
- **D-STAR hedefleri VIS ON ve VIS OFF:** röle ağının listelerinde çağrı adınız görünsün ya da gizlensin
- **Dijital Modlar menüsü:** her modun satırları bir arada
- **Süzgeçler:** telsizi DMR bulucu ya da Yakın Sinyal ekranındayken kapatmak artık DMR süzgeçlerini kapalı bırakmıyor
- **Web CPS:** birçok kanalı, kişiyi, TG listesini ya da bölgeyi birden seçip silme ve geri alma; geçersiz frekansları
  ve DMR ID'leri tek tıkla bulma; D-STAR röle çağrı adı ayarı

### v2.0.2'de yeni

Bildirimlerinizle hazırlanan bir düzeltme sürümü. Teşekkürler!

- **M17:** alıcı işlemciyi yaklaşık %40 daha az yoruyor; kaybolan bir ses parçası boşluk bırakmak yerine
  sönerek geçiyor. Kesik sesi düzeltmesi beklenir; gerçek M17 sinyaliyle henüz denenmedi
- **D-STAR röleleri:** rölenin çağrı işareti için yeni ayar: **DST Röle** (ana menü > Telsiz > Dijital Modlar)
- **Zaman dilimi:** * tuşuyla elle seçilen zaman dilimi artık başka kanallara taşınmıyor
- **VFO:** VFO A ve VFO B kendi modunu ayrı ayrı saklıyor
- **A/B ve DMR:** çağrılar daha erken yakalanıyor, başı daha az kesiliyor
- **Güç:** artık ana menü > Telsiz > Radyo Seç. içinde de var. SK2 + Yukarı/Aşağı yine çalışır
- **Web CPS:** ilk bölge silinince kodplug artık salt okunur olmuyor; eski 16 kanallı bölgeler yeni biçime
  çevrilip düzenlenebiliyor
- **Ekran:** APRS ve CTCSS yazıları üst üste binmiyor; uzun metinler bütün dillerde kısaltıldı

### v2.1'de gelecekler

- **A/B'de bütün modlar:** FM ve DMR'ın yanında P25, YSF, NXDN, M17 ve D-STAR kanalları
- **Otomatik "ALL" modu:** tek frekansta her modu duyma, son duyulan modda gönderme
- **Web CPS'te renk düzenleyici:** ekran renklerini bilgisayarda seçme
- **Optimizasyon:** daha az işlemci yükü, daha akıcı çalışma

Bu bir plandır, tarih sözü değildir.

### v2.0.1'de yeni

- **M17:** ses çözme işlemciyi çok daha az yoruyor, geride kalan çözücü artık telsizi
  kilitleyemiyor. Gerçek M17 sinyaliyle henüz denenmedi: geri bildirim bekliyorum
- **Sesli okuma:** ses kaydı olmayan menü adları yanlış ses çalmak yerine sessiz geçiyor
- **Güvenli açılış (Safe Pwr-On):** telsiz kapanmadan önce "SK1 basılı açın" yazıyor

### v2.0'da yeni

- **All Mode:** DMR ve FM'in yanında P25, YSF, NXDN, M17 ve D-STAR, kanal başına
- **A/B çift dinleme:** iki kanal ya da frekans aynı anda, ikisi de ekranda. Son konuşan
  istasyon ekranda kalır; DMR'da zaman dilimi ve renk kodu görünür
- **Yeni görünüm:** üç ana menü tasarımı (Tuşlar, Kadran, Skala), yeni kanal ve VFO ekranları
- **Band scope** ve **Yakın Sinyal** (yakındaki en güçlü yayını bulur)
- **Link:** telsiz evdeki bilgisayara bağlıyken telefondan dinleme, ekranı görme ve konuşma
- **Dosya başına tek menü dili:** Türkçe, İngilizce, İspanyolca, Rusça, Almanca, Fransızca ya da Portekizce (Brezilya);
  web yükleyicide seçilir. Dil değiştirmek kanalları silmez
- **APRS:** beacon için ayrı gönderme frekansı (örneğin 144.390), DMR kanallarından da
- **Düzeltmeler:**
  - Röle açılıyor ama PTT'den sonra ses gitmiyordu (5-Ton çözücü mikrofonu kapatıyordu)
  - A/B'de seçili olmayan taraftaki DMR "boş sinyal" görünüyordu
  - GPS, telsiz kapatılıp açılana kadar konum bulamayabiliyordu

v1.2'deki her şey duruyor: 5-Ton ANI ve seçmeli çağrı, DTMF, Mors, APRS alma ve
mesaj, dinleme kaydı, tilki avı, röle ton testi, telsiz içi kılavuz.

### Yükleme

Bilgisayarda Chrome ya da Edge ile **[web yükleyiciyi](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)**
açın. Yalnızca programlama kablosu gerekir. DMR ses için gereken MD-9600 dosyası sayfada hazır.

1. **Yükleme modu:** telsiz kapalıyken kabloyu takın, **PTT ile üst yan tuşa** basılı
   tutarak açın. Ekran boş kalır.
2. Sürümü, modelinizi (**Plus 10W** ya da **5W**) ve menü dilini **seçin**.
3. **Telsizi bağla**'ya basıp telsizi seçin, sonra **Firmware'i yükle**. "Tamamlandı"
   yazınca kabloyu çıkarıp telsizi kapatıp açın.

**Windows'ta bilgisayar başına bir kez:** tarayıcı telsize WinUSB sürücüsüyle ulaşır.
Telsiz yükleme modundayken sayfadan `TA8BMO_Driver_Setup.cmd` dosyasını indirin, çift
tıklayın, "Evet" deyin ve **1**'i seçin. Yalnızca yükleme modundaki telsize (USB 0483:DF11)
dokunur. Aynı araçta **2** eski sürücüyü geri getirir. Linux ve macOS'ta gerekmez.

> **Doğru dosyayı seçin.** Plus 10W dosyası yalnızca MD-UV390 Plus 10W içindir. 5W
> dosyası normal MD-UV390 ve MD-UV380 içindir. Bir modelin dosyasını diğerine yüklemeyin.

### Web CPS

**[ta8bmo.github.io/OpenGD77-TA8BMO/cps.html](https://ta8bmo.github.io/OpenGD77-TA8BMO/cps.html)**:
kodplug tarayıcıda okunur ve yazılır; kanallar, zonlar ve kişiler düzenlenir, kişiler
RadioID'den alınır, CSV desteklenir. Listedeki kutuları işaretleyip birçok kaydı birden silebilirsiniz. Her yazmadan önce yedek indirir, kalibrasyona dokunmaz.
**Telsiz ayarları** sekmesinde her VFO'nun nasıl açılacağı seçilir: kapandığı frekansta ya da
her açılışta sizin yazdığınız frekansta.

### D-STAR rölesi kullanma

1. Ana menü > Telsiz > Dijital Modlar > **DST Röle**: **Kanal adı** seçip kanala rölenin çağrı adını verin (örneğin
   `BI4SVJ`) ya da çağrı adını orada yazın. Aynı ayar Web CPS'te **Telsiz ayarları** sekmesindedir.
2. **DST Modül**'ü rölenin modülü yapın (A, B, C...).
3. Kanalda rölenin kayması olmalı: RX ve TX frekansları farklı.

Kendi hotspot'unuz için **DST Röle** ayarını **Hotspot**'ta bırakın. Hedef seçmek için (CQ, yankı, bilgi, bağlan,
ayrıl, VIS ON, VIS OFF) D-STAR kanalında **#** tuşuna basın, yeşil tuşla onaylayın ve PTT'ye bir kez basın.

### Telefon uygulaması (TA8BMO Link)

Telsizi evdeki bilgisayara bağlı bırakın; telefondan dinleyin, ekranını görün ve konuşun.

- **Android:** Sürümler sayfasından `TA8BMO-Link.apk` (Play Store'da değil). Ses tuşu PTT'dir.
- **iPhone:** adresi Safari'de açıp **Ana Ekrana Ekle**'yi seçin.
- **Dışarıdan:** [Tailscale](https://tailscale.com) ile, modemde port açmadan.

> **Link'i çatıdaki bir dış antenle kullanın.** Yayın USB kablosu takılıyken yapılır; anten
> bilgisayara yakınsa RF, yayın sırasında USB bağlantısını koparır.

Tailscale dahil adım adım kurulum **[telefon sayfasında](https://ta8bmo.github.io/OpenGD77-TA8BMO/telefon.html)**.

### Bilinen sınırlamalar

- Geliştirmeyi 10W telsizde yapıyorum. 5W dosyası aynı koddan derleniyor; kullanıcılar 5W telsizde çalıştığını bildirdi.
- A/B çift dinleme FM ve DMR ile çalışır. Diğer dijital modlar A/B'ye v2.1'de gelecek.
- P25 Phase 2 (TDMA) yok. Şifreli çağrılar hiçbir modda çalınmaz.
- P25 trunk dinleme yalnızca sanal bir sistemle denendi.
- Resmi OpenGD77 CPS ve eski firmware yeni kanal modlarını bilmez: All Mode kanalları
  orada DMR görünür. Resmi CPS ile kodplug yazmak 5-Ton ANI ayarlarını da sıfırlar.
  Bunlar için Web CPS'i kullanın.

### Güvenlik

- TX gücüne, kalibrasyona, PA'ya ve RF tablolarına dokunulmadı. Yine de hobi amaçlı bir
  sürüm: risk sizde, kodplug yedeğinizi alın.
- Programlama kablosu takılıyken asla yayın yapmayın. Tek istisna, bunun için yapılmış Link:
  en düşük güç ve yukarıda anlatılan dış anten ile.
- Geri dönmek için yükleyicide **Klasik v1.2**'yi seçin ya da resmi OpenGD77'yi yükleyin.

### Sık sorulanlar

**OpenGD77 CPS ile yüklerken bilgisayar mavi ekran veriyor.**
Eski masaüstü yükleyici ST'nin STTub30 çekirdek sürücüsünü kullanır; USB bağlantısı bir an
koptuğunda Windows'u çökertebilir. Web yükleyiciyi WinUSB sürücüsüyle ve bilgisayarın
arkasındaki bir USB portuyla (çoklayıcı olmadan) kullanın.

**Yükleyici silme sırasında "state null" diye duruyor.**
USB bağlantısı koptu. Telsiz güvende: yükleme modu işlemcinin ROM'undadır, hiç silinmez.
Kabloyu başka bir porta takın (ya da başka kablo deneyin), yeniden yükleme moduna alıp yükleyin.

**Gönderme gücünü nasıl değiştiririm?**
Kanal ya da VFO ekranında SK2 basılıyken Yukarı/Aşağı'ya basın ya da (v2.0.2'den itibaren) ana menü > Telsiz >
Radyo Seç. içindeki Güç satırını kullanın. Kanal Ayrıntıları'nda kendi gücü olan kanal onu kullanmaya devam eder.

**DMR'da ses yok.**
AMBE codec eksik. Web yükleyiciyle yükleyin; codec'i kendisi ekler.

### Teşekkürler ve lisans

[OpenGD77](https://www.opengd77.com) tabanlıdır: Kai DG4KLU'nun fikri; Roger VK3KYY,
Daniel F1RMB, Alex DL4LEX, Colin G4EML ve birçok kişinin emeği. Başlangıç noktam
[jamarju'nun çatalı](https://github.com/jamarju/opengd77). Üçüncü taraf bileşenler ve
lisansları [THIRD_PARTY_LICENSES.txt](flasher/THIRD_PARTY_LICENSES.txt) dosyasında.
OpenGD77 lisansı geçerlidir. **Ticari kullanım yasaktır.**

### Destek

Yazılım ücretsiz ve ücretsiz kalacak. İşinize yaradıysa
[☕ bir kahve ısmarlayabilirsiniz](https://buymeacoffee.com/ta8bmo). Bağış bir hediyedir;
karşılığında lisans, destek ya da garanti verilmez. GitHub'da yıldız vermek de destektir.

Hata ve öneriler için [issue açın](https://github.com/TA8BMO/OpenGD77-TA8BMO/issues):
modelinizi (10W/5W), firmware sürümünü ve modu yazın.

73 de TA8BMO

---

# Español

Firmware basado en OpenGD77 para el TYT MD-UV390 / MD-UV380: **DMR, FM, P25, YSF, NXDN,
M17 y D-STAR**, doble escucha A/B y menús en español. Se carga desde el navegador con el
**[cargador web](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** (Chrome o Edge):
modo de carga con **PTT + tecla lateral superior** al encender; luego elige versión, modelo
(Plus 10W o 5W) e idioma. No cargues el archivo de un modelo en el otro. No se ha tocado la
potencia ni la calibración; aun así, úsalo bajo tu responsabilidad y nunca transmitas con el
cable conectado. Licencia OpenGD77: **prohibido el uso comercial**.

# Русский

Прошивка на основе OpenGD77 для TYT MD-UV390 / MD-UV380: **DMR, FM, P25, YSF, NXDN, M17
и D-STAR**, двойной приём A/B и меню на русском. Прошивается из браузера через
**[веб-загрузчик](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** (Chrome или Edge):
режим загрузки — **PTT + верхняя боковая кнопка** при включении, затем выберите версию,
модель (Plus 10W или 5W) и язык. Не загружайте файл одной модели в другую. Мощность и
калибровка не изменены; всё же используйте на свой риск и не передавайте с подключённым
кабелем. Лицензия OpenGD77: **коммерческое использование запрещено**.

# Deutsch

Firmware auf Basis von OpenGD77 für das TYT MD-UV390 / MD-UV380: **DMR, FM, P25, YSF, NXDN,
M17 und D-STAR**, A/B-Doppelempfang und Menüs auf Deutsch. Geflasht wird im Browser mit dem
**[Web-Loader](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** (Chrome oder Edge):
Lademodus mit **PTT + obere Seitentaste** beim Einschalten, dann Version, Modell (Plus 10W
oder 5W) und Sprache wählen. Nie die Datei des einen Modells ins andere laden. Leistung und
Kalibrierung sind unverändert; trotzdem auf eigenes Risiko, und nie mit angeschlossenem Kabel
senden. OpenGD77-Lizenz: **keine kommerzielle Nutzung**.
