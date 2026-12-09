#!/usr/bin/env python3
# Copyright (C) 2026 TA8BMO
#
# All Mode, phase 1: generates the fixed 4FSK test transmissions that the
# radio sends through the HR-C6000 physical layer mode (allModeTest.c).
#
# Output: application/source/functions/allModeTestFrames.c (const tables).
# The bit streams are packed four symbols per byte, first symbol in bits 7-6,
# with the dibit-to-symbol mapping that DMR, YSF, P25 and M17 share
# (01 -> +3, 00 -> +1, 10 -> -1, 11 -> -3), which is what the HR-C6000 puts
# on air from its TX RAM.
#
# The protocol constants (sync words, FICH/CSD layout, Golay(24,12) code,
# CRC polynomials, convolutional code, puncture patterns, interleavers,
# whitening/randomizer sequences) are the published YSF and M17 air
# interface definitions. This file is our own implementation of them.
#
# Usage: python gen_test_frames.py [CALLSIGN]

import os
import sys

CALLSIGN = (sys.argv[1] if len(sys.argv) > 1 else "TA8BMO").upper()

IDLE_BYTE = 0x77            # +3 -3 +3 -3 ... (the M17 pre-LSF preamble pattern)


def bytes_to_bits(data):
    return [(b >> (7 - i)) & 1 for b in data for i in range(8)]


def bits_to_bytes(bits):
    assert len(bits) % 8 == 0
    return bytes(sum(bits[i + j] << (7 - j) for j in range(8)) for i in range(0, len(bits), 8))


# ---------------------------------------------------------------- shared FEC

# Golay(24,12): codeword = data << 12 | parity; parity of a single data bit i
GOLAY_PARITY = [0x8EB, 0x93E, 0xA97, 0xDC6, 0x367, 0x6CD, 0xD99, 0x3DA, 0x7B4, 0xF68, 0x63B, 0xC75]


def golay24_encode(data12):
    parity = 0
    for i in range(12):
        if data12 & (1 << i):
            parity ^= GOLAY_PARITY[i]
    return (data12 << 12) | parity


def conv_encode(bits, flush):
    """Rate 1/2, K=5, G1 = 1 + D^3 + D^4, G2 = 1 + D + D^2 + D^4 (YSF and M17)."""
    d1 = d2 = d3 = d4 = 0
    out = []
    for b in list(bits) + [0] * flush:
        g1 = b ^ d3 ^ d4
        g2 = b ^ d1 ^ d2 ^ d4
        d4, d3, d2, d1 = d3, d2, d1, b
        out += [g1, g2]
    return out


def puncture(bits, pattern):
    return [b for i, b in enumerate(bits) if pattern[i % len(pattern)]]


# ---------------------------------------------------------------- YSF

YSF_SYNC = bytes([0xD4, 0x71, 0xC9, 0x63, 0x4D])
YSF_WHITENING = bytes([0x93, 0xD7, 0x51, 0x21, 0x9C, 0x2F, 0x6C, 0xD0, 0xEF, 0x0F,
                       0xF8, 0x3D, 0xF1, 0x73, 0x20, 0x94, 0xED, 0x1E, 0x7C, 0xD8])
YSF_FI_HEADER = 0
YSF_FI_TERMINATOR = 2
YSF_DT_VD_MODE2 = 2


def crc_ccitt_ysf(data):
    """CRC-16/CCITT (0x1021), init 0, inverted; stored high byte first."""
    crc = 0
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) if crc & 0x8000 else (crc << 1)
            crc &= 0xFFFF
    return (~crc) & 0xFFFF


