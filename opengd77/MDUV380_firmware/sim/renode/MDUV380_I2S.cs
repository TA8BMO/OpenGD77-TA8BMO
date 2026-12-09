//
// TA8BMO simulation: the audio link between the HR-C6000 and the STM32 (SPI3 as I2S3, slave, full duplex, with its
// I2S3ext), for Renode. On the radio the HR-C6000 is the master and its clock never stops: the firmware's five tone
// decoder looks for the word clock on PA15 and waits for it, and its audio (beeps, voice prompts, the receiver) moves
// by DMA (DMA1 stream 0 in, stream 5 out) at 8000 frames a second, two 16 bit words a frame.
// This model is SPI3 at 0x40003C00 and I2S3ext at 0x40004000 (one region of 0x800). A timer at 1 kHz toggles the word
// clock (output 2, to PA15) and asks each DMA stream (output 0 to DMA1 stream 0, output 1 to stream 5) for sixteen words
// while the firmware has that DMA enabled (CR2 RXDMAEN / TXDMAEN). Reads of SPI3's DR give the audio in: silence, or a
// mono 16 bit WAV loaded with LoadRxWav (looped; both channels the same). Writes to I2S3ext's DR are kept (the left
// channel) and SaveTxWav writes them to a WAV.
//
using System;
using System.Collections.Generic;
using System.IO;
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.Bus;
using Antmicro.Renode.Peripherals.Timers;
using Antmicro.Renode.Time;

namespace Antmicro.Renode.Peripherals.SPI
{
    public class MDUV380_I2S : IDoubleWordPeripheral, IWordPeripheral, IKnownSize, INumberedGPIOOutput
    {
        public MDUV380_I2S(IMachine machine)
        {
            var c = new Dictionary<int, IGPIO>();
            for(int i = 0; i < 3; i++)
            {
                c[i] = new GPIO();
            }
            Connections = c;
            timer = new LimitTimer(machine.ClockSource, 1000, this, "i2sclock", 1, Direction.Descending, enabled: true, workMode: WorkMode.Periodic, eventEnabled: true, autoUpdate: true);
            timer.LimitReached += Tick;
            Reset();
        }

        public IReadOnlyDictionary<int, IGPIO> Connections { get; }

        public long Size => 0x800;

        public void Reset()
        {
            Array.Clear(regs, 0, regs.Length);
            ws = false;
            rxPos = 0;
            rxWord = 0;
            txWord = 0;
            tx.Clear();
            foreach(var g in Connections.Values) g.Unset();
            timer.Reset();
            timer.Enabled = true;
        }

        public uint ReadDoubleWord(long offset)
        {
            int r = Reg(offset);
            if(r == 0x08 || r == 0x408)
            {
                return 0x03;   // SR: TXE and RXNE, never busy
            }
            if(r == 0x0C)
            {
                rxReads++;
                return NextRx();
            }
            return (r >= 0 && r < 0x800) ? regs[r / 4] : 0;
        }

        public void WriteDoubleWord(long offset, uint value)
        {
            int r = Reg(offset);
            if(r == 0x40C)
            {
                // the left channel only: the right one is a copy
                if((txWord++ & 1) == 0 && tx.Count < MaxTx)
                {
                    tx.Add((short)value);
                }
                return;
            }
            if(r == 0x0C)
            {
                return;
            }
            if(r >= 0 && r < 0x800)
            {
                regs[r / 4] = value;
            }
        }

        public ushort ReadWord(long offset) => (ushort)ReadDoubleWord(offset & ~3);
        public void WriteWord(long offset, ushort value) => WriteDoubleWord(offset & ~3, value);

        // Audio in: a mono 16 bit PCM WAV (8 kHz), looped
        public void LoadRxWav(string path)
        {
            var b = File.ReadAllBytes(path);
            int p = 12, data = -1, len = 0;
            while(p + 8 <= b.Length)
            {
                int n = BitConverter.ToInt32(b, p + 4);
                if(b[p] == 'd' && b[p + 1] == 'a' && b[p + 2] == 't' && b[p + 3] == 'a')
                {
                    data = p + 8;
                    len = Math.Min(n, b.Length - data);
                    break;
                }
                p += 8 + n + (n & 1);
            }
            if(data < 0)
            {
                throw new ArgumentException("no data chunk in " + path);
            }
            rx = new short[len / 2];
            for(int i = 0; i < rx.Length; i++)
            {
                rx[i] = BitConverter.ToInt16(b, data + 2 * i);
            }
            rxPos = 0;
        }

        public void ClearRx()
        {
            rx = null;
        }

        public void SaveTxWav(string path)
        {
            using(var f = new FileStream(path, FileMode.Create))
            using(var w = new BinaryWriter(f))
            {
                w.Write(new[] { (byte)'R', (byte)'I', (byte)'F', (byte)'F' });
                w.Write(36 + tx.Count * 2);
                w.Write(new[] { (byte)'W', (byte)'A', (byte)'V', (byte)'E', (byte)'f', (byte)'m', (byte)'t', (byte)' ' });
                w.Write(16);
                w.Write((short)1);
                w.Write((short)1);
                w.Write(8000);
                w.Write(16000);
                w.Write((short)2);
                w.Write((short)16);
                w.Write(new[] { (byte)'d', (byte)'a', (byte)'t', (byte)'a' });
                w.Write(tx.Count * 2);
                foreach(var s in tx) w.Write(s);
            }
        }

        public void ClearTx()
        {
            tx.Clear();
        }

        public int TxSamples => tx.Count;
        public long RxReads => rxReads;
        public long Ticks => ticks;

        // The loudest sample sent since ClearTx (0 silence)
        public int TxPeak()
        {
            int m = 0;
            foreach(var s in tx) m = Math.Max(m, Math.Abs((int)s));
            return m;
        }

        private void Tick()
        {
            ticks++;
            ws = !ws;
            Connections[2].Set(ws);
            bool rxDma = (regs[0x04 / 4] & 1) != 0, txDma = (regs[0x404 / 4] & 2) != 0;
            for(int i = 0; i < 16; i++)
            {
                if(rxDma) Connections[0].Blink();
                if(txDma) Connections[1].Blink();
            }
        }

        private uint NextRx()
        {
            if(rx == null || rx.Length == 0)
            {
                return 0;
            }
            short s = rx[rxPos];
            if((rxWord++ & 1) == 1)
            {
                rxPos = (rxPos + 1) % rx.Length;
            }
            return (ushort)s;
        }

        private static int Reg(long offset) => (int)(offset & 0x7FC);

        private const int MaxTx = 8000 * 120;
        private readonly LimitTimer timer;
        private readonly uint[] regs = new uint[0x800 / 4];
        private readonly List<short> tx = new List<short>();
        private short[] rx;
        private int rxPos;
        private long rxWord, txWord, rxReads, ticks;
        private bool ws;
    }
}
