//
// TA8BMO simulation: the STM32F4 DMA controller (DMA1, DMA2) for Renode, in place of Renode's STM32DMA, which has no
// circular mode: the firmware's ADC scan (DMA2 stream 4) and its I2S audio (DMA1 streams 0 and 5) are circular, so with
// Renode's model the first transfer was the last.
// Eight streams. A stream enabled memory to memory runs at once (the screen's DMA2 stream 0). A stream between a
// peripheral and memory moves one item for each request a peripheral model raises on its GPIO input (the input's
// number is the stream's). Flags and interrupts: transfer complete and half transfer, per stream, through LISR / HISR
// and cleared through LIFCR / HIFCR; the stream's interrupt line is high while an enabled flag is set. Circular mode
// reloads the count and the addresses; double buffer mode swaps the memory bank (CT) at each end.
//
using System;
using System.Collections.Generic;
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.Bus;

namespace Antmicro.Renode.Peripherals.DMA
{
    public class STM32F4_DMAQ : IDoubleWordPeripheral, IKnownSize, IGPIOReceiver, INumberedGPIOOutput
    {
        public STM32F4_DMAQ(IMachine machine)
        {
            sysbus = machine.GetSystemBus(this);
            var c = new Dictionary<int, IGPIO>();
            for(int i = 0; i < 8; i++)
            {
                c[i] = new GPIO();
                s[i] = new Stream();
            }
            Connections = c;
            Reset();
        }

        public IReadOnlyDictionary<int, IGPIO> Connections { get; }

        public long Size => 0x400;

        public void Reset()
        {
            for(int i = 0; i < 8; i++)
            {
                s[i] = new Stream();
                Connections[i].Unset();
            }
        }

        public uint ReadDoubleWord(long offset)
        {
            if(offset == 0x00) return Flags(0);
            if(offset == 0x04) return Flags(4);
            if(offset < 0x10 || offset >= 0x10 + 8 * 0x18) return 0;
            int n = (int)((offset - 0x10) / 0x18);
            var st = s[n];
            switch((offset - 0x10) % 0x18)
            {
                case 0x00: return st.Cr;
                case 0x04: return st.Ndtr;
                case 0x08: return st.Par;
                case 0x0C: return st.M0ar;
                case 0x10: return st.M1ar;
                case 0x14: return st.Fcr | 0x20;   // FIFO empty
            }
            return 0;
        }

        public void WriteDoubleWord(long offset, uint value)
        {
            if(offset == 0x08 || offset == 0x0C)
            {
                int b = (offset == 0x08) ? 0 : 4;
                for(int k = 0; k < 4; k++)
                {
                    uint bits = (value >> Shift(k)) & 0x3D;
                    var st = s[b + k];
                    if((bits & 0x20) != 0) st.Tc = false;
                    if((bits & 0x10) != 0) st.Ht = false;
                    if((bits & 0x08) != 0) st.Te = false;
                    Irq(b + k);
                }
                return;
            }
            if(offset < 0x10 || offset >= 0x10 + 8 * 0x18) return;
            int n = (int)((offset - 0x10) / 0x18);
            var x = s[n];
            switch((offset - 0x10) % 0x18)
            {
                case 0x00:
                {
                    bool was = (x.Cr & 1) != 0;
                    x.Cr = value;
                    if(!was && (value & 1) != 0)
                    {
                        Start(n);
                    }
                    Irq(n);
                    break;
                }
                case 0x04: x.Ndtr = value & 0xFFFF; break;
                case 0x08: x.Par = value; break;
                case 0x0C: x.M0ar = value; break;
                case 0x10: x.M1ar = value; break;
                case 0x14: x.Fcr = value; break;
            }
        }

        // A peripheral asks stream `number` for one item
        public void OnGPIO(int number, bool value)
        {
            if(!value || number < 0 || number > 7)
            {
                return;
            }
            var x = s[number];
            if((x.Cr & 1) == 0 || Dir(x) == 2)
            {
                return;
            }
            Item(number);
        }

