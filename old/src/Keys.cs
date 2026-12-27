using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;

namespace Aoc4
{
    /// <summary>Types text into whatever field has the cursor, as if from the keyboard. Only runs when the user presses the key for it.</summary>
    public static class Keys
    {
        [StructLayout(LayoutKind.Sequential)]
        struct Keyboard { public ushort Key, Scan; public uint Flags, Time; public IntPtr Extra; }
        [StructLayout(LayoutKind.Sequential)]
        struct Mouse { public int X, Y; public uint Data, Flags, Time; public IntPtr Extra; }
        [StructLayout(LayoutKind.Explicit)]
        struct Either { [FieldOffset(0)] public Mouse Mouse; [FieldOffset(0)] public Keyboard Keyboard; }
        [StructLayout(LayoutKind.Sequential)]
        struct Input { public uint Type; public Either Data; }

        [DllImport("user32.dll", SetLastError = true)]
        static extern uint SendInput(uint count, Input[] inputs, int size);
        [DllImport("user32.dll", SetLastError = true)]
        public static extern bool RegisterHotKey(IntPtr window, int id, uint modifiers, uint key);
        [DllImport("user32.dll")]
        public static extern bool UnregisterHotKey(IntPtr window, int id);

        [DllImport("user32.dll")]
        public static extern IntPtr GetForegroundWindow();
        [DllImport("user32.dll", CharSet = CharSet.Unicode)]
        static extern int GetWindowText(IntPtr window, StringBuilder text, int size);

        public static string TitleOf(IntPtr window)
        {
            var text = new StringBuilder(120);
            GetWindowText(window, text, text.Capacity);
            return text.Length == 0 ? "this window" : text.ToString();
        }

        public const uint F7 = 0x76, F8 = 0x77;
        const uint Unicode = 4, Up = 2;

        public static int InputSize { get { return Marshal.SizeOf(typeof(Input)); } }

        public static void Type(string text, bool tab)
        {
            var list = new List<Input>();
            foreach (char c in text.Replace("\r", "").Replace('\n', ' '))
            {
                list.Add(Key(0, c, Unicode));
                list.Add(Key(0, c, Unicode | Up));
            }
            if (tab) { list.Add(Key(9, 0, 0)); list.Add(Key(9, 0, Up)); }
            if (SendInput((uint)list.Count, list.ToArray(), InputSize) != list.Count)
                throw new InvalidOperationException("Windows did not let the value be typed. Use Copy instead.");
        }

        static Input Key(ushort key, ushort scan, uint flags)
        {
            return new Input { Type = 1, Data = new Either { Keyboard = new Keyboard { Key = key, Scan = scan, Flags = flags } } };
        }
    }
}