def ysf_dibit_interleave(n_dibits, rows):
    # dibit i goes to dibit position (i % rows) * 20 + i // rows (20 columns)
    return [((i % rows) * 20 + i // rows) * 2 for i in range(n_dibits)]


def ysf_fich(fi):
    f = [0] * 4
    f[0] = (fi << 6) | (2 << 4) | (0 << 2) | 0      # FI, CS=2, CM=group(CQ), BN=0
    f[1] = (0 << 6) | (0 << 3) | 7                   # BT=0, FN=0, FT=7
    f[2] = (0 << 6) | (0 << 3) | (0 << 2) | YSF_DT_VD_MODE2   # Dev=0, MR=direct, VoIP=0, DT
    f[3] = 0                                         # SQL off, DG-ID 0
    crc = crc_ccitt_ysf(f)
    f += [crc >> 8, crc & 0xFF]
    words = [(f[0] << 4) | (f[1] >> 4), ((f[1] & 0x0F) << 8) | f[2],
             (f[3] << 4) | (f[4] >> 4), ((f[4] & 0x0F) << 8) | f[5]]
    bits = []
    for w in words:
        bits += [(golay24_encode(w) >> (23 - i)) & 1 for i in range(24)]
    bits += [0] * 4                                   # 100 bits into the encoder
    conv = conv_encode(bits, 0)                       # 200 bits
    out = [0] * 200
    for i, n in enumerate(ysf_dibit_interleave(100, 5)):
        out[n] = conv[2 * i]
        out[n + 1] = conv[2 * i + 1]
    return out


def ysf_csd_block(text20):
    data = bytearray(a ^ b for a, b in zip(text20, YSF_WHITENING))
    crc = crc_ccitt_ysf(data)
    data += bytes([crc >> 8, crc & 0xFF, 0x00])       # 22 bytes + 4 zero (tail) bits used
    bits = bytes_to_bits(data)[:180]
    conv = conv_encode(bits, 0)                       # 360 bits
    out = [0] * 360
    for i, n in enumerate(ysf_dibit_interleave(180, 9)):
        out[n] = conv[2 * i]
        out[n + 1] = conv[2 * i + 1]
    return out


def ysf_frame(fi, src):
    csd1 = ("*" * 10 + src.ljust(10)[:10]).encode("ascii")   # dest (group) + source
    csd2 = (" " * 20).encode("ascii")                         # downlink + uplink
    d1 = ysf_csd_block(csd1)
    d2 = ysf_csd_block(csd2)
    payload = []
    for i in range(5):                                # 5 x (72 bits CSD1 part + 72 bits CSD2 part)
        payload += d1[72 * i:72 * (i + 1)] + d2[72 * i:72 * (i + 1)]
    bits = bytes_to_bits(YSF_SYNC) + ysf_fich(fi) + payload
    assert len(bits) == 960
    return bits_to_bytes(bits)


def ysf_test_stream(src):
    hc = ysf_frame(YSF_FI_HEADER, src)
    tc = ysf_frame(YSF_FI_TERMINATOR, src)
    return bytes([IDLE_BYTE]) * 36 + hc * 3 + tc * 2


# ---------------------------------------------------------------- M17

M17_SYNC_LSF = 0x55F7
M17_SYNC_STR = 0xFF5D
M17_EOT = 0x555D
M17_P1 = [1] + [1, 0, 1, 1] * 15
M17_P2 = [1] * 11 + [0]
M17_RAND = bytes([0xD6, 0xB5, 0xE2, 0x30, 0x82, 0xFF, 0x84, 0x62, 0xBA, 0x4E, 0x96, 0x90, 0xD8, 0x98, 0xDD, 0x5D,
                  0x0C, 0xC8, 0x52, 0x43, 0x91, 0x1D, 0xF8, 0x6E, 0x68, 0x2F, 0x35, 0xDA, 0x14, 0xEA, 0xCD, 0x76,
                  0x19, 0x8D, 0xD5, 0x80, 0xD1, 0x33, 0x87, 0x13, 0x57, 0x18, 0x2D, 0x29, 0x78, 0xC3])
M17_CODEC2_3200_SILENCE = bytes([0x01, 0x00, 0x09, 0x43, 0x9C, 0xE4, 0x21, 0x08])
M17_TYPE_STREAM_VOICE = 0x0005                        # stream, voice (Codec2 3200), no encryption, CAN 0
M17_STREAM_FRAMES = 25                                # 1 s of silence


def m17_crc(data):
    crc = 0xFFFF
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc <<= 1
            if crc & 0x10000:
                crc = (crc ^ 0x5935) & 0xFFFF
    return crc & 0xFFFF


def m17_callsign(cs):
    if cs == "@ALL":
        return bytes([0xFF] * 6)
    charmap = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-/."
    v = 0
    for c in reversed(cs):
        v = v * 40 + max(charmap.find(c), 0)
    return v.to_bytes(6, "big")


def m17_lsf(src):
    lsf = m17_callsign("@ALL") + m17_callsign(src) + M17_TYPE_STREAM_VOICE.to_bytes(2, "big") + bytes(14)
    return lsf + m17_crc(lsf).to_bytes(2, "big")


def m17_interleave_randomize(bits368):
    assert len(bits368) == 368
    rnd = bytes_to_bits(M17_RAND)
    return [bits368[(45 * i + 92 * i * i) % 368] ^ rnd[i] for i in range(368)]


def m17_frame(sync, bits368):
    return bits_to_bytes([(sync >> (15 - i)) & 1 for i in range(16)] + m17_interleave_randomize(bits368))


def m17_test_stream(src):
    lsf = m17_lsf(src)
    out = bytes([IDLE_BYTE]) * 48                                    # pre-LSF preamble, 40 ms
    out += m17_frame(M17_SYNC_LSF, puncture(conv_encode(bytes_to_bits(lsf), 4), M17_P1))
    for fn in range(M17_STREAM_FRAMES):
        cnt = fn % 6
        lich = bytearray(lsf[5 * cnt:5 * cnt + 5]) + bytes([cnt << 5])
        words = [(lich[0] << 4) | (lich[1] >> 4), ((lich[1] & 0x0F) << 8) | lich[2],
                 (lich[3] << 4) | (lich[4] >> 4), ((lich[4] & 0x0F) << 8) | lich[5]]
        lich_bits = []
        for w in words:
            lich_bits += [(golay24_encode(w) >> (23 - i)) & 1 for i in range(24)]
        fnv = fn | (0x8000 if fn == M17_STREAM_FRAMES - 1 else 0)
        data = fnv.to_bytes(2, "big") + M17_CODEC2_3200_SILENCE * 2
        conv = puncture(conv_encode(bytes_to_bits(data), 4), M17_P2)
        assert len(conv) == 272
        out += m17_frame(M17_SYNC_STR, lich_bits + conv)
    out += M17_EOT.to_bytes(2, "big") * 24                           # EOT marker, 40 ms
    return out


# ---------------------------------------------------------------- output

def c_array(name, data):
    lines = ["const uint8_t %s[%d] __attribute__((section(\".hiconst\"))) = {" % (name, len(data))]
    for i in range(0, len(data), 16):
        lines.append("\t" + ", ".join("0x%02X" % b for b in data[i:i + 16]) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    ysf = ysf_test_stream(CALLSIGN)
    m17 = m17_test_stream(CALLSIGN)
    here = os.path.dirname(os.path.abspath(__file__))
    out_path = os.path.normpath(os.path.join(here, "..", "..", "application", "source", "functions",
                                             "allModeTestFrames.c"))
    with open(out_path, "w", newline="\n") as f:
        f.write("/*\n * Copyright (C) 2026 TA8BMO\n *\n"
                " * GENERATED by tools/allmode/gen_test_frames.py - do not edit by hand.\n"
                " * Fixed 4FSK test transmissions for allModeTest.c (callsign %s).\n"
                " * Four symbols per byte, first symbol in bits 7-6, DMR dibit mapping.\n */\n\n" % CALLSIGN)
        f.write("#include \"functions/allModeTest.h\"\n\n")
        f.write("// YSF: idle, three DN headers (HC), two terminators (TC)\n")
        f.write(c_array("allModeTestYsfStream", ysf) + "\n\n")
        f.write("// M17: preamble, LSF, %d stream frames of Codec2 3200 silence, EOT\n" % M17_STREAM_FRAMES)
        f.write(c_array("allModeTestM17Stream", m17) + "\n")
    print("wrote %s: YSF %d bytes, M17 %d bytes" % (out_path, len(ysf), len(m17)))


if __name__ == "__main__":
    main()
