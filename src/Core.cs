using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Text;
using System.Text.RegularExpressions;

namespace Aoc4
{
    public class Col
    {
        public string Suffix, Label, Type;
        public Col(string suffix, string label, string type) { Suffix = suffix; Label = label; Type = type; }
    }

    /// <summary>One line of the form. Its value keys are Key, or Key + "." + column suffix.</summary>
    public class Row
    {
        public string Key, No = "", Label = "", Type = "text", Group = "";
        public string Nature = "", Ctx = "", Sum = "", IfKey = "", IfValue = "";
        public bool Required, Negative, Auto;
        public string[] Options = new string[0];
        public List<string> Aliases = new List<string>();
        public List<Col> Cols = new List<Col>();
        public Section Section;

        public bool IsYear { get { return Cols.Count == 2 && Cols[0].Suffix == "cy"; } }
        /// <summary>MCA wants a figure in every amount box, with 0 where nothing applies.</summary>
        public bool ZeroIfNone(Col c) { return !IsTotal && !Label.StartsWith("Entry ") && IfKey.Length == 0 && Section.Id != "company" && Section.Id != "other" && Section.Id != "misc" && (c.Type == "amt" || c.Type == "num" || c.Type == "pct" || c.Type == "dec"); }
        public bool IsTotal { get { return Sum.Length > 0; } }
        public string CellKey(Col c) { return c.Suffix.Length == 0 ? Key : Key + "." + c.Suffix; }
        public string FullLabel { get { return Group.Length > 0 ? Group + ": " + Label : Label; } }
        public override string ToString() { return FullLabel; }
    }

    public class Item
    {
        public string Heading, Note;
        public Row Row;
    }

    public class Section
    {
        public string Id, Title;
        public List<Item> Items = new List<Item>();
        public IEnumerable<Row> Rows { get { return Items.Where(i => i.Row != null).Select(i => i.Row); } }
    }

    public static class Form
    {
        public static readonly List<Section> Sections = new List<Section>();
        public static readonly List<Row> Rows = new List<Row>();
        public static readonly Dictionary<string, Row> ByKey = new Dictionary<string, Row>();
        static readonly Dictionary<string, KeyValuePair<Row, Col>> cells = new Dictionary<string, KeyValuePair<Row, Col>>();

        static Form() { Parse(Res.Text("aoc4.txt")); }

        public static Row Find(string cellKey, out Col col)
        {
            KeyValuePair<Row, Col> hit;
            if (cells.TryGetValue(cellKey, out hit)) { col = hit.Value; return hit.Key; }
            col = null;
            return null;
        }

        public static string LabelOf(string cellKey)
        {
            Col c;
            Row r = Find(cellKey, out c);
            if (r == null) return cellKey;
            return c.Label.Length == 0 ? r.FullLabel : r.FullLabel + " (" + c.Label.ToLowerInvariant() + ")";
        }

        static List<Col> Columns(string spec)
        {
            return spec.Split(',').Select(s => s.Split(':')).Select(p => new Col(p[0], p[1], p[2])).ToList();
        }

        static void Parse(string text)
        {
            Section sec = null;
            string heading = "", matrix = "";
            List<Col> matrixCols = null;
            foreach (string raw in text.Split('\n'))
            {
                string line = raw.Trim();
                if (line.Length == 0 || line[0] == '#') continue;
                string[] p = line.Split('|');
                switch (p[0])
                {
                    case "S":
                        sec = new Section { Id = p[1], Title = p[2] };
                        Sections.Add(sec);
                        heading = "";
                        break;
                    case "H":
                        heading = p[1];
                        sec.Items.Add(new Item { Heading = heading });
                        break;
                    case "N":
                        sec.Items.Add(new Item { Note = p[1] });
                        break;
                    case "F":
                    case "Y":
                        var row = new Row { Key = p[1], No = p[2], Label = p[3], Type = p[4] };
                        if (p.Length > 5) Flags(row, p[5]);
                        if (p.Length > 6) row.Aliases.AddRange(p[6].Split(';'));
                        if (p[0] == "F") row.Cols.Add(new Col("", "", row.Type));
                        else
                        {
                            row.Cols.Add(new Col("cy", "Current year", row.Type));
                            row.Cols.Add(new Col("py", "Previous year", row.Type));
                            if (sec.Id == "breakup" || sec.Id == "pldetail") row.Group = heading;
                        }
                        Add(sec, row);
                        break;
                    case "G":
                        sec.Items.Add(new Item { Heading = p[3] });
                        for (int i = 1; i <= int.Parse(p[4]); i++)
                            Add(sec, new Row { Key = p[1] + "." + i, No = i == 1 ? p[2] : "", Label = "Entry " + i, Group = p[3], Type = "grid", Cols = Columns(p[5]) });
                        break;
                    case "M":
                        matrix = p[3];
                        matrixCols = Columns(p[4]);
                        sec.Items.Add(new Item { Heading = matrix });
                        break;
                    case "R":
                        var mr = new Row { Key = p[1], No = p[2], Label = p[3], Group = matrix, Type = "grid", Cols = matrixCols };
                        if (p.Length > 4) Flags(mr, p[4]);
                        Add(sec, mr);
                        break;
                    default:
                        throw new InvalidDataException("Bad form definition line: " + line);
                }
            }
        }

