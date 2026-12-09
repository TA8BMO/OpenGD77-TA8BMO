//
// TA8BMO simulation: the AT1846S FM transceiver on I2C3 (address 0x2E, HAL's 0x5C), for Renode.
// Sixteen bit registers: a write of [reg, hi, lo] sets one, a write of [reg] then a read of two bytes reads it back.
// What the firmware reads it gets back as it wrote it, but for a few status registers given fixed values (a quiet
// channel: no carrier, the noise and RSSI of an empty frequency). Register writes are kept in a log for the tests
// (Writes, a monitor property; ClearLog).
//
using System;
using System.Collections.Generic;
using System.Text;
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.I2C;

namespace Antmicro.Renode.Peripherals.I2C
{
    public class AT1846S : II2CPeripheral
    {
        public AT1846S()
        {
            Reset();
        }

        public void Reset()
        {
            regs = new ushort[256];
            regs[0x00] = 0x1846;   // chip ID
            regs[0x01] = 0x003F;
            pointer = 0;
            log.Clear();
        }

        public void Write(byte[] data)
        {
            if(data.Length == 0)
            {
                return;
            }
            pointer = data[0];
            if(data.Length >= 3)
            {
                var v = (ushort)((data[1] << 8) | data[2]);
                regs[pointer] = v;
                writes++;
                if(log.Count < 4096)
                {
                    log.Add(string.Format("{0:X2}={1:X4}", pointer, v));
                }
            }
        }

        public byte[] Read(int count = 1)
        {
            ushort v = regs[pointer];
            switch(pointer)
            {
                case 0x1B: v = (ushort)(RssiRaw & 0xFFFF); break;   // RSSI
                case 0x1C: v = (ushort)(NoiseRaw & 0xFFFF); break;  // noise
                case 0x0C: v = 0x0000; break;                       // flags: no carrier, no CTCSS
            }
            var r = new byte[count];
            for(int i = 0; i < count; i++)
            {
                r[i] = (byte)((i % 2 == 0) ? (v >> 8) : v);
            }
            return r;
        }

        public void FinishTransmission()
        {
        }

        public ushort GetRegister(int reg) => regs[reg & 0xFF];
        public void SetRegister(int reg, int value) => regs[reg & 0xFF] = (ushort)value;
        public int Writes => writes;
        public string Log => string.Join(" ", log);
        public void ClearLog() { log.Clear(); writes = 0; }

        public int RssiRaw { get; set; } = 0x0040;
        public int NoiseRaw { get; set; } = 0x0040;

        private ushort[] regs;
        private byte pointer;
        private int writes;
        private readonly List<string> log = new List<string>();
    }
}
