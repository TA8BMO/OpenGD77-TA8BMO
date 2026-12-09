//
// TA8BMO simulation: ADC1 of the STM32F405 as the MD-UV380 firmware uses it (adc.c), for Renode. Four channels in a
// scan - 0 the volume knob, 1 the battery, 2 the microphone, 3 the temperature - moved by DMA2 stream 4 (circular)
// into adcVal[], whose transfer-complete interrupt runs HAL_ADC_ConvCpltCallback. On the radio TIM3 starts each scan;
// here the model starts one 100 times a second of virtual time once the firmware has turned the ADC and its DMA on,
// by asking the DMA stream for a transfer (DMARequest -> dma2@4). Each read of DR gives the next channel of the scan.
// The values are monitor properties: Battery (raw counts; adc.c divides by 37.5 or 40.3 to get tenths of a volt, and
// under 55 the radio takes it that the knob has turned it off), Volume, Mic, Temperature.
//
using System;
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.Bus;
using Antmicro.Renode.Time;
using Antmicro.Renode.Peripherals.Timers;

namespace Antmicro.Renode.Peripherals.Analog
{
    public class STM32F4_ADCSim : IDoubleWordPeripheral, IWordPeripheral, IKnownSize
    {
        public STM32F4_ADCSim(IMachine machine)
        {
            DMARequest = new GPIO();
            timer = new LimitTimer(machine.ClockSource, 1000, this, "scan", 10, Direction.Descending, enabled: true, workMode: WorkMode.Periodic, eventEnabled: true, autoUpdate: true);
            timer.LimitReached += Scan;
            Reset();
        }

        public void Reset()
        {
            sr = 0; cr1 = 0; cr2 = 0; index = 0;
        }

        public long Size => 0x400;

        public GPIO DMARequest { get; }

        public uint ReadDoubleWord(long offset)
        {
            switch(offset)
            {
                case 0x00: return sr;
                case 0x04: return cr1;
                case 0x08: return cr2;
                case 0x4C:
                {
                    uint v = Channel(index);
                    index = (index + 1) % 4;
                    sr |= 0x2;   // EOC
                    return v;
                }
            }
            return 0;
        }

        // The DMA reads DR as a half word
        public ushort ReadWord(long offset) => (ushort)ReadDoubleWord(offset & ~3);
        public void WriteWord(long offset, ushort value) => WriteDoubleWord(offset & ~3, value);

        public void WriteDoubleWord(long offset, uint value)
        {
            switch(offset)
            {
                case 0x00: sr &= value; break;
                case 0x04: cr1 = value; break;
                case 0x08: cr2 = value & ~(1u << 30); break;   // SWSTART reads 0
            }
        }

        private uint Channel(int i)
        {
            switch(i)
            {
                case 0: return (uint)Volume;
                case 1: return (uint)Battery;
                case 2: return (uint)Mic;
                default: return (uint)Temperature;
            }
        }

        private void Scan()
        {
            bool on = (cr2 & 1u) != 0, dma = (cr2 & (1u << 8)) != 0;
            if(!on || !dma)
            {
                return;
            }
            index = 0;
            scans++;
            for(int i = 0; i < 4; i++)
            {
                DMARequest.Blink();   // one conversion, one DMA item
            }
        }

        public int Battery { get; set; } = 3000;   // about 7.5 to 8 V
        public int Volume { get; set; } = 2048;
        public int Mic { get; set; } = 2048;
        public int Temperature { get; set; } = 1000;
        public long Scans => scans;

        private readonly LimitTimer timer;
        private uint sr, cr1, cr2;
        private int index;
        private long scans;
    }
}
