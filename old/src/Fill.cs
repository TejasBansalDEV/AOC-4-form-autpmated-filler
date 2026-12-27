using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;

namespace Aoc4
{
    /// <summary>Where one form value goes in the MCA Excel file.</summary>
    public class Place
    {
        public string Key { get; set; }
        public string Label { get; set; }
        public string Value { get; set; }
        public string Sheet { get; set; }
        public string Cell { get; set; }
        public string Now { get; set; }
        public bool Saved { get; set; }
    }

    public class FillResult
    {
        public int Written;
        public List<string> Skipped = new List<string>();
    }

    public static class Template
    {
        /// <summary>Same layout gives the same id, whichever company it was downloaded for.</summary>
        public static string IdOf(XBook book)
        {
            var sb = new StringBuilder();
            foreach (XSheet s in book.Sheets)
            {
                sb.Append(s.Name).Append('\n');
                foreach (XCell c in s.Cells.Values)
                    if (Labels.ContainsKey(Extract.Normal(c.Text))) sb.Append(c.Ref).Append('=').Append(Extract.Normal(c.Text)).Append('\n');
            }
            using (var sha = SHA256.Create())
                return string.Concat(sha.ComputeHash(Encoding.UTF8.GetBytes(sb.ToString())).Take(12).Select(b => b.ToString("x2")));
        }

        static readonly Dictionary<string, bool> Labels = Form.Rows.Select(r => Extract.Normal(r.Label)).Distinct().ToDictionary(l => l, l => true);

        /// <summary>Lines up the labels in the file with the form, in order, so repeated labels such as "Basic" land in the right place.</summary>
        public static List<Place> Suggest(XBook book, Filing f, Dictionary<string, string> saved)
        {
            var spots = new Dictionary<string, KeyValuePair<XSheet, XCell>>();
            foreach (XSheet s in book.Sheets) Align(s, spots);
            var list = new List<Place>();
            foreach (Row r in Form.Rows)
                foreach (Col c in r.Cols)
                {
                    string key = r.CellKey(c), spot;
                    var p = new Place { Key = key, Label = Form.LabelOf(key), Value = f.Output(key), Sheet = "", Cell = "", Now = "" };
                    if (saved.TryGetValue(key, out spot))
                    {
                        int bang = spot.LastIndexOf('!');
                        p.Saved = true;
                        if (bang > 0) { p.Sheet = spot.Substring(0, bang); p.Cell = spot.Substring(bang + 1); }
                    }
                    else if (spots.ContainsKey(key)) { p.Sheet = spots[key].Key.Name; p.Cell = spots[key].Value.Ref; }
                    p.Now = Current(book, p.Sheet, p.Cell);
                    list.Add(p);
                }
            return list;
        }

        public static string Current(XBook book, string sheet, string cell)
        {
            int row, col;
            XSheet s = book.Sheets.FirstOrDefault(x => x.Name == sheet);
            if (s == null || !XBook.ParseRef(cell, out row, out col)) return "";
            XCell c = s.At(row, col);
            return c == null ? "" : c.Formula ? "(formula)" : c.Text;
        }

        static double Score(string label, Row r)
        {
            double s = Extract.Alike(label, Extract.Normal(r.Label));
            int colon = r.Label.IndexOf(": ");
            if (colon > 0) s = Math.Max(s, 0.95 * Extract.Alike(label, Extract.Normal(r.Label.Substring(colon + 2))));
            foreach (string a in r.Aliases) s = Math.Max(s, 0.97 * Extract.Alike(label, Extract.Normal(a.TrimStart('~'))));
            return s >= 0.75 ? s : 0;
        }

        static void Align(XSheet sheet, Dictionary<string, KeyValuePair<XSheet, XCell>> spots)
        {
            var labels = sheet.Cells.Values.Where(c => !c.Number.HasValue && c.Text.Length > 2 && c.Text.Length < 260).Select(c => new { c, n = Extract.Normal(c.Text) }).Where(a => a.n.Length > 2).ToList();
            int n = labels.Count, m = Form.Rows.Count;
            if (n == 0) return;
            var cache = new Dictionary<string, double[]>();
            var score = new double[n][];
            for (int i = 0; i < n; i++)
            {
                double[] row;
                if (!cache.TryGetValue(labels[i].n, out row)) cache[labels[i].n] = row = Form.Rows.Select(r => Score(labels[i].n, r)).ToArray();
                score[i] = row;
            }
            var best = new float[n + 1, m + 1];
            for (int i = n - 1; i >= 0; i--)
                for (int j = m - 1; j >= 0; j--)
                {
                    float v = Math.Max(best[i + 1, j], best[i, j + 1]);
                    if (score[i][j] > 0) v = Math.Max(v, best[i + 1, j + 1] + (float)score[i][j]);
                    best[i, j] = v;
                }
            var usedLabels = new HashSet<int>();
            var usedRows = new HashSet<int>();
            for (int i = 0, j = 0; i < n && j < m;)
            {
                if (score[i][j] > 0 && Math.Abs(best[i, j] - (best[i + 1, j + 1] + (float)score[i][j])) < 1e-4)
                {
                    Targets(sheet, labels[i].c, Form.Rows[j], spots);
                    usedLabels.Add(i);
                    usedRows.Add(j);
                    i++; j++;
                }
                else if (best[i + 1, j] >= best[i, j + 1]) i++;
                else j++;
            }
            // Parts of the form can come in another order. A label that fits exactly one row still finds its place.
            for (int i = 0; i < n; i++)
            {
                if (usedLabels.Contains(i) || labels.Count(l => l.n == labels[i].n) > 1) continue;
                var fits = Enumerable.Range(0, m).Where(j => score[i][j] >= 0.94).ToList();
                if (fits.Count == 1 && usedRows.Add(fits[0])) Targets(sheet, labels[i].c, Form.Rows[fits[0]], spots);
            }
        }