        static void Add(Section sec, Row row)
        {
            row.Section = sec;
            sec.Items.Add(new Item { Row = row });
            Rows.Add(row);
            ByKey.Add(row.Key, row);
            foreach (Col c in row.Cols) cells.Add(row.CellKey(c), new KeyValuePair<Row, Col>(row, c));
        }

        static void Flags(Row r, string flags)
        {
            foreach (string f in flags.Split(';'))
            {
                if (f == "req") r.Required = true;
                else if (f == "neg") r.Negative = true;
                else if (f == "auto") r.Auto = true;
                else if (f == "cr" || f == "dr") r.Nature = f;
                else if (f.StartsWith("ctx=")) r.Ctx = f.Substring(4);
                else if (f.StartsWith("sum=")) r.Sum = f.Substring(4);
                else if (f.StartsWith("opt=")) r.Options = f.Substring(4).Split('/').Select(o => o.Replace('~', '/')).ToArray();
                else if (f.StartsWith("if="))
                {
                    int colon = f.IndexOf(':');
                    r.IfKey = f.Substring(3, colon - 3);
                    r.IfValue = f.Substring(colon + 1);
                }
                else if (f.Length > 0) throw new InvalidDataException("Unknown flag: " + f);
            }
        }
    }

    public static class Res
    {
        public static Stream Open(string name)
        {
            return Assembly.GetExecutingAssembly().GetManifestResourceStream(name);
        }

        public static string Text(string name)
        {
            using (var r = new StreamReader(Open(name), Encoding.UTF8)) return r.ReadToEnd();
        }
    }

    public static class Num
    {
        static readonly Regex Shape = new Regex(@"^[0-9][0-9,]*(\.[0-9]+)?$|^\.[0-9]+$");

        /// <summary>Reads 1,23,456.00, (500), 500 Dr, a dash as zero. Returns null for anything else.</summary>
        public static decimal? Parse(string text)
        {
            if (text == null) return null;
            string s = text.Replace("\u00a0", " ").Replace("\u20b9", "").Replace("`", "").Trim();
            s = Regex.Replace(s, @"^(rs\.?|inr)\s*", "", RegexOptions.IgnoreCase);
            if (s.Length == 0) return null;
            if (s == "-" || s == "--" || s == "\u2013" || s == "\u2014" || s.Equals("nil", StringComparison.OrdinalIgnoreCase)) return 0m;
            bool negative = false;
            if (s.StartsWith("(") && s.EndsWith(")")) { negative = true; s = s.Substring(1, s.Length - 2).Trim(); }
            Match side = Regex.Match(s, @"\s*(dr|cr)\.?$", RegexOptions.IgnoreCase);
            if (side.Success) s = s.Substring(0, side.Index);
            if (s.StartsWith("-") || s.StartsWith("\u2212") || s.StartsWith("\u2013")) { negative = !negative; s = s.Substring(1).Trim(); }
            else if (s.EndsWith("-")) { negative = !negative; s = s.Substring(0, s.Length - 1).Trim(); }
            if (!Shape.IsMatch(s)) return null;
            decimal v;
            if (!decimal.TryParse(s.Replace(",", ""), NumberStyles.AllowDecimalPoint, CultureInfo.InvariantCulture, out v)) return null;
            return negative ? -v : v;
        }

        /// <summary>Plain text used in saved files and in the MCA form: 1234567 or 1234567.5.</summary>
        public static string Raw(decimal v)
        {
            return v.ToString("0.####", CultureInfo.InvariantCulture);
        }

        /// <summary>Indian grouping for the screen: 12,34,567.</summary>
        public static string Show(decimal v)
        {
            string s = Raw(Math.Abs(v)), frac = "";
            int dot = s.IndexOf('.');
            if (dot >= 0) { frac = s.Substring(dot); s = s.Substring(0, dot); }
            if (s.Length > 3)
            {
                string head = s.Substring(0, s.Length - 3), tail = s.Substring(s.Length - 3);
                for (int i = head.Length - 2; i > 0; i -= 2) head = head.Insert(i, ",");
                s = head + "," + tail;
            }
            return (v < 0 ? "-" : "") + s + frac;
        }
    }

    public static class Dates
    {
        static readonly string[] Formats = { "dd/MM/yyyy", "d/M/yyyy", "dd-MM-yyyy", "d-M-yyyy", "dd.MM.yyyy", "d.M.yyyy", "yyyy-MM-dd", "d MMM yyyy", "d MMMM yyyy", "d-MMM-yyyy" };

        public static DateTime? Parse(string s)
        {
            DateTime d;
            if (s != null && DateTime.TryParseExact(s.Trim(), Formats, CultureInfo.InvariantCulture, DateTimeStyles.None, out d) && d.Year > 1900) return d;
            return null;
        }

        public static string Show(DateTime d) { return d.ToString("dd/MM/yyyy", CultureInfo.InvariantCulture); }
    }
}
