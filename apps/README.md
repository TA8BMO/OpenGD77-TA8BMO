# TA8BMO for Windows and TA8BMO Link for Android: source code

The PC program puts the radio on your phone, edits channels, loads firmware and works as a receive-only APRS iGate. The Android app is its companion.
Ready-made files are on the [releases page](https://github.com/TA8BMO/OpenGD77-TA8BMO/releases/latest). The source of the radio firmware v2.x is not here.

| Folder | What it is |
|---|---|
| `kaynak` | the PC program (Python) and its pages (`web`) |
| `kopru` | the bridge between the radio's USB port and the pages |
| `android` | the Android app (Java, built without Gradle) |
| `test` | tests with a stand-in radio; nothing in them transmits |
| `lisanslar` | licences of the software of others inside the program |

## Running and building (Windows, Python 3.12 or newer)

```
python -m venv ortam
ortam\Scripts\pip install -r requirements.txt
```

1. Android app: set `ANDROID_SDK` and `JAVA_HOME`, then in Git Bash `bash android/build.sh ../kaynak/web/TA8BMO-Link.apk`. It is signed with a key of your own, made on the first run.
2. Tunnel: download `cloudflared` for Windows from [its releases](https://github.com/cloudflare/cloudflared/releases), pack it with Python's `lzma` module as `kaynak/cloudflared.xz`, and put the SHA-256 of the unpacked exe in `kaynak/cloudflared.xz.sha256`.
3. `ortam\Scripts\python yap.py` makes `dagit/TA8BMO.exe`.

Updates are signed. The private keys are not in this repository, so a program you build yourself takes updates only from the original project unless you change `kaynak/anahtar.py` and the addresses in `kaynak/guncelle.py`.

## Licence

Copyright (C) 2026 TA8BMO. [GPL-3.0-or-later](LICENSE) with the additional terms in [NOTICE](NOTICE): **keep the author's name in the source and in the About or Credits screen of anything based on this**, say that your version is changed, and do not use the name TA8BMO for it.
These terms are for this `apps` folder only. Transmitting needs an amateur radio licence.