        static void Targets(XSheet sheet, XCell label, Row row, Dictionary<string, KeyValuePair<XSheet, XCell>> spots)
        {
            int[] merge = sheet.MergeAt(label.Row, label.Col);
            int col = (merge == null ? label.Col : merge[3]) + 1, last = Math.Max(col + 12, sheet.Cells.Values.Max(c => c.Col));
            var free = new List<XCell>();
            for (; col <= last && free.Count < 24; col++)
            {
                int[] area = sheet.MergeAt(label.Row, col);
                XCell cell = sheet.At(label.Row, col) ?? new XCell { Row = label.Row, Col = col, Locked = true };
                if (area != null) { if (area[1] != col) continue; if (area[0] != label.Row) continue; }
                if (cell.Formula || (sheet.Protected && cell.Locked)) continue;
                if (cell.Text.Length > 0 && !cell.Number.HasValue && !cell.IsDate && !IsAnswer(cell.Text)) { if (free.Count == 0 && row.Cols.Count == 1) continue; break; }
                free.Add(cell);
            }
            for (int i = 0; i < row.Cols.Count; i++)
            {
                XCell target = free.FirstOrDefault(c => HeaderFits(sheet, c, row, row.Cols[i])) ?? (i < free.Count && !row.Cols.Any(c => free.Any(x => HeaderFits(sheet, x, row, c))) ? free[i] : null);
                string key = row.CellKey(row.Cols[i]);
                if (target != null && !spots.ContainsKey(key)) spots[key] = new KeyValuePair<XSheet, XCell>(sheet, target);
            }
        }

        static bool IsAnswer(string s) { return Regex.IsMatch(s, @"^(yes|no|not applicable|select|--.*--|dd/mm/yyyy|\d.*)$", RegexOptions.IgnoreCase); }

        static bool HeaderFits(XSheet sheet, XCell cell, Row row, Col col)
        {
            if (col.Suffix.Length == 0) return false;
            for (int r = cell.Row - 1; r > 0 && r >= cell.Row - 80; r--)
            {
                int[] area = sheet.MergeAt(r, cell.Col);
                XCell h = area == null ? sheet.At(r, cell.Col) : sheet.At(area[0], area[1]);
                if (h == null || h.Number.HasValue || h.Text.Length < 3) continue;
                string t = h.Text.ToLowerInvariant();
                if (col.Suffix == "cy") { if (t.Contains("current")) return true; if (t.Contains("previous")) return false; }
                else if (col.Suffix == "py") { if (t.Contains("reason")) return false; if (t.Contains("previous")) return true; if (t.Contains("current")) return false; }
                else if (Extract.Alike(Extract.Normal(t), Extract.Normal(col.Label)) >= 0.75) return true;
            }
            return false;
        }

        public static FillResult Fill(string source, string target, List<Place> places)
        {
            if (string.Equals(Path.GetFullPath(source), Path.GetFullPath(target), StringComparison.OrdinalIgnoreCase)) throw new InvalidOperationException("Save the filled form under a new name, so the blank one stays blank.");
            XBook book = XBook.Read(source);
            var result = new FillResult();
            var work = new Dictionary<string, Dictionary<string, object>>();
            var taken = new Dictionary<string, string>();
            foreach (Place p in places.Where(p => p.Value.Length > 0))
            {
                Col col;
                Row row = Form.Find(p.Key, out col);
                XSheet sheet = book.Sheets.FirstOrDefault(s => s.Name == p.Sheet);
                int r, c;
                if (sheet == null || !XBook.ParseRef(p.Cell, out r, out c)) { if (!row.IsTotal) result.Skipped.Add(p.Label + ": no cell chosen"); continue; }
                int[] area = sheet.MergeAt(r, c);
                if (area != null) { r = area[0]; c = area[1]; }
                XCell now = sheet.At(r, c);
                string at = XBook.ColName(c) + r;
                if (now != null && now.Formula) { if (!row.IsTotal) result.Skipped.Add(p.Label + ": " + at + " holds a formula"); continue; }
                if (sheet.Protected && (now == null || now.Locked)) { result.Skipped.Add(p.Label + ": " + at + " is locked"); continue; }
                string other;
                if (taken.TryGetValue(sheet.Name + "!" + at, out other)) { result.Skipped.Add(p.Label + ": " + at + " is already used by " + other); continue; }
                taken[sheet.Name + "!" + at] = p.Label;
                object value = p.Value;
                if (col.Type == "date") value = (object)Dates.Parse(p.Value) ?? p.Value;
                else if (col.Type == "amt" || col.Type == "num" || col.Type == "pct" || col.Type == "dec") value = (object)Num.Parse(p.Value) ?? p.Value;
                if (!work.ContainsKey(sheet.Name)) work[sheet.Name] = new Dictionary<string, object>();
                work[sheet.Name][at] = value;
                result.Written++;
            }
            if (result.Written == 0) throw new InvalidOperationException("No value has a cell to go to, so nothing was written.");
            XBook.Patch(source, target, work);
            Verify(target, work);
            return result;
        }

