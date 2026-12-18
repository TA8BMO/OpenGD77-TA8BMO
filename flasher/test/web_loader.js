// Runs the web page's own ciphers.js, image.js and dfu.js against the same fake DFU
// device as reference_loader.py, so both transfer logs and images can be diffed.
//
// usage: node web_loader.js <firmware.bin> <donor.bin> <10W|5W|DM1701> <out_image.bin> <out_log.txt>

const fs = require('fs');
const path = require('path');
const vm = require('vm');
const crypto = require('crypto');

const [firmwarePath, donorPath, model, outImage, outLog] = process.argv.slice(2);
const short = data => crypto.createHash('sha256').update(data).digest('hex').slice(0, 16);

class FakeUsbDevice {
  constructor() {
    this.manufacturerName = 'AnyRoad Technology';
    this.log = [];
    this.chunks = [];
    this.pending = [];
  }
  async open() {}
  async selectConfiguration() {}
  async claimInterface() {}
  async close() {}
  async controlTransferIn(setup, length) {
    const state = this.pending.length ? this.pending.shift() : 0x02;
    this.log.push(`IN  req=${setup.request} val=${setup.value} idx=${setup.index} len=${length} -> state ${state}`);
    return { status: 'ok', data: new DataView(new Uint8Array([0, 0, 0, 0, state, 0]).buffer) };
  }
  async controlTransferOut(setup, data) {
    const bytes = Buffer.from(data ? data.buffer.slice(data.byteOffset, data.byteOffset + data.byteLength) : []);
    this.log.push(`OUT req=${setup.request} val=${setup.value} idx=${setup.index} len=${bytes.length} sha256=${short(bytes)}`);
    if (setup.request === 1) {
      this.pending = [0x04, 0x05];
      if (setup.value >= 2) this.chunks.push(bytes);
    }
    return { status: 'ok', bytesWritten: bytes.length };
  }
}

const context = vm.createContext({ crypto: crypto.webcrypto, setTimeout, console });
for (const file of ['ciphers.js', 'image.js', 'dfu.js']) {
  vm.runInContext(fs.readFileSync(path.join(__dirname, '..', file), 'utf8'), context, { filename: file });
}

(async () => {
  context.fw = new Uint8Array(fs.readFileSync(firmwarePath));
  context.donor = new Uint8Array(fs.readFileSync(donorPath));
  context.model = model;
  context.device = new FakeUsbDevice();

  const image = await vm.runInContext(`(async () => {
    await checkDonor(donor);
    checkFirmware(fw, model);
    const image = buildImage(fw, donor, model);
    const dfu = new TytDfu(device);
    await dfu.open();
    await dfu.flash(image, () => {});
    return image;
  })()`, context);

  const written = Buffer.concat(context.device.chunks);
  if (!written.equals(Buffer.from(image))) throw new Error('bytes sent over DFU differ from the dry-run image');
  fs.writeFileSync(outImage, written);
  fs.writeFileSync(outLog, context.device.log.join('\n') + '\n');
  console.log(`image ${written.length} bytes, sha256 ${crypto.createHash('sha256').update(written).digest('hex')}, ${context.device.log.length} transfers`);
})().catch(e => { console.error('FAILED:', e.code || '', e.message); process.exit(1); });
