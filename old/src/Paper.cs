using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using UglyToad.PdfPig.Content;
using UglyToad.PdfPig.Core;
using UglyToad.PdfPig.Fonts.Standard14Fonts;
using UglyToad.PdfPig.Writer;

namespace Aoc4
{
    /// <summary>Prints every field of the form, in MCA's order and numbering, as a PDF to read through before filing.</summary>
    public class Paper
    {
        const double Left = 36, Right = 559, Top = 806, Bottom = 48, LabelAt = 82;
        readonly PdfDocumentBuilder pdf = new PdfDocumentBuilder();
        readonly PdfDocumentBuilder.AddedFont plain, bold;
        readonly Dictionary<string, double> widths = new Dictionary<string, double>();
        readonly string title;
        PdfPageBuilder page;
        double y;

        Paper(string title)
        {
            this.title = title;
            plain = pdf.AddStandard14Font(Standard14Font.Helvetica);
            bold = pdf.AddStandard14Font(Standard14Font.HelveticaBold);
        }

        public static void Save(string path, Filing f, bool draft)
        {
            var p = new Paper(f.Company + ", " + f.Year);
            p.NewPage();
            p.Text("Form No. AOC-4", 16, Left, p.y, p.bold);
            p.y -= 16;
            p.Text((draft ? "DRAFT. " : "") + "Copy to check before filing. This is not the MCA form and cannot be submitted.", 9, Left, p.y, p.plain);
            p.y -= 14;
            foreach (Section s in Form.Sections) p.Write(s, f);
            p.Number();
            File.WriteAllBytes(path, p.pdf.Build());
        }

        void Write(Section s, Filing f)
        {
            Need(60);
            y -= 12;
            page.SetStrokeColor(113, 75, 103);
            page.SetTextAndFillColor(113, 75, 103);
            page.DrawRectangle(At(Left, y - 5), (decimal)(Right - Left), 17, 0.1m, true);
            page.SetTextAndFillColor(255, 255, 255);
            Text(s.Title, 10.5, Left + 6, y, bold);
            Ink();
            y -= 20;
            string columns = null;
            foreach (Item item in s.Items)
            {
                if (item.Heading != null)
                {
                    Need(44);
                    y -= 5;
                    Text(item.Heading, 9.5, Left, y, bold);
                    y -= 15;
                    columns = null;
                }
                if (item.Row == null) continue;
                Row r = item.Row;
                if (r.Label.StartsWith("Entry ")) { Entry(r, f); columns = null; continue; }
                if (y - 34 < Bottom) { NewPage(); columns = null; }
                string now = string.Join("|", r.Cols.Select(c => c.Label));
                if (r.Cols.Count > 1 && now != columns)
                {
                    Need(40);
                    for (int i = 0; i < r.Cols.Count; i++) End(r.Cols[i].Label, 7.5, Edge(r, i), plain);
                    y -= 13;
                }
                columns = now;
                Line(r, f);
            }
        }

        static double Edge(Row r, int column) { return Right - 4 - (r.Cols.Count - 1 - column) * (r.Cols.Count > 2 ? 82 : 95); }

        void Line(Row r, Filing f)
        {
            AddedText label = new AddedText { Font = r.IsTotal ? bold : plain };
            bool one = r.Cols.Count == 1;
            double room = (one ? 330 : Edge(r, 0) - 92) - LabelAt;
            label.Lines = Wrap(r.Label, 8.5, room, label.Font);
            var values = r.Cols.Select(c => Shown(f, r, c)).ToList();
            List<string> long1 = one ? Wrap(values[0], 8.5, Right - 344, label.Font) : new List<string>();
            int height = Math.Max(label.Lines.Count, long1.Count);
            Need(height * 11 + 6);
            Text(r.No, 7.5, Left, y, plain);
            for (int i = 0; i < label.Lines.Count; i++) Text(label.Lines[i], 8.5, LabelAt, y - i * 11, label.Font);
            if (one) for (int i = 0; i < long1.Count; i++) Text(long1[i], 8.5, 340, y - i * 11, label.Font);
            else for (int i = 0; i < values.Count; i++) End(values[i], 8.5, Edge(r, i), label.Font);
            y -= (height - 1) * 11 + 4;
            page.SetStrokeColor(225, 222, 230);
            page.DrawLine(At(Left, y), At(Right, y), 0.5m);
            y -= 11;
        }

