//
// TA8BMO simulation: the MD-UV380's 16 MB SPI flash (Winbond W25Q128, JEDEC EF 40 18) on SPI1, chip select PD7, for
// Renode. Holds the codeplug, the settings and the voice prompts. Commands the firmware's SPI_Flash.c sends: JEDEC
// and manufacturer ID, status registers (never busy), write enable / disable, read and fast read, page program,
// 4K / 32K / 64K and chip erase, power down and release. A program only clears bits, as on the chip.
// From the monitor: LoadImage @file (a dump of the radio's flash, or a codeplug placed at its address), SaveImage,
// Programs and Erases (counts), ReadByteAt addr.
//
using System;
using System.IO;
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.SPI;

namespace Antmicro.Renode.Peripherals.SPI
{
    public class W25Q128 : ISPIPeripheral, IGPIOReceiver
    {
        public W25Q128()
        {
            mem = new byte[Size];
            for(int i = 0; i < Size; i++) mem[i] = 0xFF;
            Reset();
        }

        public void Reset()
        {
            n = 0;
            cmd = 0;
            wel = false;
            selected = false;
        }

        // Chip select, active low (GPIO PD7)
        public void OnGPIO(int number, bool value)
        {
            bool sel = !value;
            if(sel && !selected)
            {
                selects++;
                n = 0;
                cmd = 0;
            }
            else if(!sel && selected)
            {
                FinishTransmission();
            }
            selected = sel;
        }

        public byte Transmit(byte data)
        {
            byte r = 0xFF;
            bytesSeen++;
            if(n == 0)
            {
                cmd = data;
                addr = 0;
                lastCommand = data;
                switch(cmd)
                {
                    case 0x06: wel = true; break;
                    case 0x04: wel = false; break;
                    case 0xC7:
                    case 0x60:
                        if(wel) { for(int i = 0; i < Size; i++) mem[i] = 0xFF; erases++; wel = false; }
                        break;
                }
                n++;
                return r;
            }
            switch(cmd)
            {
                case 0x9F:   // JEDEC ID
                    r = (n == 1) ? (byte)0xEF : (n == 2) ? (byte)0x40 : (n == 3) ? (byte)0x18 : (byte)0;
                    break;
                case 0x90:   // manufacturer and device ID, after three address bytes
                    r = (n == 4) ? (byte)0xEF : (n == 5) ? (byte)0x17 : (byte)0;
                    break;
                case 0xAB:   // release power down, device ID after three dummies
                    r = (n >= 4) ? (byte)0x17 : (byte)0;
                    break;
                case 0x4B:   // unique ID after four dummies
                    r = (n >= 5) ? (byte)(0x10 + n) : (byte)0;
                    break;
                case 0x05:   // status 1: never busy; WEL
                    r = (byte)(wel ? 0x02 : 0x00);
                    break;
                case 0x35:
                case 0x15:
                    r = 0x00;
                    break;
                case 0x03:   // read
                case 0x0B:   // fast read (a dummy byte after the address)
                case 0x48:   // security registers: read as erased
                    if(n <= 3)
                    {
                        addr = (addr << 8) | data;
                    }
                    else if(cmd == 0x48)
                    {
                        r = 0xFF;
                    }
                    else if(cmd == 0x03 || n >= 5)
                    {
                        r = mem[addr & (Size - 1)];
                        addr++;
                    }
                    break;
                case 0x02:   // page program
                    if(n <= 3)
                    {
                        addr = (addr << 8) | data;
                    }
                    else if(wel)
                    {
                        int a = (int)((addr & ~0xFFu) | ((addr + (uint)(n - 4)) & 0xFFu)) & (Size - 1);   // wraps in the page
                        mem[a] &= data;
                        programmed = true;
                    }
                    break;
                case 0x20:
                case 0x52:
                case 0xD8:
                    if(n <= 3)
                    {
                        addr = (addr << 8) | data;
                    }
                    break;
            }
            n++;
            return r;
        }

        public void FinishTransmission()
        {
            if(wel && (cmd == 0x20 || cmd == 0x52 || cmd == 0xD8) && n >= 4)
            {
                int len = (cmd == 0x20) ? 0x1000 : (cmd == 0x52) ? 0x8000 : 0x10000;
                int a = (int)(addr & (Size - 1)) & ~(len - 1);
                for(int i = 0; i < len; i++) mem[a + i] = 0xFF;
                erases++;
                wel = false;
            }
            if(cmd == 0x02 && programmed)
            {
                programs++;
                wel = false;
            }
            programmed = false;
            n = 0;
            cmd = 0;
        }

        public void LoadImage(string path, long at = 0)
        {
            var d = File.ReadAllBytes(path);
            Array.Copy(d, 0, mem, at, Math.Min(d.Length, Size - at));
            this.Log(LogLevel.Info, "loaded {0} bytes from {1} at 0x{2:X}", d.Length, path, at);
        }

        public void SaveImage(string path) => File.WriteAllBytes(path, mem);
        public int ReadByteAt(long a) => mem[a & (Size - 1)];
        public long Programs => programs;
        public long Erases => erases;
        public long BytesSeen => bytesSeen;
        public long Selects => selects;
        public int LastCommand => lastCommand;

        private const int Size = 16 * 1024 * 1024;
        private readonly byte[] mem;
        private int n;
        private byte cmd;
        private uint addr;
        private bool wel, selected, programmed;
        private long programs, erases, bytesSeen, selects;
        private int lastCommand;
    }
}
