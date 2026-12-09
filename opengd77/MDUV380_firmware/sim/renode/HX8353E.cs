//
// TA8BMO simulation: the MD-UV380's 160 x 128 colour screen (HX8353E) on the FSMC, for Renode.
// Command byte at 0x60000000, data bytes at 0x60040000 (LCD_FSMC_ADDR_COMMAND / _DATA in HX8353E.h). Understood:
// CASET and RASET (the window), RAMWR (RGB565, high byte first, left to right then down, wrapping in the window),
// MADCTL, INVON / INVOFF, DISPON / DISPOFF. The firmware's DMA writes the frame byte by byte to the data address.
// From the monitor: SaveScreen @file.png, Pixel x y, Frames (RAMWRs so far), ScreenHash, InkPixels,
// Snapshot "name" and DiffFrom "name" (how many pixels changed since), Tag "text" (echoes "@@ text", for scripts).
//
using System;
using System.IO;
using System.IO.Compression;
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.Bus;

namespace Antmicro.Renode.Peripherals.Video
{
    public class HX8353E : IBytePeripheral, IWordPeripheral, IDoubleWordPeripheral, IKnownSize
    {
        public HX8353E()
        {
            Reset();
        }

        public void Reset()
        {
            fb = new ushort[W * H];
            cmd = 0;
            argN = 0;
            xs = 0; xe = W - 1; ys = 0; ye = H - 1;
            x = 0; y = 0;
            hiByte = -1;
            displayOn = false;
            inverted = false;
            frames = 0;
            pixels = 0;
        }

        public long Size => 0x80000;

        public byte ReadByte(long offset) => 0;
        public ushort ReadWord(long offset) => 0;
        public uint ReadDoubleWord(long offset) => 0;

        public void WriteWord(long offset, ushort value)
        {
            WriteByte(offset, (byte)value);
            WriteByte(offset, (byte)(value >> 8));
        }

        public void WriteDoubleWord(long offset, uint value)
        {
            for(int i = 0; i < 4; i++)
            {
                WriteByte(offset, (byte)(value >> (8 * i)));
            }
        }

        public void WriteByte(long offset, byte value)
        {
            if(offset < 0x40000)
            {
                Command(value);
            }
            else
            {
                Data(value);
            }
        }

        private void Command(byte c)
        {
            cmd = c;
            argN = 0;
            hiByte = -1;
            switch(c)
            {
                case 0x2C: x = xs; y = ys; frames++; break;   // RAMWR
                case 0x21: inverted = true; break;
                case 0x20: inverted = false; break;
                case 0x29: displayOn = true; break;
                case 0x28: displayOn = false; break;
            }
        }

        private void Data(byte d)
        {
            switch(cmd)
            {
                case 0x2A:   // CASET
                    if(argN < 4) args[argN++] = d;
                    if(argN == 4) { xs = (args[0] << 8) | args[1]; xe = (args[2] << 8) | args[3]; }
                    break;
                case 0x2B:   // RASET
                    if(argN < 4) args[argN++] = d;
                    if(argN == 4) { ys = (args[0] << 8) | args[1]; ye = (args[2] << 8) | args[3]; }
                    break;
                case 0x36:   // MADCTL
                    madctl = d;
                    break;
                case 0x2C:   // RAMWR, and RAMWR continued
                case 0x3C:
                    if(hiByte < 0)
                    {
                        hiByte = d;
                        break;
                    }
                    if(x >= 0 && x < W && y >= 0 && y < H)
                    {
                        fb[y * W + x] = (ushort)((hiByte << 8) | d);
                    }
                    pixels++;
                    hiByte = -1;
                    x++;
                    if(x > xe || x >= W)
                    {
                        x = xs;
                        y++;
                        if(y > ye || y >= H)
                        {
                            y = ys;
                        }
                    }
                    break;
            }
        }

        public int Pixel(int px, int py) => fb[(py % H) * W + (px % W)];
        public long Frames => frames;
        public long Pixels => pixels;
        public bool DisplayOn => displayOn;
        public int Madctl => madctl;

        // A hash of the picture: two runs that show the same screen give the same number
        public string ScreenHash()
        {
            ulong h = 1469598103934665603UL;
            foreach(var p in fb)
            {
                h = (h ^ p) * 1099511628211UL;
            }
            return h.ToString("X16");
        }

