// WebUSB port of the DFU conversation in opengd77_stm32_firmware_loader.py
// (init, wait_for_idle, send_custom_command, page_erase, set_address,
// write_firmware_data, exit_dfu). Commands and their order are kept as they are there.

const DFU_VID = 0x0483;
const DFU_PID = 0xDF11;
const TYT_BOOTLOADER_MANUFACTURER = 'AnyRoad Technology';

const DFU_DNLOAD = 1;
const DFU_GETSTATUS = 3;
const DFU_CLRSTATUS = 4;
const DFU_ABORT = 6;

const STATE_DFU_IDLE = 0x02;
const STATE_DOWNLOAD_BUSY = 0x04;
const STATE_DOWNLOAD_IDLE = 0x05;
const STATE_UPLOAD_IDLE = 0x09;

const sleep = ms => new Promise(resolve => setTimeout(resolve, ms));

class DfuError extends Error {
  constructor(code, detail) {
    super(detail ? `${code}: ${detail}` : code);
    this.code = code;
    this.detail = detail;
  }
}

class TytDfu {
  constructor(device) {
    this.device = device;
  }

  static async request() {
    return new TytDfu(await navigator.usb.requestDevice({ filters: [{ vendorId: DFU_VID, productId: DFU_PID }] }));
  }

  async open() {
    const dev = this.device;
    // Same VID:PID is used by the STM32 ROM bootloader; only the TYT one takes this image.
    if (dev.manufacturerName && dev.manufacturerName !== TYT_BOOTLOADER_MANUFACTURER) {
      throw new DfuError('notTytBootloader', dev.manufacturerName);
    }
    await dev.open();
    await dev.selectConfiguration(1);
    await dev.claimInterface(0);

    // ready tells the page the bootloader answered and is idle; no extra transfer is sent for it.
    this.ready = false;
    for (let attempt = 0; attempt < 4; attempt++) {
      const state = await this.getState();
      if (state === STATE_DFU_IDLE) {
        this.ready = true;
        break;
      }
      if (state === STATE_DOWNLOAD_IDLE || state === STATE_UPLOAD_IDLE) await this.abort();
      else await this.clearStatus();
    }
  }

  async close() {
    try { await this.device.close(); } catch (e) { /* already gone after reset */ }
  }

  dnload(block, data) {
    return this.device.controlTransferOut(
      { requestType: 'class', recipient: 'interface', request: DFU_DNLOAD, value: block, index: 0 }, data);
  }

  clearStatus() {
    return this.device.controlTransferOut(
      { requestType: 'class', recipient: 'interface', request: DFU_CLRSTATUS, value: 0, index: 0 });
  }

  abort() {
    return this.device.controlTransferOut(
      { requestType: 'class', recipient: 'interface', request: DFU_ABORT, value: 0, index: 0 });
  }

  // Returns bState, or null when the request fails (as get_status() returns None).
  async getState() {
    try {
      const res = await this.device.controlTransferIn(
        { requestType: 'class', recipient: 'interface', request: DFU_GETSTATUS, value: 0, index: 0 }, 6);
      if (res.status !== 'ok' || res.data.byteLength < 6) return null;
      return res.data.getUint8(4);
    } catch (e) {
      return null;
    }
  }

  async expectState(stage, expected) {
    const state = await this.getState();
    if (state !== expected) throw new DfuError('dfuFailed', `${stage} (state ${state})`);
  }

  async waitForIdle() {
    let state = await this.getState();
    // The loader loops forever here; give up instead of hanging the page.
    for (let tries = 0; state !== STATE_DFU_IDLE; tries++) {
      if (tries >= 50) throw new DfuError('dfuFailed', `wait for idle (state ${state})`);
      await this.clearStatus();
      state = await this.getState();
    }
  }

  async customCommand(a, b) {
    await this.dnload(0, new Uint8Array([a & 0xFF, b & 0xFF]));
    await this.getState();
    await sleep(100);
    await this.getState();
    await this.waitForIdle();
  }

  async addressCommand(stage, opcode, address) {
    const buf = new Uint8Array(5);
    buf[0] = opcode;
    new DataView(buf.buffer).setUint32(1, address, true);
    await this.dnload(0, buf);
    await this.expectState(stage, STATE_DOWNLOAD_BUSY);
    await this.expectState(stage, STATE_DOWNLOAD_IDLE);
  }

  async writeBlock(block, chunk) {
    await this.dnload(block, chunk);
    await this.expectState('write memory', STATE_DOWNLOAD_BUSY);
    await this.expectState('write memory', STATE_DOWNLOAD_IDLE);
  }

  // image: output of buildImage(). progress(phase, done, total).
  async flash(image, progress) {
    await this.waitForIdle();
    await this.customCommand(0x91, 0x01);
    await this.customCommand(0x91, 0x31);

    for (let i = 0; i < SECTORS.length; i++) {
      progress('erase', i, SECTORS.length);
      await this.addressCommand('erase', 0x41, SECTORS[i][0]);
    }
    progress('erase', SECTORS.length, SECTORS.length);

    const totalBlocks = image.length / BLOCK_SIZE;
    let offset = 0;
    // Like the loader, every sector gets its address command, even after the data has run out.
    for (const [address, size] of SECTORS) {
      await this.addressCommand('set address', 0x21, address);
      for (let written = 0, block = 2; written < size && offset < image.length; written += BLOCK_SIZE, block++) {
        await this.writeBlock(block, image.subarray(offset, offset + BLOCK_SIZE));
        offset += BLOCK_SIZE;
        progress('write', offset / BLOCK_SIZE, totalBlocks);
      }
    }

    // Jump to 0x08000000 and leave DFU; the radio reboots, so the status read may fail.
    await this.addressCommand('set address', 0x21, 0x08000000);
    await this.dnload(0, new Uint8Array(0));
    await this.getState();
  }
}
