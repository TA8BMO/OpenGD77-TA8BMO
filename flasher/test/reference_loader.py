#!/usr/bin/env python3
# Runs the official OpenGD77 STM32 loader against a fake DFU device (no radio needed)
# and records every USB control transfer plus the image bytes it would write.
#
# usage: python -I reference_loader.py <loader.py> <firmware.bin> <donor.bin> <out_image.bin> <out_log.txt> [10W|DM1701]

import hashlib
import importlib.util
import sys
import types


class FakeDfuDevice:
    """Answers GETSTATUS with dfuDNBUSY then dfuDNLOAD-IDLE after each DNLOAD, dfuIDLE otherwise."""

    def __init__(self):
        self.log = []
        self.image = bytearray()
        self.pending = []

    def set_configuration(self):
        pass

    def configurations(self):
        return []

    def ctrl_transfer(self, bmRequestType, bRequest, wValue=0, wIndex=0, data_or_length=None, timeout=None):
        if bmRequestType == 0xA1:
            state = self.pending.pop(0) if self.pending else 0x02
            self.log.append("IN  req=%d val=%d idx=%d len=%d -> state %d" % (bRequest, wValue, wIndex, data_or_length, state))
            return [0, 0, 0, 0, state, 0]
        data = bytes(data_or_length or b"")
        self.log.append("OUT req=%d val=%d idx=%d len=%d sha256=%s" % (
            bRequest, wValue, wIndex, len(data), hashlib.sha256(data).hexdigest()[:16]))
        if bRequest == 1:
            self.pending = [0x04, 0x05]
            if wValue >= 2:
                self.image += data
        return len(data)


def main(loader_path, firmware, donor, out_image, out_log, platform="10W"):
    dev = FakeDfuDevice()

    usb = types.ModuleType("usb")
    usb.core = types.ModuleType("usb.core")
    usb.util = types.ModuleType("usb.util")
    usb.core.find = lambda *a, **k: [dev]
    usb.util.get_string = lambda dev, index: ""
    usb.util.claim_interface = lambda dev, intf: None
    usb.util.dispose_resources = lambda dev: None
    sys.modules.update({"usb": usb, "usb.core": usb.core, "usb.util": usb.util})

    spec = importlib.util.spec_from_file_location("loader", loader_path)
    loader = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(loader)
    loader.time.sleep = lambda s: None
    loader.config = {"GLOBAL": {"SourceSTM32Firmware": donor}}

    getattr(loader, "init")()
    platform = loader.FWPlatformOutput.DM_1701 if platform == "DM1701" else loader.FWPlatformOutput.MD_UV380
    loader.patch_and_download_firmware(firmware, None, platform)

    with open(out_image, "wb") as f:
        f.write(dev.image)
    with open(out_log, "w", newline="\n") as f:
        f.write("\n".join(dev.log) + "\n")
    print("image %d bytes, sha256 %s, %d transfers" % (len(dev.image), hashlib.sha256(dev.image).hexdigest(), len(dev.log)))


if __name__ == "__main__":
    main(*sys.argv[1:7])