        void Entry(Row r, Filing f)
        {
            string text = string.Join(";  ", r.Cols.Where(c => f.Get(r.CellKey(c)).Length > 0).Select(c => c.Label + ": " + Shown(f, r, c)));
            if (text.Length == 0) return;
            var lines = Wrap(r.Label.Substring(6) + ".  " + text, 8.5, Right - LabelAt, plain);
            foreach (string l in lines)
            {
                Need(14);
                if (l == lines[0]) Text(r.No, 7.5, Left, y, plain);
                Text(l, 8.5, LabelAt, y, plain);
                y -= 11;
            }
            y -= 4;
        }

        static string Shown(Filing f, Row r, Col c)
        {
            string key = r.CellKey(c), v = f.Output(key);
            decimal? n = c.Type == "amt" || c.Type == "num" || c.Type == "dec" || c.Type == "pct" ? Num.Parse(v) : null;
            if (n.HasValue) v = Num.Show(n.Value) + (c.Type == "pct" ? "%" : "");
            return f.Unconfirmed.Contains(key) ? v + " (not confirmed)" : v;
        }

        class AddedText { public PdfDocumentBuilder.AddedFont Font; public List<string> Lines; }

        void NewPage()
        {
            page = pdf.AddPage(PageSize.A4);
            Ink();
            y = Top;
        }

        void Ink() { page.SetTextAndFillColor(30, 26, 40); }

        void Need(double height) { if (y - height < Bottom) NewPage(); }

        void Number()
        {
            int all = pdf.Pages.Count;
            for (int i = 1; i <= all; i++)
            {
                page = pdf.Pages[i];
                Text(title, 7.5, Left, 26, plain);
                End("Page " + i + " of " + all, 7.5, Right, plain, 26);
            }
        }

        static PdfPoint At(double x, double y) { return new PdfPoint(x, y); }

        void Text(string text, double size, double x, double at, PdfDocumentBuilder.AddedFont font)
        {
            text = Plain(text);
            if (text.Length > 0) page.AddText(text, (decimal)size, At(x, at), font);
        }

        void End(string text, double size, double x, PdfDocumentBuilder.AddedFont font, double at = -1)
        {
            text = Plain(text);
            Text(text, size, x - Width(text, size, font), at < 0 ? y : at, font);
        }

        List<string> Wrap(string text, double size, double room, PdfDocumentBuilder.AddedFont font)
        {
            var lines = new List<string>();
            string line = "";
            foreach (string whole in Plain(text).Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries))
            {
                string word = whole;
                if (line.Length > 0 && Width(line + " " + word, size, font) <= room) { line += " " + word; continue; }
                if (line.Length > 0) lines.Add(line);
                while (Width(word, size, font) > room)
                {
                    int cut = word.Length - 1;
                    while (cut > 1 && Width(word.Substring(0, cut), size, font) > room) cut--;
                    lines.Add(word.Substring(0, cut));
                    word = word.Substring(cut);
                }
                line = word;
            }
            if (line.Length > 0 || lines.Count == 0) lines.Add(line);
            return lines;
        }

        double Width(string text, double size, PdfDocumentBuilder.AddedFont font)
        {
            double sum = 0;
            foreach (char c in text)
            {
                string key = (font == bold ? "b" : "p") + c;
                double w;
                if (!widths.TryGetValue(key, out w))
                {
                    var letter = page.MeasureText(c.ToString(), 100, At(0, 0), font)[0];
                    widths[key] = w = letter.EndBaseLine.X - letter.StartBaseLine.X;
                }
                sum += w * size / 100;
            }
            return sum;
        }

        /// <summary>The built-in PDF fonts only have English letters. Anything else shows as a question mark.</summary>
        static string Plain(string text)
        {
            var b = new StringBuilder();
            foreach (char c in text)
                switch (c)
                {
                    case '\u2018': case '\u2019': b.Append('\''); break;
                    case '\u201c': case '\u201d': b.Append('"'); break;
                    case '\u2013': case '\u2014': b.Append('-'); break;
                    case '\u20b9': b.Append("Rs "); break;
                    default: b.Append(char.IsWhiteSpace(c) ? ' ' : c > 32 && c < 127 ? c : '?'); break;
                }
            return b.ToString();
        }
    }
}