        // How much of the screen is not the background colour (the most common one): 0 a blank screen
        public int InkPixels()
        {
            var count = new System.Collections.Generic.Dictionary<ushort, int>();
            foreach(var p in fb)
            {
                count.TryGetValue(p, out var c);
                count[p] = c + 1;
            }
            int max = 0;
            foreach(var kv in count) { if(kv.Value > max) max = kv.Value; }
            return fb.Length - max;
        }

        // Keep the picture under a name, to compare with later
        public void Snapshot(string name)
        {
            snaps[name] = (ushort[])fb.Clone();
        }

        // How many pixels differ from the picture kept under the name (-1 if there is none)
        public int DiffFrom(string name)
        {
            if(!snaps.TryGetValue(name, out var old))
            {
                return -1;
            }
            int n = 0;
            for(int i = 0; i < fb.Length; i++)
            {
                if(fb[i] != old[i]) n++;
            }
            return n;
        }

        // Echoes a marker line, so that a script reading the monitor's output can tell which answer is which
        public string Tag(string text) => "@@ " + text;

        // Where SaveScreen puts a picture whose path is not absolute
        public string OutputDirectory { get; set; }

        public void SaveScreen(string path, int scale = 3)
        {
            if(!Path.IsPathRooted(path) && !string.IsNullOrEmpty(OutputDirectory))
            {
                path = Path.Combine(OutputDirectory, path);
            }
            int w = W * scale, h = H * scale;
            var raw = new byte[h * (1 + w * 3)];
            int k = 0;
            for(int yy = 0; yy < h; yy++)
            {
                raw[k++] = 0;   // filter: none
                for(int xx = 0; xx < w; xx++)
                {
                    ushort p = fb[(yy / scale) * W + (xx / scale)];
                    if(inverted) p = (ushort)~p;
                    int r = (p >> 11) & 0x1F, g = (p >> 5) & 0x3F, b = p & 0x1F;
                    raw[k++] = (byte)((r << 3) | (r >> 2));
                    raw[k++] = (byte)((g << 2) | (g >> 4));
                    raw[k++] = (byte)((b << 3) | (b >> 2));
                }
            }
            using(var f = File.Create(path))
            {
                f.Write(new byte[] { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A }, 0, 8);
                var ihdr = new byte[13];
                Be32(ihdr, 0, (uint)w);
                Be32(ihdr, 4, (uint)h);
                ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
                Chunk(f, "IHDR", ihdr);
                using(var ms = new MemoryStream())
                {
                    using(var z = new ZLibStream(ms, CompressionLevel.Optimal, true))
                    {
                        z.Write(raw, 0, raw.Length);
                    }
                    Chunk(f, "IDAT", ms.ToArray());
                }
                Chunk(f, "IEND", new byte[0]);
            }
            this.Log(LogLevel.Info, "screen saved to {0} (frames {1}, ink {2})", path, frames, InkPixels());
        }

        private static void Be32(byte[] b, int o, uint v)
        {
            b[o] = (byte)(v >> 24); b[o + 1] = (byte)(v >> 16); b[o + 2] = (byte)(v >> 8); b[o + 3] = (byte)v;
        }

        private static void Chunk(Stream f, string type, byte[] data)
        {
            var len = new byte[4];
            Be32(len, 0, (uint)data.Length);
            f.Write(len, 0, 4);
            var td = new byte[4 + data.Length];
            for(int i = 0; i < 4; i++) td[i] = (byte)type[i];
            Array.Copy(data, 0, td, 4, data.Length);
            f.Write(td, 0, td.Length);
            var crc = new byte[4];
            Be32(crc, 0, Crc32(td));
            f.Write(crc, 0, 4);
        }

        private static uint Crc32(byte[] d)
        {
            uint c = 0xFFFFFFFF;
            foreach(var b in d)
            {
                c ^= b;
                for(int k = 0; k < 8; k++) c = ((c & 1) != 0) ? (0xEDB88320 ^ (c >> 1)) : (c >> 1);
            }
            return ~c;
        }

        private const int W = 160, H = 128;
        private ushort[] fb;
        private byte cmd;
        private readonly byte[] args = new byte[4];
        private int argN;
        private int xs, xe, ys, ye, x, y;
        private int hiByte;
        private int madctl;
        private bool displayOn, inverted;
        private long frames, pixels;
        private readonly System.Collections.Generic.Dictionary<string, ushort[]> snaps = new System.Collections.Generic.Dictionary<string, ushort[]>();
    }
}
