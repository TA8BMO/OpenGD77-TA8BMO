//
// TA8BMO simulation: the MD-UV380's keypad, side keys and PTT, for Renode.
// The keys sit on a matrix (application/source/io/keyboard.c and buttons.c): the firmware drives one row high -
// ROW0 PA6, ROW1 PD2, ROW2 PD3, wired to this model's inputs 0, 1, 2 - and reads the screen's eight data lines
// D0..D7 (PD14 PD15 PD0 PD1 PE7 PE8 PE9 PE10, this model's outputs 0..7): a pressed key joins its row to its line.
//   ROW0: 1 2 3 4 5 6 0 STAR        ROW1: GREEN UP DOWN 7 8 9 HASH RED        ROW2: line 7 SK1, line 6 SK2
// The PTT (PE11) and the external PTT (PE12) are low while pressed: outputs 8 and 9, high until Press "PTT".
// From the monitor: Press "GREEN", Release "GREEN", ReleaseAll, Pressed (what is held).
//
using System;
using System.Collections.Generic;
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.Bus;

namespace Antmicro.Renode.Peripherals.Miscellaneous
{
    public class MDUV380Keys : IGPIOReceiver, INumberedGPIOOutput, IDoubleWordPeripheral, IKnownSize
    {
        public MDUV380Keys(IMachine machine)
        {
            sysbus = machine.GetSystemBus(this);
            var c = new Dictionary<int, IGPIO>();
            for(int i = 0; i < 10; i++)
            {
                c[i] = new GPIO();
            }
            Connections = c;
            Reset();
        }

        public IReadOnlyDictionary<int, IGPIO> Connections { get; }

        // On the bus only so that the monitor can reach it by name (an unused address; reads 0)
        public long Size => 0x100;
        public uint ReadDoubleWord(long offset) => 0;
        public void WriteDoubleWord(long offset, uint value) { }

        public void Reset()
        {
            held.Clear();
            for(int r = 0; r < 3; r++) rows[r] = false;
            Drive();
        }

        public void OnGPIO(int number, bool value)
        {
            if(number >= 0 && number < 3)
            {
                rows[number] = value;
                if(value) rowHigh[number]++;
            }
            Drive();
        }

        public void Press(string key)
        {
            key = key.ToUpperInvariant();
            if(key != "PTT" && key != "PTT_EXT" && !map.ContainsKey(key))
            {
                throw new ArgumentException("no such key: " + key + " (keys: " + string.Join(" ", map.Keys) + " PTT PTT_EXT)");
            }
            held.Add(key);
            presses++;
            Drive();
        }

        public void Release(string key)
        {
            held.Remove(key.ToUpperInvariant());
            Drive();
        }

        public void ReleaseAll()
        {
            held.Clear();
            Drive();
        }

        public string Pressed => string.Join(" ", held);
        public long Presses => presses;
        public long LineHigh => lineHigh;

        // For test scripts: the menu on top of the firmware's menu stack (menuDataGlobal.controlData: currentMenuNumber,
        // stackPosition, stack[16]; the script passes its address, from the ELF)
        public int CurrentMenu(ulong controlData)
        {
            int pos = (int)sysbus.ReadDoubleWord(controlData + 4);
            if(pos < 0 || pos > 15)
            {
                return -1;
            }
            return (int)sysbus.ReadDoubleWord(controlData + 8 + (ulong)(4 * pos));
        }
        public string RowScans => string.Format("{0} {1} {2}", rowHigh[0], rowHigh[1], rowHigh[2]);

        // The lines as the firmware would read them now
        private void Drive()
        {
            var line = new bool[8];
            foreach(var k in held)
            {
                if(map.TryGetValue(k, out var rc) && rows[rc.Item1])
                {
                    line[rc.Item2] = true;
                }
            }
            for(int i = 0; i < 8; i++)
            {
                Connections[i].Set(line[i]);
                if(line[i]) lineHigh++;
            }
            Connections[8].Set(!held.Contains("PTT"));
            Connections[9].Set(!held.Contains("PTT_EXT"));
        }

        private readonly IBusController sysbus;
        private readonly bool[] rows = new bool[3];
        private readonly long[] rowHigh = new long[3];
        private readonly HashSet<string> held = new HashSet<string>();
        private long presses, lineHigh;

        private static readonly Dictionary<string, Tuple<int, int>> map = new Dictionary<string, Tuple<int, int>>
        {
            { "1", Tuple.Create(0, 0) }, { "2", Tuple.Create(0, 1) }, { "3", Tuple.Create(0, 2) }, { "4", Tuple.Create(0, 3) },
            { "5", Tuple.Create(0, 4) }, { "6", Tuple.Create(0, 5) }, { "0", Tuple.Create(0, 6) }, { "STAR", Tuple.Create(0, 7) },
            { "GREEN", Tuple.Create(1, 0) }, { "UP", Tuple.Create(1, 1) }, { "DOWN", Tuple.Create(1, 2) }, { "7", Tuple.Create(1, 3) },
            { "8", Tuple.Create(1, 4) }, { "9", Tuple.Create(1, 5) }, { "HASH", Tuple.Create(1, 6) }, { "RED", Tuple.Create(1, 7) },
            { "SK1", Tuple.Create(2, 7) }, { "SK2", Tuple.Create(2, 6) },
        };
    }
}