        private void Start(int n)
        {
            var x = s[n];
            x.Reload = x.Ndtr;
            x.P = x.Par;
            x.M = ((x.Cr & (1u << 19)) != 0) ? x.M1ar : x.M0ar;
            starts++;
            if(Dir(x) == 2)
            {
                // memory to memory: all of it now (PAR is the source)
                while(x.Ndtr > 0 && (x.Cr & 1) != 0)
                {
                    Item(n);
                }
            }
        }

        private void Item(int n)
        {
            var x = s[n];
            if(x.Ndtr == 0)
            {
                return;
            }
            int psize = 1 << (int)((x.Cr >> 11) & 3), msize = 1 << (int)((x.Cr >> 13) & 3);
            bool pinc = (x.Cr & (1u << 9)) != 0, minc = (x.Cr & (1u << 10)) != 0;
            switch(Dir(x))
            {
                case 0:   // peripheral to memory
                    Write(x.M, msize, Read(x.P, psize));
                    break;
                case 1:   // memory to peripheral
                    Write(x.P, psize, Read(x.M, msize));
                    break;
                case 2:   // memory to memory
                    Write(x.M, msize, Read(x.P, psize));
                    break;
            }
            if(pinc) x.P += (uint)psize;
            if(minc) x.M += (uint)msize;
            x.Ndtr--;
            items++;
            if(x.Reload >= 2 && x.Ndtr == x.Reload / 2)
            {
                x.Ht = true;
            }
            if(x.Ndtr == 0)
            {
                x.Tc = true;
                bool circ = (x.Cr & (1u << 8)) != 0, dbm = (x.Cr & (1u << 18)) != 0;
                if(dbm)
                {
                    x.Cr ^= (1u << 19);
                }
                if(circ || dbm)
                {
                    x.Ndtr = x.Reload;
                    x.P = x.Par;
                    x.M = ((x.Cr & (1u << 19)) != 0) ? x.M1ar : x.M0ar;
                }
                else
                {
                    x.Cr &= ~1u;
                }
            }
            Irq(n);
        }

        private uint Read(uint a, int size)
        {
            switch(size)
            {
                case 1: return sysbus.ReadByte(a);
                case 2: return sysbus.ReadWord(a);
                default: return sysbus.ReadDoubleWord(a);
            }
        }

        private void Write(uint a, int size, uint v)
        {
            switch(size)
            {
                case 1: sysbus.WriteByte(a, (byte)v); break;
                case 2: sysbus.WriteWord(a, (ushort)v); break;
                default: sysbus.WriteDoubleWord(a, v); break;
            }
        }

        private static uint Dir(Stream x) => (x.Cr >> 6) & 3;
        private static int Shift(int k) => (k == 0) ? 0 : (k == 1) ? 6 : (k == 2) ? 16 : 22;

        private uint Flags(int b)
        {
            uint v = 0;
            for(int k = 0; k < 4; k++)
            {
                var x = s[b + k];
                uint f = (x.Tc ? 0x20u : 0) | (x.Ht ? 0x10u : 0) | (x.Te ? 0x08u : 0);
                v |= f << Shift(k);
            }
            return v;
        }

        private void Irq(int n)
        {
            var x = s[n];
            bool on = (x.Tc && (x.Cr & 0x10) != 0) || (x.Ht && (x.Cr & 0x08) != 0) || (x.Te && (x.Cr & 0x04) != 0);
            Connections[n].Set(on);
        }

        public long Items => items;
        public long Starts => starts;
        public string StreamState(int n) => string.Format("CR={0:X8} NDTR={1} PAR={2:X8} M0AR={3:X8} M1AR={4:X8} TC={5} HT={6}", s[n].Cr, s[n].Ndtr, s[n].Par, s[n].M0ar, s[n].M1ar, s[n].Tc, s[n].Ht);

        private class Stream
        {
            public uint Cr, Ndtr, Par, M0ar, M1ar, Fcr, Reload, P, M;
            public bool Tc, Ht, Te;
        }

        private readonly IBusController sysbus;
        private readonly Stream[] s = new Stream[8];
        private long items, starts;
    }
}
