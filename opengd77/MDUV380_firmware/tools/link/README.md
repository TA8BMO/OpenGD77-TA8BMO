# TA8BMO Link

Use your radio from your phone: the radio stays at home, plugged into a PC by USB, and
from the phone you listen, talk, change channels, enter frequencies and see the radio's
own screen.

```
Radio (All Mode v2.0) ──USB── PC (bridge.py) ──Tailscale / home Wi-Fi── Phone (browser or app)
```

Link is part of All Mode v2.0; no separate firmware is needed. The full step-by-step
setup, Tailscale included, is on the phone page:
https://ta8bmo.github.io/OpenGD77-TA8BMO/telefon.html

## Use an outdoor antenna

**Use Link with an outdoor (roof) antenna, away from the PC.** You transmit with the
programming cable plugged in. With the antenna on the radio, or anywhere near the PC, RF
gets into the PC and the USB cable while you transmit and drops the USB connection
(Windows "USB device not recognised", Code 10 or Code 43). Then the link stops until the
radio is found again.

Also helpful: a ferrite on the USB cable, a USB port on the back of the PC, and the
radio's lowest power for the first tests.

## What it does
- **RX audio:** what the radio plays reaches the phone (FM, and the DMR audio that goes to the speaker).
- **TX audio:** the phone's microphone is sent from the radio. The audio goes from the radio's
  beep pin (PC8) as PWM into the HR-C6000 microphone inputs; the real microphone is off meanwhile.
- **PTT:** the big button (the space bar on a computer), or volume down in the Android app.
- **Keys:** Green, Red, ▲▼, 0-9, *, #, SK1, SK2, Orange and the channel knob. A key is held
  for as long as you hold it, so long presses work.
- **Frequency entry** (on the VFO screen).
- **The radio's screen**, live.

## Safety
- If the radio does not hear PTT from the PC at least once a second, it stops transmitting
  by itself. If the internet or the USB drops, the radio does not stay on the air.
