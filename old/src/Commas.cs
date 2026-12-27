using System;
using System.Collections.Generic;
using System.Linq;

namespace Aoc4
{
    /// <summary>
    /// The Windows text reader drops any number written with Indian commas: 4,65,321 comes back as nothing, 465321 is read.
    /// This wipes the commas that sit between two digits out of the page picture. Decimal points stay.
    /// </summary>
    public static class Commas
    {
        class Blob
        {
            public int X0, Y0, X1, Y1;
            public List<int> Pixels = new List<int>();
            public int Width { get { return X1 - X0 + 1; } }
            public int Height { get { return Y1 - Y0 + 1; } }
        }

        const byte Dark = 150;

        public static int Erase(byte[] gray, int width, int height)
        {
            List<Blob> blobs = Find(gray, width, height);
            var tall = blobs.Where(b => b.Height >= 8 && b.Width <= b.Height * 2).ToList();
            var rows = new Dictionary<int, List<Blob>>();
            const int band = 32;
            foreach (Blob b in tall)
                for (int r = b.Y0 / band; r <= b.Y1 / band; r++)
                {
                    if (!rows.ContainsKey(r)) rows[r] = new List<Blob>();
                    rows[r].Add(b);
                }
            int count = 0;
            foreach (Blob c in blobs.Where(b => b.Height >= 3 && b.Pixels.Count < 2000))
            {
                List<Blob> near;
                if (!rows.TryGetValue(c.Y0 / band, out near)) continue;
                Blob left = near.Where(b => b != c && b.X1 < c.X0 + 2 && b.Y0 < c.Y0 && b.Y1 >= c.Y0 - 1).OrderByDescending(b => b.X1).FirstOrDefault();
                Blob right = near.Where(b => b != c && b.X0 > c.X1 - 2 && b.Y0 < c.Y0 && b.Y1 >= c.Y0 - 1).OrderBy(b => b.X0).FirstOrDefault();
                if (left == null || right == null) continue;
                double h = Math.Min(left.Height, right.Height);
                if (Math.Abs(left.Height - right.Height) > h * 0.25 || Math.Abs(left.Y1 - right.Y1) > h * 0.2) continue;
                if (c.X0 - left.X1 > h * 0.45 || right.X0 - c.X1 > h * 0.45) continue;
                double baseline = (left.Y1 + right.Y1) / 2.0;
                bool small = c.Height <= h * 0.5 && c.Width <= h * 0.35 && c.Y0 > baseline - h * 0.3;
                bool hangs = c.Y1 - baseline > h * 0.1;
                if (!small || !hangs) continue;
                foreach (int p in c.Pixels) Clear(gray, width, height, p);
                count++;
            }
            return count;
        }

        static void Clear(byte[] gray, int width, int height, int p)
        {
            int x = p % width, y = p / width;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++)
                    if (x + dx >= 0 && x + dx < width && y + dy >= 0 && y + dy < height) gray[(y + dy) * width + x + dx] = 255;
        }

        static List<Blob> Find(byte[] gray, int width, int height)
        {
            var seen = new bool[gray.Length];
            var list = new List<Blob>();
            var todo = new Stack<int>();
            for (int start = 0; start < gray.Length; start++)
            {
                if (seen[start] || gray[start] >= Dark) continue;
                var b = new Blob { X0 = int.MaxValue, Y0 = int.MaxValue };
                seen[start] = true;
                todo.Push(start);
                while (todo.Count > 0)
                {
                    int p = todo.Pop(), x = p % width, y = p / width;
                    if (b.Pixels.Count < 2000) b.Pixels.Add(p);
                    if (x < b.X0) b.X0 = x;
                    if (x > b.X1) b.X1 = x;
                    if (y < b.Y0) b.Y0 = y;
                    if (y > b.Y1) b.Y1 = y;
                    for (int dy = -1; dy <= 1; dy++)
                        for (int dx = -1; dx <= 1; dx++)
                        {
                            int nx = x + dx, ny = y + dy;
                            if (nx < 0 || ny < 0 || nx >= width || ny >= height) continue;
                            int q = ny * width + nx;
                            if (seen[q] || gray[q] >= Dark) continue;
                            seen[q] = true;
                            todo.Push(q);
                        }
                }
                list.Add(b);
            }
            return list;
        }
    }
}
