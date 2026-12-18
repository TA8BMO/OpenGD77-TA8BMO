// Builds the image the TYT bootloader expects, step for step as
// patch_and_download_firmware() in opengd77_stm32_firmware_loader.py does it:
//   1. copy the AMBE codec section out of the MD-9600 donor and decrypt it,
//   2. drop it into the OpenGD77 image at 0x6937C,
//   3. XOR the whole image with the MD-UV380 bootloader key,
//   4. pad to whole 1024-byte DFU blocks with 0xFF.

const DONOR_NAME = 'MD9600-CSV(2571V5)-V26.45.bin';
const DONOR_SHA256 = 'd8a653307222e576ee416ab6d4704d14758fa71c1b0e826ffd840f26266cf11f';
const DONOR_CODEC_OFFSET = 0xC2C7C;
const CODEC_LENGTH = 0x48BB0;
const CODEC_DEST = 0x6937C;
const BLOCK_SIZE = 1024;

// Flash sectors written by the loader: [address, size].
const SECTORS = [
  [0x0800C000, 0x04000],
  [0x08010000, 0x10000],
  [0x08020000, 0x20000],
  [0x08040000, 0x20000],
  [0x08060000, 0x20000],
  [0x08080000, 0x20000],
  [0x080A0000, 0x20000],
  [0x080C0000, 0x20000],
  [0x080E0000, 0x20000],
  [0x08100000, 0x20000]
];
const FLASH_CAPACITY = SECTORS.reduce((sum, s) => sum + s[1], 0);

// "OutSecurityBin" header of TYT's own firmware files.
const OFFICIAL_HEADER = [0x4F, 0x75, 0x74, 0x53, 0x65, 0x63, 0x75, 0x72, 0x69, 0x74, 0x79, 0x42, 0x69, 0x6E, 0x00, 0x00];

// Text each build carries in its model name, used to stop a 5W file going onto a 10W radio and back.
const MODEL_MARKERS = {
  '10W': 'OpenMDUV380Plus 10W Transceiver',
  '5W': 'OpenMDUV380 Transceiver',
  'DM1701': 'OpenDM1701 Transceiver'
};

class ImageError extends Error {
  constructor(code) {
    super(code);
    this.code = code;
  }
}

async function sha256Hex(bytes) {
  const digest = await crypto.subtle.digest('SHA-256', bytes);
  return Array.from(new Uint8Array(digest), b => b.toString(16).padStart(2, '0')).join('');
}

function containsAscii(bytes, text) {
  const needle = Array.from(text, c => c.charCodeAt(0));
  const last = bytes.length - needle.length;
  outer: for (let i = 0; i <= last; i++) {
    for (let j = 0; j < needle.length; j++) {
      if (bytes[i + j] !== needle[j]) continue outer;
    }
    return true;
  }
  return false;
}

async function checkDonor(donor) {
  if ((await sha256Hex(donor)) !== DONOR_SHA256) throw new ImageError('donorHash');
}

// Throws unless the file is an OpenGD77 image for the chosen model.
function checkFirmware(fw, model) {
  if (OFFICIAL_HEADER.every((b, i) => fw[i] === b)) throw new ImageError('officialFirmware');
  if (fw.length < CODEC_DEST + CODEC_LENGTH) throw new ImageError('firmwareTooSmall');
  if (fw.length > FLASH_CAPACITY) throw new ImageError('firmwareTooLarge');

  if (model === 'DM1701') {
    if (!containsAscii(fw, MODEL_MARKERS['DM1701'])) throw new ImageError('modelMismatch');
    return;
  }
  const is10W = containsAscii(fw, MODEL_MARKERS['10W']);
  const is5W = !is10W && containsAscii(fw, MODEL_MARKERS['5W']);
  if (model === '10W' ? !is10W : !is5W) throw new ImageError('modelMismatch');
}

// Returns the encrypted, block-padded bytes, exactly what goes over DFU.
// The Baofeng DM-1701 uses its own key table; the other two models share one.
function buildImage(fw, donor, model) {
  const cipher = model === 'DM1701' ? DM1701_ENCODE_CIPHER : MDUV380_ENCODE_CIPHER;
  const out = new Uint8Array(Math.ceil(fw.length / BLOCK_SIZE) * BLOCK_SIZE).fill(0xFF);
  out.set(fw);

  const keyShift = CODEC_DEST % BLOCK_SIZE;
  for (let j = 0; j < CODEC_LENGTH; j++) {
    out[CODEC_DEST + j] = donor[DONOR_CODEC_OFFSET + j] ^ MD9600_ENCODE_CIPHER[(j + keyShift) % BLOCK_SIZE];
  }

  // The padding stays 0xFF: the loader pads after encrypting.
  for (let j = 0; j < fw.length; j++) {
    out[j] ^= cipher[j % BLOCK_SIZE];
  }
  return out;
}
