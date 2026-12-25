# Earlier versions

The newest version is described in the [README](https://github.com/TA8BMO/OpenGD77-TA8BMO#whats-new-in-v21) and on the [Releases](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases) page.

## v2.0.6

- **Polish and Italian menus**: nine menu languages in total. Native speakers: corrections are welcome in an issue.
- **Baofeng DM-1701 / Retevis RT84, in trial**: a file in all nine languages, in the web loader's list.
- **Microphone gain per digital mode**: P25, YSF, NXDN, M17 and D-STAR each keep their own mic level, also after a power cycle.
- **Fixes**: no more Turkish text in the other languages (#31, #32), the D-STAR reflector stays on its channel (#31),
  two likely causes of the A/B DMR+FM problem (#33), the real version on the info page (#1), and a GPS warning
  in the Web CPS CSV import (#27).

## v2.0.5

- DMR talkgroup saved per channel; the `#` key changes the selected channel's TG
- APRS: no packet sound from the speaker when sending; optional silent APRS receive with a short beep
- D-STAR transmit audio less harsh
- M17: the caller shown can update from the stream; Codec2 routines adapted from Codec2-mod
- YSF: VW transmit can be chosen next to DN
- DMR Digital Monitor and automatic colour-code scan reworked
- New installs start with A/B on and the dark screen. Existing settings are not changed

## v2.0.4

- **D-STAR transmit audio:** hissing sounds such as "s" and "sh" went out much too loud
- **A/B with DMR and a hotspot:** less of the beginning of a call is lost
- **Receive from 360 MHz:** 360-380 MHz is **receive only**. The radio does not transmit there, whatever the settings
- **NXDN Frk:** a negative value no longer changes the menu look
- **More free space** in the radio for future features

## v2.0.3

- **D-STAR audio:** the receiver now fits the signal a repeater or hotspot sends (BT 0.35)
- **Zone and VFO scan:** the scan resumes on its timer after a call again
- **YSF (C4FM):** receives voice in **VW** (full rate) too; callsign sent the way Yaesu radios expect in DN
- **DMR finder:** shows calls on both timeslots one after another, and private calls too
- **D-STAR targets VIS ON and VIS OFF**
- **Web CPS:** delete many records at once with undo; find invalid frequencies and DMR IDs; D-STAR repeater callsign

## v2.0.2

- **M17:** the receiver needs about 40% less of the processor; a lost voice frame fades out
- **D-STAR repeaters:** new setting **DST Rptr** (main menu > Radio > Digital Modes)
- **Timeslot:** one set by hand with the * key no longer carries over to other channels
- **VFO:** VFO A and VFO B each keep their own mode
- **Power:** also in main menu > Radio > Radio options. SK2 + Up/Down still works
- **Web CPS:** zone fixes; old 16-channel zones are converted

## v2.0.1

- **M17:** voice decoding needs far less processor time and can no longer lock up the radio
- **Voice prompts:** menu names without a recording are silent instead of playing a wrong sound
- **Safe Pwr-On:** the radio shows "Hold SK1 at start" before it switches off again

## v2.0

- **All Mode:** P25, YSF, NXDN, M17 and D-STAR next to DMR and FM, set per channel
- **A/B dual watch**, **new look** (Keypad, Dial, Scale), **band scope**, **Near Signal**, **Link**
- **One menu language per file**, picked in the web loader. Changing the language keeps your channels
- **APRS:** a separate TX frequency for beacons, also from DMR channels

Everything from v1.2 is still there: 5-Tone ANI and selective call, DTMF, Morse,
APRS receive and messages, RX recorder, fox hunt, repeater tone test, the built-in manual.
