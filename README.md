# TA8BMO All Mode: OpenGD77 firmware for TYT MD-UV380 / MD-UV390, Retevis RT3S and Baofeng DM-1701

**DMR, FM, P25, YSF (C4FM), NXDN, M17 and D-STAR on one handheld.** Free, based on OpenGD77.
Flash it from your browser in two minutes, choose one of nine menu languages, edit the codeplug
on the web, and use your radio from your phone.

[![Latest release](https://img.shields.io/github/v/release/TA8BMO/OpenGD77-TA8BMO?label=release)](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/TA8BMO/OpenGD77-TA8BMO/total)](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases)
[![Stars](https://img.shields.io/github/stars/TA8BMO/OpenGD77-TA8BMO?style=flat)](https://github.com/TA8BMO/OpenGD77-TA8BMO/stargazers)
![Modes](https://img.shields.io/badge/modes-DMR%20%7C%20FM%20%7C%20P25%20%7C%20YSF%20%7C%20NXDN%20%7C%20M17%20%7C%20D--STAR-blue)
![Languages](https://img.shields.io/badge/menu%20languages-9-green)

**[⚡ Flash from the browser](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** ·
**[🛠 Web CPS](https://ta8bmo.github.io/OpenGD77-TA8BMO/cps.html)** ·
**[📱 Phone app](https://ta8bmo.github.io/OpenGD77-TA8BMO/telefon.html)** ·
**[📦 Releases](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest)**

*[Türkçe](#türkçe) · [Español](#español) · [Русский](#русский) · [Deutsch](#deutsch) · [Polski](#polski) · [Italiano](#italiano)*

> ⭐ **If this firmware is useful to you, please star the repository.** It helps other hams find it,
> and the full source code will be published when the project reaches **100 stars**.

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

## Supported radios

| Radio | Also sold as | File to choose | Status |
| --- | --- | --- | --- |
| TYT MD-UV390 Plus 10W | | **Plus 10W** | ✅ main development radio |
| TYT MD-UV380 (5W) | Retevis RT3S | **5W** | ✅ users report it works |
| TYT MD-UV390 (5W, GPS) | Retevis RT3S GPS | **5W** | ✅ users report it works |
| Baofeng DM-1701 | Retevis RT84 | **DM-1701** | 🧪 in trial (beta), not yet tried on a real radio |

> **Use the right file.** Never flash one model's file on another model. The single-band
> TYT MD-380 / MD-390 are **not** supported (OpenGD77 does not support them either).

## Why use it

- **Seven modes on one radio:** DMR, FM, P25 Phase 1, YSF (C4FM), NXDN, M17 and D-STAR, set per channel.
- **A/B dual watch:** two channels or frequencies at once, both on screen.
- **No software to install:** flash from Chrome or Edge with the [web loader](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html); the DMR codec is added for you.
- **Web CPS:** read, edit and write the codeplug in the browser, import contacts from RadioID, CSV import/export.
- **Nine menu languages:** English, Turkish, Spanish, Russian, German, French, Portuguese, Polish and Italian.
- **APRS:** beacons (also from DMR channels, on their own TX frequency), receive, messages, silent mode.
- **Tools:** band scope, Near Signal finder, DMR monitor with colour-code scan, RX recorder, fox hunt, 5-Tone, DTMF, Morse.
- **Link:** leave the radio on a PC at home and listen, see its screen and talk from your phone.
- **Safe:** TX power, calibration, PA and RF tables are untouched.

## Modes

| Mode | Receive | Transmit | Notes |
| --- | :---: | :---: | --- |
| DMR | ✅ | ✅ | Tier II, as in OpenGD77. TG kept per channel |
| FM | ✅ | ✅ | 5-Tone, DTMF, CTCSS/DCS |
| P25 | ✅ | ✅ | Phase 1 (FDMA). Trunk listening is experimental |
| YSF (C4FM) | ✅ | ✅ | DGID. Receives DN and VW, transmits DN or VW |
| NXDN | ✅ | ✅ | Talkgroup and RAN |
| M17 | ✅ | ✅ | Codec2 voice |
| D-STAR | ✅ | ✅ | Reflector and module, repeater callsign |

Each channel keeps its own mode and settings. Set the mode on the radio
(Channel Details) or in the Web CPS.

## What's new in v2.0.6

- **Polish and Italian menus**: nine menu languages in total. Native speakers: corrections are welcome in an issue.
- **Baofeng DM-1701 / Retevis RT84, in trial**: a file in all nine languages, in the web loader's list.
- **Microphone gain per digital mode**: P25, YSF, NXDN, M17 and D-STAR each keep their own mic level, also after a power cycle.
- **Fixes**: no more Turkish text in the other languages (#31, #32), the D-STAR reflector stays on its channel (#31),
  two likely causes of the A/B DMR+FM problem (#33), the real version on the info page (#1), and a GPS warning
  in the Web CPS CSV import (#27).

Tested in my simulator, not yet on a real radio: please report how it works for you.

<details>
<summary><b>Earlier versions (v2.0 to v2.0.5)</b></summary>

### v2.0.5

- DMR talkgroup saved per channel; the `#` key changes the selected channel's TG
- APRS: no packet sound from the speaker when sending; optional silent APRS receive with a short beep
- D-STAR transmit audio less harsh
- M17: the caller shown can update from the stream; Codec2 routines adapted from Codec2-mod
- YSF: VW transmit can be chosen next to DN
- DMR Digital Monitor and automatic colour-code scan reworked
- New installs start with A/B on and the dark screen. Existing settings are not changed

### v2.0.4

- **D-STAR transmit audio:** hissing sounds such as "s" and "sh" went out much too loud
- **A/B with DMR and a hotspot:** less of the beginning of a call is lost
- **Receive from 360 MHz:** 360-380 MHz is **receive only**. The radio does not transmit there, whatever the settings
- **NXDN Frk:** a negative value no longer changes the menu look
- **More free space** in the radio for future features

### v2.0.3

- **D-STAR audio:** the receiver now fits the signal a repeater or hotspot sends (BT 0.35)
- **Zone and VFO scan:** the scan resumes on its timer after a call again
- **YSF (C4FM):** receives voice in **VW** (full rate) too; callsign sent the way Yaesu radios expect in DN
- **DMR finder:** shows calls on both timeslots one after another, and private calls too
- **D-STAR targets VIS ON and VIS OFF**
- **Web CPS:** delete many records at once with undo; find invalid frequencies and DMR IDs; D-STAR repeater callsign

### v2.0.2

- **M17:** the receiver needs about 40% less of the processor; a lost voice frame fades out
- **D-STAR repeaters:** new setting **DST Rptr** (main menu > Radio > Digital Modes)
- **Timeslot:** one set by hand with the * key no longer carries over to other channels
- **VFO:** VFO A and VFO B each keep their own mode
- **Power:** also in main menu > Radio > Radio options. SK2 + Up/Down still works
- **Web CPS:** zone fixes; old 16-channel zones are converted

### v2.0.1

- **M17:** voice decoding needs far less processor time and can no longer lock up the radio
- **Voice prompts:** menu names without a recording are silent instead of playing a wrong sound
- **Safe Pwr-On:** the radio shows "Hold SK1 at start" before it switches off again

### v2.0

- **All Mode:** P25, YSF, NXDN, M17 and D-STAR next to DMR and FM, set per channel
- **A/B dual watch**, **new look** (Keypad, Dial, Scale), **band scope**, **Near Signal**, **Link**
- **One menu language per file**, picked in the web loader. Changing the language keeps your channels
- **APRS:** a separate TX frequency for beacons, also from DMR channels

Everything from v1.2 is still there: 5-Tone ANI and selective call, DTMF, Morse,
APRS receive and messages, RX recorder, fox hunt, repeater tone test, the built-in manual.

</details>

## Coming in v2.1

- **A/B with all modes:** P25, YSF, NXDN, M17 and D-STAR channels in A/B dual watch, next to FM and DMR
- **Automatic "ALL" mode:** hear any mode on one frequency, and transmit in the mode heard last
- **Easier menus:** a help line that says what the keys do on each screen
- **Web CPS:** colour editor and more checks on imported data
- **Optimisation:** less processor load and smoother operation

This is the plan, not a promise of a date. Ideas are welcome in the
[issues](https://github.com/TA8BMO/OpenGD77-TA8BMO/issues).

## Flashing

Open **[the web loader](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** in
Chrome or Edge on a computer. You only need the programming cable. The MD-9600
donor that DMR voice needs is already included.

1. **Update mode:** radio off, cable in, then hold **PTT and the side key just above it**
   while turning it on. The screen stays blank.
2. **Pick** the version, your model (**Plus 10W**, **5W** or **DM-1701**) and the menu language.
3. Press **Connect radio**, choose the radio, then **Flash firmware**. When it says
   done, unplug the cable and power-cycle the radio.

**Windows, once per computer:** the browser reaches the radio through the WinUSB
driver. With the radio in update mode, download `TA8BMO_Driver_Setup.cmd` from the
loader page, double-click it, answer "Yes" and choose **1**. It changes only the
radio in update mode (USB 0483:DF11). Option **2** in the same tool brings back the
old driver. Linux and macOS need nothing.

The `.bin` files are also on the
[Releases](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest) page.

## Baofeng DM-1701 / Retevis RT84 (in trial)

> **In trial (beta), errors are possible.** I do not own a DM-1701. The firmware starts and shows its screens in my simulator, but it has not yet been tried on a real DM-1701: receiving, transmitting and the digital modes may be faulty. Back up your original firmware and your codeplug.

From v2.0.6 the DM-1701 is in every release, in all nine menu languages. In the [web loader](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html) choose the version and language and set the model to **Baofeng DM-1701**. For loader mode the OpenGD77 manual says: switch the radio off, hold PTT and the key just above it (SK1), and switch it on; if unsure, check your radio's manual. Please report what works and what does not in an [issue](https://github.com/TA8BMO/OpenGD77-TA8BMO/issues).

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
- The DM-1701 file has not been tried on a real radio yet.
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

**DMR has no voice.**
The AMBE codec is missing. Flash with the web loader, which adds it for you.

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

The OpenGD77 license applies: see [license.txt](opengd77/license.txt).
**Commercial use is not allowed.** If you pass on a binary, pass on the license
texts with it. The `opengd77` folder in this repository holds the source of v1.2. The source
of v2.0 and later will be published when the repository reaches 100 stars.

## Support

The firmware is free and will stay free. If it helps you, you can
[☕ buy me a coffee](https://buymeacoffee.com/ta8bmo). A donation is a gift and
comes with no licence, support or warranty. **A star on GitHub helps too**, and you can
share the project with your local club, repeater group or on social media.

Bugs and ideas: [open an issue](https://github.com/TA8BMO/OpenGD77-TA8BMO/issues).
Please write your model (10W, 5W or DM-1701), the firmware version and the mode.

[![Star History Chart](https://api.star-history.com/svg?repos=TA8BMO/OpenGD77-TA8BMO&type=Date)](https://star-history.com/#TA8BMO/OpenGD77-TA8BMO&Date)

73 de TA8BMO

---

# Türkçe

**TA8BMO All Mode**: TYT MD-UV380 / MD-UV390, Retevis RT3S ve Baofeng DM-1701 için OpenGD77 tabanlı, ücretsiz bir yazılım.
**DMR, FM, P25, YSF, NXDN, M17 ve D-STAR tek telsizde.** Tarayıcıdan yüklenir,
dokuz menü dilinden biri seçilir, kodplug web'den düzenlenir, telsiz telefondan kullanılır.

**[⚡ Tarayıcıdan yükle](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** ·
**[🛠 Web CPS](https://ta8bmo.github.io/OpenGD77-TA8BMO/cps.html)** ·
**[📱 Telefon uygulaması](https://ta8bmo.github.io/OpenGD77-TA8BMO/telefon.html)** ·
**[📦 Sürümler](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest)**

> ⭐ **Yazılım işinize yaradıysa depoya yıldız verin.** Başka amatörlerin bulmasına yardımcı olur;
> depo **100 yıldıza** ulaşınca kaynak kodun tamamı yayınlanacak.

### Desteklenen telsizler

| Telsiz | Diğer adı | Seçilecek dosya | Durum |
| --- | --- | --- | --- |
| TYT MD-UV390 Plus 10W | | **Plus 10W** | ✅ ana geliştirme telsizi |
| TYT MD-UV380 (5W) | Retevis RT3S | **5W** | ✅ kullanıcılar çalıştığını bildirdi |
| TYT MD-UV390 (5W, GPS) | Retevis RT3S GPS | **5W** | ✅ kullanıcılar çalıştığını bildirdi |
| Baofeng DM-1701 | Retevis RT84 | **DM-1701** | 🧪 deneme aşamasında, gerçek telsizde henüz denenmedi |

> **Doğru dosyayı seçin.** Bir modelin dosyasını başka bir modele yüklemeyin. Tek bantlı
> TYT MD-380 / MD-390 **desteklenmez** (OpenGD77 de desteklemez).

### Modlar

| Mod | Alma | Gönderme | Not |
| --- | :---: | :---: | --- |
| DMR | ✅ | ✅ | OpenGD77'deki gibi Tier II. TG kanal başına saklanır |
| FM | ✅ | ✅ | 5-Ton, DTMF, CTCSS/DCS |
| P25 | ✅ | ✅ | Phase 1 (FDMA). Trunk dinleme deneysel |
| YSF (C4FM) | ✅ | ✅ | DGID. DN ve VW alır, DN ya da VW gönderir |
| NXDN | ✅ | ✅ | TG ve RAN |
| M17 | ✅ | ✅ | Codec2 ses |
| D-STAR | ✅ | ✅ | Yansıtıcı, modül ve röle çağrı adı |

Her kanal kendi modunu ve ayarlarını saklar. Mod telsizde (Kanal Ayrıntıları) ya da
Web CPS'te seçilir.

### v2.0.6'da yeni

- **Lehçe ve İtalyanca menüler**: toplam dokuz menü dili.
- **Baofeng DM-1701 / Retevis RT84, deneme aşamasında**: dokuz dilin hepsinde, web yükleyicinin listesinde.
- **Dijital mod başına mikrofon kazancı**: P25, YSF, NXDN, M17 ve D-STAR kendi mikrofon seviyesini saklar, telsiz kapatılıp açılınca da kalır.
- **Düzeltmeler**: diğer dillerde Türkçe yazı kalmadı (#31, #32), D-STAR yansıtıcısı kanalda kalıyor (#31),
  A/B DMR+FM sorununun iki olası nedeni (#33), bilgi sayfasında doğru sürüm (#1), Web CPS CSV içe aktarımında GPS uyarısı (#27).

Simülatörümde denendi, gerçek telsizde henüz denenmedi: sizde nasıl çalıştığını yazın.

<details>
<summary><b>Önceki sürümler (v2.0 - v2.0.5)</b></summary>

- **v2.0.5:** DMR TG kanal başına saklanıyor; APRS gönderirken hoparlörden ses yok, isteğe bağlı sessiz APRS alma; daha yumuşak D-STAR gönderme sesi; YSF VW gönderme; yenilenen DMR Dijital Monitör ve renk kodu taraması.
- **v2.0.4:** D-STAR gönderme sesindeki cızırtı, A/B'de çağrı başı kaybı, 360-380 MHz yalnızca dinleme, NXDN Frk düzeltmesi.
- **v2.0.3:** röle/hotspot D-STAR alma (BT 0.35), YSF VW alma, DMR bulucu, D-STAR VIS ON/OFF, Web CPS toplu silme.
- **v2.0.2:** M17 işlemci yükü %40 azaldı, DST Röle ayarı, VFO'lar kendi modunu saklıyor, Güç menüde.
- **v2.0.1:** M17 kilitlenmesi, sesli okuma, Safe Pwr-On uyarısı.
- **v2.0:** All Mode, A/B çift dinleme, yeni görünüm, band scope, Yakın Sinyal, Link, dosya başına menü dili, APRS ayrı gönderme frekansı.

v1.2'deki her şey duruyor: 5-Ton ANI ve seçmeli çağrı, DTMF, Mors, APRS alma ve
mesaj, dinleme kaydı, tilki avı, röle ton testi, telsiz içi kılavuz.

</details>

### v2.1'de gelecekler

- **A/B'de bütün modlar:** FM ve DMR'ın yanında P25, YSF, NXDN, M17 ve D-STAR kanalları
- **Otomatik "ALL" modu:** tek frekansta her modu duyma, son duyulan modda gönderme
- **Daha kolay menüler:** her ekranda tuşların ne yaptığını söyleyen bir yardım satırı
- **Web CPS:** renk düzenleyici ve içe aktarılan verilerde daha fazla denetim
- **Optimizasyon:** daha az işlemci yükü, daha akıcı çalışma

Bu bir plandır, tarih sözü değildir.

### Yükleme

Bilgisayarda Chrome ya da Edge ile **[web yükleyiciyi](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)**
açın. Yalnızca programlama kablosu gerekir. DMR ses için gereken MD-9600 dosyası sayfada hazır.

1. **Yükleme modu:** telsiz kapalıyken kabloyu takın, **PTT ile hemen üstündeki yan tuşa** basılı
   tutarak açın. Ekran boş kalır.
2. Sürümü, modelinizi (**Plus 10W**, **5W** ya da **DM-1701**) ve menü dilini **seçin**.
3. **Telsizi bağla**'ya basıp telsizi seçin, sonra **Firmware'i yükle**. "Tamamlandı"
   yazınca kabloyu çıkarıp telsizi kapatıp açın.

**Windows'ta bilgisayar başına bir kez:** tarayıcı telsize WinUSB sürücüsüyle ulaşır.
Telsiz yükleme modundayken sayfadan `TA8BMO_Driver_Setup.cmd` dosyasını indirin, çift
tıklayın, "Evet" deyin ve **1**'i seçin. Yalnızca yükleme modundaki telsize (USB 0483:DF11)
dokunur. Aynı araçta **2** eski sürücüyü geri getirir. Linux ve macOS'ta gerekmez.

### Baofeng DM-1701 / Retevis RT84 (deneme aşamasında)

> **Deneme aşamasındadır, hatalar olabilir.** Elimde DM-1701 yok. Yazılım simülatörde açılıyor ve ekranları görünüyor, ama gerçek bir DM-1701'de henüz denenmedi: alma, gönderme ve dijital modlar hatalı olabilir. Orijinal yazılımınızı ve kodplug'ınızı yedekleyin.

v2.0.6'dan itibaren DM-1701 her sürümde, dokuz menü dilinin hepsiyle yer alıyor. [Web yükleyicide](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html) sürümü ve dili seçip modeli **Baofeng DM-1701** yapın. Yükleme modu için OpenGD77 kılavuzuna göre: telsizi kapatın, PTT ile hemen üstündeki tuşu (SK1) basılı tutarak açın; emin değilseniz telsizinizin kılavuzuna bakın. Ne çalışıyor ne çalışmıyor, bir [kayıt açarak](https://github.com/TA8BMO/OpenGD77-TA8BMO/issues) bildirin.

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
- DM-1701 dosyası gerçek telsizde henüz denenmedi.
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

### Teşekkürler ve lisans

[OpenGD77](https://www.opengd77.com) tabanlıdır: Kai DG4KLU'nun fikri; Roger VK3KYY,
Daniel F1RMB, Alex DL4LEX, Colin G4EML ve birçok kişinin emeği. Başlangıç noktam
[jamarju'nun çatalı](https://github.com/jamarju/opengd77). Üçüncü taraf bileşenler ve
lisansları [THIRD_PARTY_LICENSES.txt](flasher/THIRD_PARTY_LICENSES.txt) dosyasında.
OpenGD77 lisansı geçerlidir. **Ticari kullanım yasaktır.** v2.0 ve sonrasının kaynak kodu
depo 100 yıldıza ulaşınca yayınlanacak.

### Destek

Yazılım ücretsiz ve ücretsiz kalacak. İşinize yaradıysa
[☕ bir kahve ısmarlayabilirsiniz](https://buymeacoffee.com/ta8bmo). Bağış bir hediyedir;
karşılığında lisans, destek ya da garanti verilmez. **GitHub'da yıldız vermek de destektir**;
projeyi kulübünüzle, röle grubunuzla ya da sosyal medyada paylaşabilirsiniz.

Hata ve öneriler için [issue açın](https://github.com/TA8BMO/OpenGD77-TA8BMO/issues):
modelinizi (10W, 5W ya da DM-1701), firmware sürümünü ve modu yazın.

73 de TA8BMO

---

# Español

Firmware gratuito basado en OpenGD77 para **TYT MD-UV380 / MD-UV390, Retevis RT3S** y
**Baofeng DM-1701 / Retevis RT84** (en prueba): **DMR, FM, P25, YSF, NXDN, M17 y D-STAR**,
doble escucha A/B y menús en español. Se carga desde el navegador con el
**[cargador web](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** (Chrome o Edge):
modo de carga con **PTT + la tecla lateral justo encima** al encender; luego elige versión, modelo
(Plus 10W, 5W o DM-1701) e idioma. El RT3S usa el archivo 5W. No cargues el archivo de un modelo
en otro. No se ha tocado la potencia ni la calibración; aun así, úsalo bajo tu responsabilidad y
nunca transmitas con el cable conectado. Licencia OpenGD77: **prohibido el uso comercial**.
⭐ Si te resulta útil, dale una estrella al repositorio.

# Русский

Бесплатная прошивка на основе OpenGD77 для **TYT MD-UV380 / MD-UV390, Retevis RT3S** и
**Baofeng DM-1701 / Retevis RT84** (тестовая версия): **DMR, FM, P25, YSF, NXDN, M17 и D-STAR**,
двойной приём A/B и меню на русском. Прошивается из браузера через
**[веб-загрузчик](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** (Chrome или Edge):
режим загрузки — **PTT + боковая кнопка над ней** при включении, затем выберите версию,
модель (Plus 10W, 5W или DM-1701) и язык. Для RT3S выберите файл 5W. Не загружайте файл одной
модели в другую. Мощность и калибровка не изменены; всё же используйте на свой риск и не
передавайте с подключённым кабелем. Лицензия OpenGD77: **коммерческое использование запрещено**.
⭐ Если прошивка вам полезна, поставьте звезду репозиторию.

# Deutsch

Kostenlose Firmware auf Basis von OpenGD77 für **TYT MD-UV380 / MD-UV390, Retevis RT3S** und
**Baofeng DM-1701 / Retevis RT84** (in Erprobung): **DMR, FM, P25, YSF, NXDN, M17 und D-STAR**,
A/B-Doppelempfang und Menüs auf Deutsch. Geflasht wird im Browser mit dem
**[Web-Loader](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** (Chrome oder Edge):
Lademodus mit **PTT + der Seitentaste direkt darüber** beim Einschalten, dann Version, Modell
(Plus 10W, 5W oder DM-1701) und Sprache wählen. Das RT3S nimmt die 5W-Datei. Nie die Datei eines
Modells in ein anderes laden. Leistung und Kalibrierung sind unverändert; trotzdem auf eigenes
Risiko, und nie mit angeschlossenem Kabel senden. OpenGD77-Lizenz: **keine kommerzielle Nutzung**.
⭐ Wenn dir die Firmware hilft, gib dem Repository einen Stern.

# Polski

Darmowy firmware oparty na OpenGD77 dla **TYT MD-UV380 / MD-UV390, Retevis RT3S** oraz
**Baofeng DM-1701 / Retevis RT84** (w fazie testów): **DMR, FM, P25, YSF, NXDN, M17 i D-STAR**,
podwójny nasłuch A/B i menu po polsku. Wgrywa się go z przeglądarki przez
**[ładowarkę internetową](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** (Chrome lub Edge):
tryb wgrywania to **PTT + boczny przycisk tuż nad nim** przy włączaniu, potem wybierz wersję,
model (Plus 10W, 5W lub DM-1701) i język. RT3S używa pliku 5W. Nie wgrywaj pliku jednego modelu
do innego. Moc i kalibracja nie zostały zmienione; mimo to używasz na własne ryzyko i nigdy nie
nadawaj z podłączonym kablem. Licencja OpenGD77: **zakaz użytku komercyjnego**.
⭐ Jeśli firmware jest przydatny, daj repozytorium gwiazdkę.

# Italiano

Firmware gratuito basato su OpenGD77 per **TYT MD-UV380 / MD-UV390, Retevis RT3S** e
**Baofeng DM-1701 / Retevis RT84** (in prova): **DMR, FM, P25, YSF, NXDN, M17 e D-STAR**,
doppio ascolto A/B e menu in italiano. Si carica dal browser con il
**[caricatore web](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html)** (Chrome o Edge):
modalità di caricamento con **PTT + il tasto laterale appena sopra** all'accensione, poi scegli
versione, modello (Plus 10W, 5W o DM-1701) e lingua. L'RT3S usa il file 5W. Non caricare il file
di un modello su un altro. Potenza e calibrazione non sono state toccate; comunque lo usi a tuo
rischio e non trasmettere mai con il cavo collegato. Licenza OpenGD77: **vietato l'uso commerciale**.
⭐ Se il firmware ti è utile, lascia una stella al repository.
