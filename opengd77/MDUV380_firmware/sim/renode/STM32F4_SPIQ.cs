//
// TA8BMO simulation: an STM32F4 SPI controller (master, polled) for Renode, in place of Renode's STM32SPI on the
// buses the firmware drives with HAL_SPI_Transmit / _Receive / _TransmitReceive. Renode's model answers each byte the
// moment it is written and keeps one: HAL_SPI_TransmitReceive writes the next byte before it reads the last, so a byte
// of the answer was lost (the SPI flash's JEDEC ID came back shifted).
// Here a byte written is "on the wire" until the CPU next looks at the status register or writes the next byte; then it
// lands in the receive register, or, if that still holds an unread byte, is lost and OVR is set - as on the chip, where
// the CPU's polling is what gives the shift register its time. HAL's overrun clear (read DR, then SR) empties all.
// Registers: CR1 0x00, CR2 0x04, SR 0x08 (TXE always, RXNE, OVR, never busy), DR 0x0C, CRCPR 0x10, I2SCFGR 0x1C,
// I2SPR 0x20 (kept, not acted on).
//
using System;
using System.Collections.Generic;
using Antmicro.Renode.Core;
using Antmicro.Renode.Core.Structure;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.Bus;
using Antmicro.Renode.Peripherals.SPI;

namespace Antmicro.Renode.Peripherals.SPI
{
    public class STM32F4_SPIQ : NullRegistrationPointPeripheralContainer<ISPIPeripheral>, IDoubleWordPeripheral, IWordPeripheral, IBytePeripheral, IKnownSize
    {
        public STM32F4_SPIQ(IMachine machine) : base(machine)
        {
            Reset();
        }

        public override void Reset()
        {
            cr1 = 0; cr2 = 0; crcpr = 7; i2scfgr = 0; i2spr = 2;
            hasRx = false; hasWire = false; ovr = false; lastDrRead = false;
        }

        public long Size => 0x400;

        public uint ReadDoubleWord(long offset)
        {
            if(offset != 0x08 && offset != 0x0C)
            {
                lastDrRead = false;
            }
            switch(offset)
            {
                case 0x00: return cr1;
                case 0x04: return cr2;
                case 0x08:
                    if(lastDrRead && ovr)
                    {
                        hasRx = false; hasWire = false; ovr = false;
                    }
                    else
                    {
                        Land();
                    }
                    lastDrRead = false;
                    return (uint)(0x02 | (hasRx ? 0x01 : 0x00) | (ovr ? 0x40 : 0x00));
                case 0x0C:
                {
                    uint v = hasRx ? rxReg : 0;
                    hasRx = false;
                    lastDrRead = true;
                    return v;
                }
                case 0x10: return crcpr;
                case 0x1C: return i2scfgr;
                case 0x20: return i2spr;
            }
            return 0;
        }

        public void WriteDoubleWord(long offset, uint value)
        {
            lastDrRead = false;
            switch(offset)
            {
                case 0x00: cr1 = value & 0xFFFF; break;
                case 0x04: cr2 = value & 0xFFFF; break;
                case 0x0C: Send(value); break;
                case 0x10: crcpr = value & 0xFFFF; break;
                case 0x1C: i2scfgr = value & 0xFFFF; break;
                case 0x20: i2spr = value & 0xFFFF; break;
            }
        }

        public ushort ReadWord(long offset) => (ushort)ReadDoubleWord(offset & ~3);
        public void WriteWord(long offset, ushort value) => WriteDoubleWord(offset & ~3, value);
        public byte ReadByte(long offset) => (byte)(ReadDoubleWord(offset & ~3) >> (int)(8 * (offset & 3)));
        public void WriteByte(long offset, byte value)
        {
            if((offset & 3) == 0)
            {
                WriteDoubleWord(offset, value);
            }
        }

        private void Send(uint value)
        {
            bool sixteen = (cr1 & (1u << 11)) != 0;
            uint r;
            if(RegisteredPeripheral == null)
            {
                r = sixteen ? 0xFFFFu : 0xFFu;
            }
            else if(sixteen)
            {
                r = (uint)((RegisteredPeripheral.Transmit((byte)(value >> 8)) << 8) | RegisteredPeripheral.Transmit((byte)value));
            }
            else
            {
                r = RegisteredPeripheral.Transmit((byte)value);
            }
            Land();
            wire = r;
            hasWire = true;
            transfers++;
        }

        // The byte on the wire is done: into the receive register, or lost if that is still full
        private void Land()
        {
            if(!hasWire)
            {
                return;
            }
            if(hasRx)
            {
                ovr = true;
                overruns++;
            }
            else
            {
                rxReg = wire;
                hasRx = true;
            }
            hasWire = false;
        }

        public long Transfers => transfers;
        public long Overruns => overruns;

        private uint cr1, cr2, crcpr, i2scfgr, i2spr;
        private long transfers, overruns;
        private uint rxReg, wire;
        private bool hasRx, hasWire, ovr, lastDrRead;
    }
}
