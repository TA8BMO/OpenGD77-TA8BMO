# OpenGD77 – TA8BMO Special Edition

My own build of the OpenGD77 firmware for the **TYT MD-UV390 Plus 10W**.

*Türkçe · Español · Русский · Deutsch: see below.*

**Flash it from your browser: [ta8bmo.github.io/OpenGD77-TA8BMO](https://ta8bmo.github.io/OpenGD77-TA8BMO/)**

> The radio speaks English, Turkish, Spanish, Russian (with Cyrillic letters I
> drew for its fonts) and German - all five in the same firmware, picked in
> Menu > Language.

It started with one question: can this radio decode a 5-Tone (CCIR) call by
itself? Everyone, me included, thought the received FM audio never reaches the
processor. It turned out it does: the HR-C6000's codec can hand it over I2S, and
on FM that path just sits unused. Once I had that audio, one decoder became
several, and then a whole menu of things I wanted on my own radio.

There is no extra hardware. Everything below is software.

## Screenshots

Taken from the radio itself over USB, in English, on v1.1. Prefer the stock
look? Display options > Screen > Classic brings it back.

<table>
<tr>
<td align="center"><img src="docs/screenshots/01_channel.png" width="240"><br>Channel screen (FM)</td>
<td align="center"><img src="docs/screenshots/14_dmr_channel.png" width="240"><br>Channel screen (DMR)</td>
</tr>
<tr>
<td align="center"><img src="docs/screenshots/02_vfo.png" width="240"><br>VFO</td>
<td align="center"><img src="docs/screenshots/03_vfo_entry.png" width="240"><br>VFO frequency entry</td>
</tr>
<tr>
<td align="center"><img src="docs/screenshots/04_vfo_scan.png" width="240"><br>VFO range scan</td>
<td align="center"><img src="docs/screenshots/13_main_menu.png" width="240"><br>Colour menus</td>
</tr>
<tr>
<td align="center"><img src="docs/screenshots/05_channel_details.png" width="240"><br>Per-channel 5-Tone ANI</td>
<td align="center"><img src="docs/screenshots/06_general_options.png" width="240"><br>5-Tone standard: CCIR, ZVEI, EIA</td>
</tr>
<tr>
<td align="center"><img src="docs/screenshots/07_call_log.png" width="240"><br>Call log (5-Tone and DTMF)</td>
<td align="center"><img src="docs/screenshots/08_morse_send.png" width="240"><br>Morse sender</td>
</tr>
<tr>
<td align="center"><img src="docs/screenshots/09_aprs_list.png" width="240"><br>APRS stations heard</td>
<td align="center"><img src="docs/screenshots/10_aprs_card.png" width="240"><br>APRS station: distance, bearing, compass</td>
</tr>
<tr>
<td align="center"><img src="docs/screenshots/11_rx_recorder.png" width="240"><br>RX recorder</td>
<td align="center"><img src="docs/screenshots/12_fox_hunt.png" width="240"><br>Fox hunt</td>
</tr>
<tr>
<td align="center"><img src="docs/screenshots/15_language.png" width="240"><br>Five languages</td>
<td align="center"><img src="docs/screenshots/16_user_manual.png" width="240"><br>Built-in user manual</td>
</tr>
</table>

## What it adds

**New in v1.2**
- Repeater input tone test (Channel Details > Input tone): keys up for a moment with each CTCSS tone until the repeater answers, then Right puts that tone in TX CSS
- New DMR channel screen: the talkgroup on a band of its own (red when a call is not on your talkgroup, timeslot or colour code), the caller's callsign big with the name under it, the distance when a position is sent, and the talk time big while transmitting
- Colour RSSI screen: big dBm, a segmented S-meter with a peak marker, the last 30 seconds as a graph, peak and average
- Colour GPS pages: position with locator and satellite bars, a sky view, and a compass with course, speed and altitude
- Squelch set with Up/Down is kept per channel and VFO, through channel changes and power-off
- DMR receive AGC rewritten: no loud first second on each over, no crackle on strong audio
- APRS receive decodes many more weak packets; Morse is decoded with the RX recorder on, and no longer mistaken for a 5-Tone code
- Fix: "APRS INVALID" and RX/TX CSS that could not be set, on radios whose codeplug has no APRS settings (radios without GPS)
- The remaining games removed to make room

**New in v1.1**
- Colour channel and VFO screens for FM and DMR, colour menus, and a Classic option for the stock look
- 5-Tone standards: CCIR, CCIR-70, ZVEI-1, ZVEI-2, PZVEI and EIA, for sending and decoding
- DMR finder (long-press 0 on DMR): every talkgroup, timeslot and colour code heard, Green to use one
- The last DMR station heard on the channel screen, with distance and direction when it sends a position
- Fixes: APRS digipeater distances, APRS alternate symbols, long RX recordings breaking up, the Logs menu
- Breakout and 2048 removed to make room

**Decoding FM audio inside the radio** (analogue FM channels only)
- 5-Tone (CCIR) receive and send, per-channel ANI, selective call, automatic reply
- DTMF receive, including the very fast PTT-ID / ANI bursts that sound like a single beep
- Call log (5-Tone and DTMF, with time and frequency, kept through power-off)
- Morse (CW) receive, a Morse sender, and a practice screen that uses the PTT as a key without transmitting
- APRS receive: the last 16 stations, symbol, distance, direction, a compass, which digi a packet came through, Mic-E positions, Turkish letters in comments

**APRS**
- APRS messages, plus WhatsApp (WTSAPP) and e-mail (EMAIL-2) over APRS
- APRS settings made, edited and deleted on the radio, without the CPS
- Transmit fixes: the whole frame goes out (the closing flags were being cut short),
  a longer preamble so slow digipeaters catch the start, and no more 0,0 position
  beacons when there is a better position to send (aprs.fi drops 0,0)

**RX recorder**
- Records every FM transmission you hear into the top 2MB of the external flash
  (about an hour), filed into folders by channel name, with the caller's 5-Tone
  or DTMF code when one was heard. Play back, delete one, a folder, or everything.

**Everyday things**
- Tone finder: shows which CTCSS / DCS a station is using, without changing anything,
  and a test that finds the tone a repeater needs to open
- Fox hunt screen, spectrum sweep that stops on speech
- Clock set from GPS, very quiet volume range for night listening, brightness on SK1 + volume knob
- New channels, new zones, zone editing, channel delete and a power-on password, all on the radio
- A built-in user manual (Turkish, English, Spanish, Russian and German)

## Flashing from your browser

Open **[ta8bmo.github.io/OpenGD77-TA8BMO](https://ta8bmo.github.io/OpenGD77-TA8BMO/)**
in Chrome or Edge on a computer. Nothing to install, no other files to find: the MD-9600
donor that DMR voice needs is already included.

1. Pick the firmware version (the latest is preselected) and your radio model.
2. Put the radio in loader mode: radio off, programming cable in, hold **PTT and the
   top side key** while turning it on. The screen stays blank.
3. Press **Connect radio** and pick the radio in the list. Wait for the green "ready".
4. Tick the model check box and press **Flash firmware**. When it says done, unplug
   and power-cycle the radio.

**Windows, once per computer:** the browser can only reach the radio through the WinUSB
driver. With the radio in loader mode, download `TA8BMO_Surucu_Kur.cmd` from the page,
double-click it, answer "Yes" and choose 1. It changes only the radio (USB 0483:DF11);
choose 2 in the same tool to go back to the old desktop loader. Linux and macOS need
nothing.

## Before you flash it

- **There are two files - pick the one for your radio:**
  - `..._MD-UV390_PLUS_10W.bin` - the MD-UV390 **Plus 10W**. This is my radio; tested.
  - `..._MD-UV390_5W.bin` - the ordinary 5W MD-UV390 (and MD-UV380). Same code,
    built with OpenGD77's own 5W settings (power up to 5W, the 5W backlight).
    Tested on a 5W radio and works fine.
  - Never flash one model's file on the other: the power and PA settings differ.
- I did not touch TX power, calibration, the PA or the RF tables. Even so, this is a
  hobby build: use it at your own risk and keep a backup of your codeplug.
- Never transmit with the programming cable connected.
- The RX recorder uses the top 2MB of the 16MB flash. That space was the GPS track
  log, which is switched off in this build (`GPS_TRACK_LOG_TO_FLASH` in `settings.h`
  brings it back). The recorder checks the flash size and the DMR ID database at
  every power-on and stays off if anything does not fit.

## Building

You need STM32CubeIDE (it brings the ARM toolchain and `make`).

1. Run `./prepare` (or `prepare.bat`) in the `opengd77` folder once. It writes an
   empty, 0xFF filled codec section.
2. Either open `opengd77/MDUV380_firmware` in STM32CubeIDE and build the
   `MDUV380_10W_PLUS_FW` (Plus 10W) or `MDUV380_FW` (5W) configuration, or from a shell
   with the toolchain on the PATH:

   ```
   cd opengd77/MDUV380_firmware/MDUV380_10W_PLUS_FW
   make -j8 all
   ```

   Note the `all`: a bare `make` there quietly builds nothing.

The result is `OpenMDUV380.bin` in that folder. For the 5W radio do the same in
`MDUV380_FW`.

**The AMBE codec is not in this source**, and never will be. It is added from the
official TYT MD-9600 firmware when the radio is flashed; the web loader does this
by itself. Without it DMR voice does not work.

Ready-made binaries are on the Releases page.

## Credits

This is a fork of [OpenGD77](https://www.opengd77.com), originally
conceived by Kai DG4KLU and developed by Roger VK3KYY with Daniel F1RMB, Alex
DL4LEX, Colin G4EML and many others. None of this would exist without their
work. See [the original README](opengd77/README.md) for the full credits.

My starting point was [jamarju's fork](https://github.com/jamarju/opengd77),
based on OpenGD77 20240908.

## License

The OpenGD77 license applies to the whole tree, including my additions: see
[license.txt](opengd77/license.txt) and the header of every source file.
**Commercial use is not allowed.** If you pass on a binary, pass on the license
text with it.

## Supporting the project

The firmware is free and always will be - you never have to pay for it. If it
has been useful to you and you would like to buy me a tea, a donation is very
welcome and goes into more hours on this. It is a gift, not a purchase: it buys
no license, support or warranty.

[☕ buymeacoffee.com/ta8bmo](https://buymeacoffee.com/ta8bmo)

73 de TA8BMO

---

# Türkçe

**TYT MD-UV390 Plus 10W** için kendi OpenGD77 sürümüm.

Her şey tek bir soruyla başladı: Bu telsiz 5-Ton (CCIR) çağrıyı kendi kendine
çözebilir mi? Herkes, ben de dahil, alınan FM sesinin işlemciye hiç ulaşmadığını
sanıyordu. Ulaşıyormuş: HR-C6000'in codec'i sesi I2S üzerinden verebiliyor, FM'de
bu yol sadece boşta duruyor. O sese ulaşınca bir çözücü birkaç çözücü oldu, sonra
da kendi telsizimde görmek istediğim bir sürü özellik.

Ek donanım yok, hepsi yazılım.

**v1.2'de yeni**
- Röle giriş tonu testi (Kanal Ayrıntıları > Giris ton): röle cevap verene kadar her CTCSS tonuyla kısa basar, Sağ ile bulunan ton TX CSS'e yazılır
- Yeni DMR kanal ekranı: ayrı bir bantta TG (çağrı senin TG, TS ya da CC'nde değilse kırmızı), arayanın çağrı işareti büyük ve altında adı, konum gönderiyorsa mesafe, gönderirken büyük konuşma süresi
- Renkli RSSI ekranı: büyük dBm, tepe işaretli bölmeli S-metre, son 30 saniyenin grafiği, tepe ve ortalama
- Renkli GPS sayfaları: lokatörlü konum ve uydu çubukları, gökyüzü haritası, rota, hız ve yükseklikli pusula
- Yukarı/Aşağı ile ayarlanan squelch kanal ve VFO başına kalıcı (kanal değişince ve kapat-açta kalır)
- DMR alma AGC'si yenilendi: her konuşmanın başında yüksek ses ve güçlü seste cızırtı yok
- APRS alma çok daha fazla zayıf paketi çözüyor; ses kaydı açıkken Mors çözülüyor ve artık 5-Ton kodu sanılmıyor
- Düzeltme: codeplug'ında APRS ayarı olmayan (GPS'siz) telsizlerde "APRS INVALID" ve girilemeyen RX/TX CSS
- Yer açmak için kalan oyunlar kaldırıldı

**v1.1'de yeni**
- FM ve DMR için renkli kanal ve VFO ekranları, renkli menüler; eskisini isteyen için Klasik seçeneği
- 5-Ton standartları: CCIR, CCIR-70, ZVEI-1, ZVEI-2, PZVEI ve EIA (gönderme ve çözme)
- DMR bulucu (DMR'da 0'a uzun bas): duyulan bütün TG, TS ve CC'ler, Yeşil ile kanala uygulama
- Kanal ekranında son duyulan DMR istasyonu; konum gönderiyorsa mesafe ve yön
- Düzeltmeler: APRS digipeater mesafeleri, APRS sembolleri, uzun kayıtların bozulması, Kayıtlar menüsü
- Yer açmak için Tuğla Kırma ve 2048 kaldırıldı

**Neler var**
- 5-Ton alma/gönderme, kanal başına ANI, seçmeli çağrı, otomatik cevap
- DTMF alma (tek "bip" gibi duyulan hızlı PTT-ID'ler dahil), çağrı kaydı
- Mors alma, Mors gönderme ve PTT ile (yayın yapmadan) Mors pratiği
- APRS alma (son 16 istasyon, mesafe, yön, pusula, hangi digiden geldiği), APRS
  mesajı, APRS üzerinden WhatsApp ve e-posta, APRS ayarlarını telsizden ekleme/silme
- APRS gönderim düzeltmeleri: çerçevenin tamamı gidiyor, ön sinyal uzun, 0,0 konum gitmiyor
- Dinleme kaydı: duyduğun her FM konuşmasını kaydeder (yaklaşık 1 saat), kanal adına göre klasörler
- Ton bulucu ve röle giriş tonu testi, tilki avı ekranı, konuşmada duran spektrum taraması
- GPS saati, gece için çok kısık ses, SK1 + ses düğmesi ile parlaklık
- Telsizden kanal/zone oluşturma, zone düzenleme, kanal silme, açılış şifresi
- Telsiz içinde Türkçe/İngilizce/İspanyolca/Rusça/Almanca kullanım kılavuzu

**Tarayıcıdan yükleme**

Bilgisayarda Chrome veya Edge ile
**[ta8bmo.github.io/OpenGD77-TA8BMO](https://ta8bmo.github.io/OpenGD77-TA8BMO/)**
adresini açın. Program kurmak ya da dosya aramak yok: DMR ses için gereken MD-9600
donör dosyası sayfada hazır.

1. Firmware sürümünü (en yenisi seçili gelir) ve telsiz modelinizi seçin.
2. Telsizi yükleme moduna alın: telsizi kapatın, programlama kablosunu takın, **PTT ile
   üst yan tuşu** basılı tutarken açın. Ekran boş kalır.
3. **Telsizi bağla**'ya basın, listede telsizi seçin. Yeşil "hazır" yazısını bekleyin.
4. Model onay kutusunu işaretleyip **Firmware'i yükle**'ye basın. "Tamamlandı" yazınca
   kabloyu çıkarıp telsizi kapatıp açın.

**Windows'ta bilgisayar başına bir kez:** tarayıcı telsize ancak WinUSB sürücüsüyle
ulaşabilir. Telsiz yükleme modundayken sayfadan `TA8BMO_Surucu_Kur.cmd` dosyasını indirin,
çift tıklayın, "Evet" deyin ve 1'i seçin. Yalnızca telsize (USB 0483:DF11) dokunur; eski
masaüstü yükleyicisine dönmek için aynı araçta 2'yi seçin. Linux ve macOS'ta gerekmez.

**Önemli**
- İki dosya var: `PLUS_10W` dosyası MD-UV390 Plus 10W için, `5W` dosyası normal 5W
  MD-UV390/MD-UV380 için; aynı kod, OpenGD77'nin 5W ayarlarıyla. İkisi de test edildi,
  sorunsuz çalışıyor. Bir modelin dosyasını diğerine yükleme.
- TX gücüne, kalibrasyona, PA'ya ve RF tablolarına dokunmadım. Yine de hobi
  amaçlı bir sürüm: risk sende, kodplug yedeğini al.
- Programlama kablosu takılıyken asla yayın yapma.
- AMBE codec bu kaynakta yok; web yükleyici telsize yüklerken orijinal TYT MD-9600
  yazılımından kendisi ekler. Codec olmadan DMR ses çalışmaz.
- OpenGD77 lisansı geçerli. Ticari kullanım yasak.

**Destek olmak istersen**

Yazılım ücretsiz ve hep ücretsiz kalacak, kimse bunun için para ödemek zorunda
değil. İşine yaradıysa ve bir çay ısmarlamak istersen bağışın çok makbule geçer,
bu işe daha çok vakit ayırmamı sağlar. Bağış bir hediyedir, satın alma değildir:
karşılığında lisans, destek ya da garanti verilmez.

[☕ buymeacoffee.com/ta8bmo](https://buymeacoffee.com/ta8bmo)

73 de TA8BMO

---

# Español

Mi propia versión del firmware OpenGD77 para el **TYT MD-UV390 Plus 10W**.

Todo empezó con una pregunta: ¿puede esta radio decodificar sola una llamada
5-Tonos (CCIR)? Todos, yo incluido, creíamos que el audio FM recibido nunca llega
al procesador. Sí llega: el códec del HR-C6000 puede entregarlo por I2S, y en FM
ese camino simplemente está sin usar. Con ese audio, un decodificador se
convirtió en varios. No hace falta ningún hardware adicional, todo es software.

**Qué añade**
- 5-Tonos (CCIR): recepción y envío, ANI por canal, llamada selectiva, respuesta automática
- Recepción DTMF (también los PTT-ID muy rápidos que suenan como un solo "bip") y registro de llamadas
- Morse (CW): recepción, envío y práctica con el PTT como manipulador (sin transmitir)
- APRS: recepción (últimas 16 estaciones, distancia, rumbo, brújula, por qué digi llegó),
  mensajes, WhatsApp y e-mail por APRS, ajustes APRS editables en la radio
- Correcciones de TX APRS: se envía la trama completa, preámbulo más largo, sin balizas en 0,0
- Grabador de RX: graba cada transmisión FM que oyes (aprox. 1 hora), en carpetas por canal
- Buscador de tonos CTCSS/DCS, caza del zorro, barrido de espectro que se detiene con la voz
- Reloj por GPS, volumen muy bajo para la noche, brillo con SK1 + mando de volumen
- Canales, zonas y contraseña de encendido gestionados desde la radio
- Menús y manual de usuario en español, además de turco, inglés, ruso y alemán

**Importante**
- Hay dos archivos: `PLUS_10W` para el MD-UV390 Plus 10W y `5W` para el MD-UV390/MD-UV380
  normal de 5W (mismo código, ajustes de 5W de OpenGD77). Ambos probados y funcionan bien.
  No cargues el archivo de un modelo en el otro.
- No he tocado la potencia de TX, la calibración, el PA ni las tablas de RF. Aun así es un
  proyecto de aficionado: úsalo bajo tu propia responsabilidad y guarda copia de tu codeplug.
- Nunca transmitas con el cable de programación conectado.
- Para cargarlo, abre **[ta8bmo.github.io/OpenGD77-TA8BMO](https://ta8bmo.github.io/OpenGD77-TA8BMO/)**
  en Chrome o Edge: elige versión y modelo, pon la radio en modo carga (PTT + tecla lateral
  superior al encenderla), pulsa conectar y cargar. El donante MD-9600 para el códec AMBE ya
  viene incluido; sin él no funciona la voz DMR. En Windows, una vez por equipo, ejecuta
  `TA8BMO_Surucu_Kur.cmd` desde la página (opción 1) para el driver WinUSB.
- Se aplica la licencia de OpenGD77. **Prohibido el uso comercial.**

**Apoyar el proyecto:** el firmware es y será siempre gratuito. Si te ha sido útil y
quieres invitarme a un té, un donativo es muy bienvenido. Es un regalo, no una
compra: no incluye licencia, soporte ni garantía.
[☕ buymeacoffee.com/ta8bmo](https://buymeacoffee.com/ta8bmo)

73 de TA8BMO

---

# Русский

Моя собственная версия прошивки OpenGD77 для **TYT MD-UV390 Plus 10W**.

Всё началось с одного вопроса: может ли эта радиостанция сама декодировать
вызов 5-Tone (CCIR)? Все, включая меня, считали, что принятый FM-звук не доходит
до процессора. Оказалось, доходит: кодек HR-C6000 может передать его по I2S, а в
режиме FM этот путь просто не используется. Из одного декодера получилось
несколько. Никакого дополнительного железа, только программа.

**Что добавлено**
- 5-Tone (CCIR): приём и передача, ANI для каждого канала, селективный вызов, автоответ
- Приём DTMF (включая очень быстрые PTT-ID, которые звучат как один «бип») и журнал вызовов
- Морзе (CW): приём, передача и тренажёр с PTT в роли ключа (без передачи в эфир)
- APRS: приём (последние 16 станций, расстояние, азимут, компас, через какой digi пришёл пакет),
  сообщения, WhatsApp и e-mail через APRS, настройки APRS прямо на радиостанции
- Исправления передачи APRS: кадр уходит полностью, длиннее преамбула, нет маяков с позицией 0,0
- Запись приёма: записывает каждую услышанную FM-передачу (около 1 часа), по папкам каналов
- Поиск тона CTCSS/DCS, «охота на лис», сканирование спектра с остановкой на речи
- Часы по GPS, очень тихая громкость для ночи, яркость через SK1 + ручку громкости
- Каналы, зоны и пароль включения настраиваются на самой радиостанции
- Меню и руководство на русском (с кириллицей в шрифтах рации), а также на турецком, английском, испанском и немецком

**Важно**
- Два файла: `PLUS_10W` для MD-UV390 Plus 10W и `5W` для обычной MD-UV390/MD-UV380
  на 5 Вт (тот же код, настройки 5 Вт от OpenGD77). Оба проверены и работают нормально.
  Не загружайте файл одной модели в другую.
- Мощность передатчика, калибровку, PA и RF-таблицы я не трогал. И всё же это
  любительский проект: используйте на свой риск и сохраните копию кодплага.
- Никогда не передавайте с подключённым кабелем программирования.
- Для прошивки откройте **[ta8bmo.github.io/OpenGD77-TA8BMO](https://ta8bmo.github.io/OpenGD77-TA8BMO/)**
  в Chrome или Edge: выберите версию и модель, переведите рацию в режим загрузки (PTT +
  верхняя боковая кнопка при включении), нажмите «подключить» и «прошить». Донор MD-9600
  для кодека AMBE уже включён; без него голос DMR не работает. В Windows один раз на
  компьютер запустите со страницы `TA8BMO_Surucu_Kur.cmd` (пункт 1) для драйвера WinUSB.
- Действует лицензия OpenGD77. **Коммерческое использование запрещено.**

**Поддержать проект:** прошивка бесплатна и всегда будет бесплатной. Если она вам
пригодилась и вы хотите угостить меня чаем, буду очень рад. Это подарок, а не
покупка: лицензия, поддержка или гарантия не предоставляются.
[☕ buymeacoffee.com/ta8bmo](https://buymeacoffee.com/ta8bmo)

73 de TA8BMO

---

# Deutsch

Meine eigene OpenGD77-Firmware für das **TYT MD-UV390 Plus 10W**.

Alles begann mit einer Frage: Kann dieses Funkgerät einen 5-Ton-Ruf (CCIR) selbst
decodieren? Alle, mich eingeschlossen, dachten, das empfangene FM-Audio erreiche
den Prozessor nie. Es tut es doch: Der Codec des HR-C6000 kann es über I2S
liefern, und im FM-Betrieb liegt dieser Weg einfach brach. Aus einem Decoder
wurden mehrere. Keine Zusatzhardware, alles nur Software.

**Was es bringt**
- 5-Ton (CCIR): Empfang und Senden, ANI pro Kanal, Selektivruf, Auto-Antwort
- DTMF-Empfang (auch sehr schnelle PTT-IDs, die wie ein einzelnes „Piep" klingen) und Anruf-Log
- Morse (CW): Empfang, Senden und Übung mit der PTT als Taste (ohne zu senden)
- APRS: Empfang (letzte 16 Stationen, Entfernung, Richtung, Kompass, über welchen Digi),
  Nachrichten, WhatsApp und E-Mail über APRS, APRS-Einstellungen direkt am Gerät
- APRS-Sendekorrekturen: ganzer Frame wird gesendet, längere Präambel, keine 0,0-Baken
- RX-Recorder: nimmt jede gehörte FM-Aussendung auf (etwa 1 Stunde), nach Kanal in Ordnern
- Tonsuche CTCSS/DCS, Fuchsjagd, Spektrum-Scan mit Stopp bei Sprache
- GPS-Uhr, sehr leise Lautstärke für die Nacht, Helligkeit über SK1 + Lautstärkeknopf
- Kanäle, Zonen und Einschaltpasswort werden am Gerät selbst eingerichtet
- Menüs und Handbuch auf Deutsch, dazu Türkisch, Englisch, Spanisch und Russisch

**Wichtig**
- Zwei Dateien: `PLUS_10W` für das MD-UV390 Plus 10W und `5W` für das normale 5W
  MD-UV390/MD-UV380 (gleicher Code, OpenGD77s 5W-Einstellungen). Beide getestet und
  laufen einwandfrei. Lade nie die Datei des einen Modells ins andere.
- Sendeleistung, Kalibrierung, PA und RF-Tabellen habe ich nicht angetastet. Dennoch ist
  es ein Hobby-Build: Nutzung auf eigenes Risiko, sichere dein Codeplug.
- Sende nie mit angeschlossenem Programmierkabel.
- Zum Flashen **[ta8bmo.github.io/OpenGD77-TA8BMO](https://ta8bmo.github.io/OpenGD77-TA8BMO/)**
  in Chrome oder Edge öffnen: Version und Modell wählen, Gerät in den Lademodus bringen
  (PTT + obere Seitentaste beim Einschalten), verbinden und flashen. Der MD-9600-Donor für
  den AMBE-Codec ist schon dabei; ohne ihn funktioniert DMR-Sprache nicht. Unter Windows
  einmal pro Rechner `TA8BMO_Surucu_Kur.cmd` von der Seite starten (Option 1) für den
  WinUSB-Treiber.
- Es gilt die OpenGD77-Lizenz. **Keine kommerzielle Nutzung.**

**Das Projekt unterstützen:** Die Firmware ist und bleibt kostenlos. Wenn sie dir
nützt und du mir einen Tee ausgeben möchtest, freue ich mich sehr. Es ist ein
Geschenk, kein Kauf: keine Lizenz, kein Support, keine Garantie.
[☕ buymeacoffee.com/ta8bmo](https://buymeacoffee.com/ta8bmo)

73 de TA8BMO