- The bridge also releases PTT if the phone sends none for 0.8 s.
- A transmission lasts at most 3 minutes (the radio's own TOT applies as well). Release and
  press PTT again to go on.
- The page is protected by a password. **Never open it to the internet without one.**
- TX power, calibration and PA settings are unchanged; PTT goes through the radio's normal
  transmit screen.
- Remote transmitting is for licensed amateurs only, following their country's rules for
  remote operation.

## Setup (short)
1. Flash All Mode v2.0 to the radio.
2. Install Python 3 on the PC (tick "Add Python to PATH").
3. Plug the radio into the PC with the programming cable. Close the CPS: only one program
   can use the radio's port.
4. Double-click **START.cmd**. It installs the packages and asks for two passwords:
   full control (at least 10 characters) and an optional listen-only password.
   The radio's screen shows "USB link on".
5. Open the page from the phone:
   - **With Tailscale (recommended):** run `tailscale serve --bg 8080` on the PC once and
     open the `https://pc-name.xxxx.ts.net` address. Talking needs this https address.
   - **At home without Tailscale (listening only):** `http://<the PC's IPv4 address>:8080`
     (see `ipconfig`). Allow Python through the Windows firewall for private networks.

Without START.cmd: `pip install pyserial aiohttp` and `python bridge.py --password YOUR_PASSWORD`.

## Settings
- **Microphone** slider: TX audio level. Set it on low power while listening on another radio.
- **Speaker** slider: the volume on the phone.
- `--screen-interval 0.4`: screen refresh in seconds. 1.0 is fine on mobile data.
- `--port COM5`: if the port is not found by itself.

## QMX+ HF (QRP Labs QMX / QMX+)
If a QMX is connected by USB, the bridge finds it (CAT port and USB sound card); use it from
the **QMX+ HF** tab at the top of the page. It needs `pip install numpy sounddevice`
(START.cmd installs them).
- **Waterfall:** the QMX is put in IQ mode (CAT `Q91;`) and a 48 kHz wide spectrum and
  waterfall are shown. Tap a signal to tune there. The red line is the radio's frequency,
  the blue shade the band you hear. Because of the QMX's 12 kHz IF, the radio's frequency
  sits 12 kHz from the right edge, not in the middle (measured: IQ centre = radio
  frequency − 12 kHz, the same in LSB and USB).
- **Listening:** USB / LSB / CW / AM are demodulated in the bridge and sent to the phone.
- **Talking (SSB):** LSB / USB only. On PUSH TO TALK (or volume down in the app) the bridge
  turns IQ mode off, sets the SSB audio source to USB (`SS0;`), sends the microphone audio
  to the QMX sound card and sends `TX;`. On release: `RX;`, and the audio source and IQ mode
  go back. The waterfall stops while transmitting. TX ends if PTT is not refreshed for
  0.8 s; at most 3 minutes.
- When the bridge closes (closing its window too), the QMX is put back to receive and IQ
  mode is restored, so programs like WSJT-X work normally. While WSJT-X has the CAT port,
  the bridge cannot reach the QMX.
- Make the first transmission into a dummy load or on low power, listening on another
  receiver; set the level with the **Microphone** slider.
- With the SSB audio source set to **Auto** in the QMX menu, the bridge does not have to
  change it for each transmission.
- `--qmx-port COM7` if the port is not found; `--no-qmx` turns QMX support off.

## Android app (PTT on the volume key)
A phone's browser does not hand the volume keys to the page. `TA8BMO-Link.apk` opens the
same page in an app and **makes volume down the PTT**: transmit while held, receive when
released. The volume does not change. The on-screen PUSH TO TALK keeps working.
- Install: copy the APK to the phone and open it; allow "install from unknown sources" once.
- On first start it asks for the Link address (https). Use the back key menu to change the
  address or reload the page.
- It asks for the microphone on the first PUSH TO TALK. If the app goes to the background,
  PTT is released. The screen stays on while the app is open.
- Build: `android/build.sh` (no Gradle; needs JDK 17 and the Android SDK platform 34 and
  build-tools 34.0.0). The signing key is kept outside the repository; updates must be
  signed with the same key.

## Stability
- The PC does not go to sleep while the bridge runs (the screen may turn off). Sleep would
  cut the USB, Tailscale and the bridge at once. A laptop still sleeps when its lid is closed.
- If nothing comes from the radio for 2.5 s, the bridge says HELLO again. After 15 s with
  no answer it closes and reopens the port. The phone shows "waiting for radio".
- The bridge sends the page a message at least every 2 s. If the page hears nothing for
  7 s (network change, dead connection), it reconnects by itself.
- Everything is also written, with the time, to `link_log.txt` next to bridge.py (it becomes
  `link_log_old.txt` at 5 MB). If Python crashes, where it crashed is written there too.
  Do not share this file publicly: it lists the addresses that logged in.
- START.cmd restarts the bridge after every exit, except wrong settings (exit code 2:
  short password and so on).
- If the USB drops while the radio transmits (Windows "USB device not recognised",
  Code 10/43), the cause is RF: see "Use an outdoor antenna" above.

## Protocol (for developers)
Frame: `0xA5, type, length, data…, sum` (sum = type + length + data bytes, 8 bit). The first
frame must be HELLO (0x10); before it, the port belongs to the CPS. Details are in the
comment at the top of `application/source/functions/link.c`.

| Direction | Type | Data |
|---|---|---|
| PC→radio | 0x01 audio | µ-law, 8 kHz |
| | 0x02 PTT | [1/0], at least once a second while held |
| | 0x03 key | [code][SK1=1, SK2=2, Orange=4][time/10 ms] |
| | 0x04 knob | [signed step] |
| | 0x05 frequency | u32 LE, 10 Hz units |
| | 0x06 screen request · 0x07 ping · 0x08 end · 0x10 HELLO | |
| Radio→PC | 0x81 audio | µ-law, 8 kHz |
| | 0x82 status | flags, RSSI, RX/TX frequency, battery, buffer, channel name, menu |
| | 0x83 screen | [no][start pixel u16][flags] + [count, colour high byte, colour low byte]… |
| | 0x90 HELLO | [version][1 = 10W Plus] |