        /// <summary>Reads the finished file again and stops if any value is not where it should be.</summary>
        static void Verify(string path, Dictionary<string, Dictionary<string, object>> work)
        {
            XBook book = XBook.Read(path);
            foreach (var s in work)
                foreach (var v in s.Value)
                {
                    int r, c;
                    XBook.ParseRef(v.Key, out r, out c);
                    XCell cell = book.Sheets.First(x => x.Name == s.Key).At(r, c);
                    bool ok = cell != null && (v.Value is decimal ? cell.Number == Math.Round((decimal)v.Value, 4) || cell.IsDate : v.Value is DateTime ? cell.Text == Dates.Show((DateTime)v.Value) : cell.Text == XBook.CleanXml((string)v.Value));
                    if (!ok) { File.Delete(path); throw new InvalidDataException("Cell " + s.Key + "!" + v.Key + " did not save correctly. The filled file was removed."); }
                }
        }

        /// <summary>Label and value of everything to type on the website, in form order. Totals are there to compare.</summary>
        public static List<KeyValuePair<string, string>> ForWebsite(Filing f)
        {
            var list = new List<KeyValuePair<string, string>>();
            foreach (Row r in Form.Rows.Where(r => !r.Auto && f.Applies(r)))
                foreach (Col c in r.Cols)
                {
                    string key = r.CellKey(c), value = f.Output(key);
                    if (value.Length == 0 || ((r.Key.StartsWith("sign.") || r.Key.StartsWith("brsign.")) && c.Suffix == "name")) continue;
                    string no = r.No.Length > 0 ? r.No + "  " : "";
                    list.Add(new KeyValuePair<string, string>(r.Section.Title + "\n" + no + Form.LabelOf(key) + (r.IsTotal ? " - compare with the website" : ""), value));
                }
            return list;
        }

        /// <summary>All values in form order, for checking or typing.</summary>
        public static void CopySheet(string path, Filing f)
        {
            var rows = new List<object[]> { new object[] { "No.", "Field", "Current year / value", "Previous year", "Source" } };
            var bold = new List<int> { 0 };
            foreach (Section s in Form.Sections)
            {
                rows.Add(new object[] { "", "" }); 
                bold.Add(rows.Count);
                rows.Add(new object[] { "", s.Title.ToUpperInvariant() });
                foreach (Row r in s.Rows)
                {
                    if (r.Type == "grid")
                    {
                        foreach (Col c in r.Cols)
                            if (f.Output(r.CellKey(c)).Length > 0) rows.Add(new[] { r.No, r.FullLabel + " - " + c.Label, Cell(f, r.CellKey(c), c), null, null });
                        continue;
                    }
                    if (!f.Applies(r)) continue;
                    if (r.IsTotal) bold.Add(rows.Count);
                    string src;
                    f.Sources.TryGetValue(r.CellKey(r.Cols[0]), out src);
                    rows.Add(new[] { r.No, r.FullLabel, Cell(f, r.CellKey(r.Cols[0]), r.Cols[0]), r.IsYear ? Cell(f, r.Key + ".py", r.Cols[1]) : null, src });
                }
            }
            XBook.Write(path, "AOC-4", new double[] { 10, 62, 26, 22, 44 }, rows, bold);
        }

        static object Cell(Filing f, string key, Col col)
        {
            string v = f.Output(key);
            if (col.Type == "amt" || col.Type == "num" || col.Type == "dec" || col.Type == "pct") return (object)Num.Parse(v) ?? v;
            return v;
        }

        public static string FileName(Filing f, string ext)
        {
            string name = Regex.Replace(f.Company, "[\\\\/:*?\"<>|]+", " ").Trim();
            if (name.Length > 60) name = name.Substring(0, 60).Trim();
            return "AOC-4 " + name + " " + f.Year.Replace("FY ", "") + ext;
        }
    }
}
