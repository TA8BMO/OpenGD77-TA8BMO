# TA8BMO All Mode: firmware source, v2.1

The source of the [TA8BMO All Mode](https://github.com/TA8BMO/OpenGD77-TA8BMO) firmware for the TYT MD-UV380 / MD-UV390
(5W and 10W Plus), Retevis RT3S, Baofeng DM-1701 / Retevis RT84 and TYT MD-2017 / Retevis RT-82 (source only). It is based on
[OpenGD77](https://www.opengd77.com); OpenGD77's own readme is [README-OpenGD77.md](README-OpenGD77.md).

**You only want to use the firmware? Do not build it.** Take the ready files with the
[web loader](https://ta8bmo.github.io/OpenGD77-TA8BMO/yukleyici.html).

## What is in it, and what is not

| | This source | Official release |
|---|---|---|
| FM, DMR, P25, YSF, NXDN, M17 | yes | yes |
| ALL mode, A/B, APRS, SSTV, DMR SMS, spectrum, fox hunt, Link | yes | yes |
| **D-STAR** | **no** | **yes** |

D-STAR is only in the official releases. In a firmware built from this source its menu entries are there, but the mode
does not start, and the mode cycle goes from M17 to ALL.

The AMBE codec that DMR, YSF and NXDN voice need is not in the source either, as in OpenGD77: the firmware loader adds it
from the manufacturer's firmware.

## Building

You need the GNU Arm Embedded toolchain (`arm-none-eabi-gcc`; 14.3 from STM32CubeIDE is what the releases use) and GNU make
in the PATH, and bash (on Windows: Git Bash).

```
./prepare
cd MDUV380_firmware/MDUV380_10W_PLUS_FW     # or MDUV380_FW (5W, RT3S), DM1701_FW (DM-1701, RT84),
                                            # MD2017_FW (MD-2017, RT-82)
make all
```

`make` without `all` builds nothing. The result is `OpenMDUV380.bin` (`OpenDM1701.bin`, `OpenMD2017.bin`). The menus are Turkish unless
`application/include/user_interface/languageBuild.h` says otherwise, for example English:

```
#define LANGUAGE_BUILD_ONLY 0
```

(0 EN, 1 TR, 2 ES, 3 RU, 4 DE, 5 FR, 6 PT, 7 PL, 8 IT)

A firmware you build yourself is your own responsibility: back up the radio first, and use a dummy load for the first
transmission.

## TYT MD-2017 / Retevis RT-82

`MDUV380_firmware/MD2017_FW` builds `OpenMD2017.bin`; in STM32CubeIDE it is the build configuration **MD2017_FW**. What
differs from the MD-UV380 is behind `PLATFORM_MD2017`. The hardware details come from OpenGD77 for the MD-2017 (2024-09-08):

- pins, I2C1 for the AT1846S, battery measurement, internal/external speaker switch, speaker switch during flash writes
- the PA's band switch works the other way round: `radioSelectPABand()` is the only place that sets it, for all modes
- power levels, the use of the factory calibration, S-meter and squelch values
- the second AT1846S is set up and turned off: there is one receiver, as on the other radios
- the volume knob is in the audio path: no volume display, no brightness with SK1 and the knob
- trackball (off by default: Options > General), its button is SK1; the lower side button is SK2, the top one Orange
- a keypad scan that checks each key in both directions, as the lines shared with the display can read as pressed

While the receive recorder writes to the flash, the internal speaker is switched away for a moment.

## License: you may use it, but the credit stays

- The parts written by TA8BMO: **[LICENSE-TA8BMO.txt](LICENSE-TA8BMO.txt)**
- OpenGD77: [license.txt](license.txt)
- RadioFoundry (MIT), mbelib (ISC), Codec2 (LGPL 2.1) and the others:
  [THIRD_PARTY_LICENSES.txt](../flasher/THIRD_PARTY_LICENSES.txt) and the headers of the files

In short, for the TA8BMO parts:

1. **Credit:** the Credits screen, the README and the download page of your firmware show
   `Based on TA8BMO All Mode - github.com/TA8BMO/OpenGD77-TA8BMO`. That holds for a single copied mode or screen too.
2. **Share alike:** if you give out a binary, you also publish your changed source under the same license.
3. **Your version has its own name**, not TA8BMO's, and says that it was changed.
4. **No commercial use.** Because of this, which comes from OpenGD77's license, it is "source available" and not
   "open source" in the strict sense.

The license text is what counts, not this summary.
