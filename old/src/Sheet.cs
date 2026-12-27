using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using System.Xml;

namespace Aoc4
{
    public class XCell
    {
        public int Row, Col;
        public string Text = "";
        public decimal? Number;
        public bool Formula, IsDate, Locked;
        public string Ref { get { return XBook.ColName(Col) + Row; } }
    }

    public class XSheet
    {
        public string Name, Part;
        public bool Protected;
        public readonly SortedDictionary<long, XCell> Cells = new SortedDictionary<long, XCell>();
        public readonly List<int[]> Merges = new List<int[]>();

        public static long Id(int row, int col) { return ((long)row << 20) | (uint)col; }
        public XCell At(int row, int col) { XCell c; return Cells.TryGetValue(Id(row, col), out c) ? c : null; }
        public int[] MergeAt(int row, int col)
        {
            return Merges.FirstOrDefault(m => row >= m[0] && row <= m[2] && col >= m[1] && col <= m[3]);
        }
    }

    /// <summary>Reads and edits .xlsx and .xlsm files directly, so Excel is not needed.</summary>
    public class XBook
    {
        public const string Ns = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
        const string RelNs = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
        public readonly List<XSheet> Sheets = new List<XSheet>();
        public bool Date1904;

        public static string ColName(int col)
        {
            string s = "";
            for (; col > 0; col = (col - 1) / 26) s = (char)('A' + (col - 1) % 26) + s;
            return s;
        }

        public static bool ParseRef(string text, out int row, out int col)
        {
            row = col = 0;
            Match m = Regex.Match((text ?? "").Trim().ToUpperInvariant(), @"^\$?([A-Z]{1,3})\$?([1-9]\d{0,6})$");
            if (!m.Success) return false;
            foreach (char ch in m.Groups[1].Value) col = col * 26 + (ch - 'A' + 1);
            row = int.Parse(m.Groups[2].Value);
            return row <= 1048576 && col <= 16384;
        }

        static XmlDocument Xml(ZipArchive zip, string part)
        {
            ZipArchiveEntry e = zip.GetEntry(part);
            if (e == null) return null;
            var doc = new XmlDocument { PreserveWhitespace = true, XmlResolver = null };
            using (Stream s = e.Open())
            using (XmlReader r = XmlReader.Create(s, new XmlReaderSettings { DtdProcessing = DtdProcessing.Prohibit, XmlResolver = null }))
                doc.Load(r);
            return doc;
        }

        static XmlNodeList All(XmlNode doc, string name) { return ((XmlDocument)doc).GetElementsByTagName(name, Ns); }

        static string RichText(XmlNode node)
        {
            var sb = new StringBuilder();
            foreach (XmlNode child in node.ChildNodes)
            {
                if (child.LocalName == "t") sb.Append(child.InnerText);
                else if (child.LocalName == "r") foreach (XmlNode t in child.ChildNodes) if (t.LocalName == "t") sb.Append(t.InnerText);
            }
            return sb.ToString();
        }

        public static XBook Read(string path)
        {
            using (var fs = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite))
            {
                var head = new byte[2];
                if (fs.Read(head, 0, 2) < 2 || head[0] != 'P' || head[1] != 'K')
                    throw new InvalidDataException("This is not an .xlsx or .xlsm file. Old .xls files, and files with a password, must be opened in Excel and saved as .xlsx first.");
                fs.Position = 0;
                using (var zip = new ZipArchive(fs, ZipArchiveMode.Read)) return Read(zip);
            }
        }

        static XBook Read(ZipArchive zip)
        {
            var book = new XBook();
            XmlDocument wb = Xml(zip, "xl/workbook.xml"), rels = Xml(zip, "xl/_rels/workbook.xml.rels");
            if (wb == null || rels == null) throw new InvalidDataException("This file has no worksheets that can be read.");
            foreach (XmlElement pr in All(wb, "workbookPr")) book.Date1904 = pr.GetAttribute("date1904") == "1" || pr.GetAttribute("date1904") == "true";

            var shared = new List<string>();
            XmlDocument ss = Xml(zip, "xl/sharedStrings.xml");
            if (ss != null) foreach (XmlNode si in All(ss, "si")) shared.Add(RichText(si));

            var dateStyle = new List<bool>();
            var locked = new List<bool>();
            Styles(Xml(zip, "xl/styles.xml"), dateStyle, locked);

            var targets = new Dictionary<string, string>();
            foreach (XmlNode n in rels.DocumentElement.ChildNodes)
            {
                var rel = n as XmlElement;
                if (rel == null) continue;
                string t = rel.GetAttribute("Target");
                targets[rel.GetAttribute("Id")] = t.StartsWith("/") ? t.Substring(1) : "xl/" + t;
            }
            foreach (XmlElement s in All(wb, "sheet"))
            {
                string part;
                if (!targets.TryGetValue(s.GetAttribute("id", RelNs), out part)) continue;
                XmlDocument doc = Xml(zip, part);
                if (doc == null || doc.DocumentElement.LocalName != "worksheet") continue;
                book.Sheets.Add(book.ReadSheet(s.GetAttribute("name"), part, doc, shared, dateStyle, locked));
            }
            return book;
        }

        static void Styles(XmlDocument doc, List<bool> dateStyle, List<bool> locked)
        {
            if (doc == null) return;
            var formats = new Dictionary<string, string>();
            foreach (XmlElement f in All(doc, "numFmt")) formats[f.GetAttribute("numFmtId")] = f.GetAttribute("formatCode");
            foreach (XmlElement group in All(doc, "cellXfs"))
                foreach (XmlNode n in group.ChildNodes)
                {
                    var xf = n as XmlElement;
                    if (xf == null) continue;
                    string id = xf.GetAttribute("numFmtId"), code;
                    int num;
                    int.TryParse(id, out num);
                    bool date = (num >= 14 && num <= 17) || num == 22;
                    if (!date && formats.TryGetValue(id, out code)) date = Regex.IsMatch(Regex.Replace(code, "\"[^\"]*\"|\\[[^\\]]*\\]", ""), "[dy]", RegexOptions.IgnoreCase);
                    dateStyle.Add(date);
                    bool isLocked = true;
                    foreach (XmlNode p in xf.ChildNodes)
                        if (p.LocalName == "protection" && (((XmlElement)p).GetAttribute("locked") == "0" || ((XmlElement)p).GetAttribute("locked") == "false")) isLocked = false;
                    locked.Add(isLocked);
                }
        }

        XSheet ReadSheet(string name, string part, XmlDocument doc, List<string> shared, List<bool> dateStyle, List<bool> locked)
        {
            var sheet = new XSheet { Name = name, Part = part };
            foreach (XmlElement p in All(doc, "sheetProtection")) sheet.Protected = p.GetAttribute("sheet") == "1" || p.GetAttribute("sheet") == "true";
            foreach (XmlElement m in All(doc, "mergeCell"))
            {
                string[] ends = m.GetAttribute("ref").Split(':');
                int r1, c1, r2, c2;
                if (ends.Length == 2 && ParseRef(ends[0], out r1, out c1) && ParseRef(ends[1], out r2, out c2)) sheet.Merges.Add(new[] { r1, c1, r2, c2 });
            }
            foreach (XmlElement c in All(doc, "c"))
            {
                int row, col;
                if (!ParseRef(c.GetAttribute("r"), out row, out col)) continue;
                var cell = new XCell { Row = row, Col = col };
                int style;
                int.TryParse(c.GetAttribute("s"), out style);
                cell.IsDate = style < dateStyle.Count && dateStyle[style];
                cell.Locked = style >= locked.Count || locked[style];
                string type = c.GetAttribute("t"), v = null;
                foreach (XmlNode n in c.ChildNodes)
                {
                    if (n.LocalName == "f") cell.Formula = true;
                    else if (n.LocalName == "v") v = n.InnerText;
                    else if (n.LocalName == "is") cell.Text = RichText(n);
                }
                if (v != null)
                {
                    int index;
                    if (type == "s") cell.Text = int.TryParse(v, out index) && index < shared.Count ? shared[index] : "";
                    else if (type == "str" || type == "e") cell.Text = v;
                    else if (type == "b") cell.Text = v == "1" ? "Yes" : "No";
                    else
                    {
                        double d;
                        if (double.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out d) && Math.Abs(d) < 1e24)
                        {
                            if (cell.IsDate && d > 0 && d < 2900000) cell.Text = Dates.Show(DateTime.FromOADate(d + (Date1904 ? 1462 : 0)));
                            else { cell.Number = Math.Round((decimal)d, 4); cell.Text = Num.Raw(cell.Number.Value); }
                        }
                    }
                }
                sheet.Cells[XSheet.Id(row, col)] = cell;
            }
            return sheet;
        }

        /// <summary>Copies a workbook and changes only the listed cells. Everything else stays byte for byte or node for node.</summary>
        public static void Patch(string source, string target, Dictionary<string, Dictionary<string, object>> bySheet)
        {
            XBook book = Read(source);
            string tmp = target + ".tmp";
            File.Copy(source, tmp, true);
            File.SetAttributes(tmp, FileAttributes.Normal);
            try
            {
                using (ZipArchive zip = ZipFile.Open(tmp, ZipArchiveMode.Update))
                {
                    foreach (var pair in bySheet)
                    {
                        XSheet sheet = book.Sheets.First(s => s.Name == pair.Key);
                        XmlDocument doc = Xml(zip, sheet.Part);
                        var rows = All(doc, "row").Cast<XmlElement>().Where(r => r.HasAttribute("r")).ToDictionary(r => int.Parse(r.GetAttribute("r")));
                        foreach (var cell in pair.Value) SetCell(doc, sheet, rows, cell.Key, cell.Value, book.Date1904);
                        Replace(zip, sheet.Part, doc);
                    }
                    XmlDocument wb = Xml(zip, "xl/workbook.xml");
                    XmlElement calc = All(wb, "calcPr").Cast<XmlElement>().FirstOrDefault();
                    if (calc != null) { calc.SetAttribute("fullCalcOnLoad", "1"); Replace(zip, "xl/workbook.xml", wb); }
                }
                if (File.Exists(target)) File.Delete(target);
                File.Move(tmp, target);
            }
            finally { if (File.Exists(tmp)) File.Delete(tmp); }
        }

        static void Replace(ZipArchive zip, string part, XmlDocument doc)
        {
            zip.GetEntry(part).Delete();
            using (Stream s = zip.CreateEntry(part, CompressionLevel.Optimal).Open())
            using (XmlWriter w = XmlWriter.Create(s, new XmlWriterSettings { Encoding = new UTF8Encoding(false) })) doc.Save(w);
        }

        static void SetCell(XmlDocument doc, XSheet sheet, Dictionary<int, XmlElement> rows, string address, object value, bool date1904)
        {
            int row, col;
            if (!ParseRef(address, out row, out col)) throw new InvalidDataException("Bad cell address: " + address);
            string prefix = doc.DocumentElement.Prefix;
            XmlElement rowEl;
            if (!rows.TryGetValue(row, out rowEl))
            {
                rowEl = doc.CreateElement(prefix, "row", Ns);
                rowEl.SetAttribute("r", row.ToString());
                XmlElement data = All(doc, "sheetData").Cast<XmlElement>().First();
                XmlNode after = rows.Where(r => r.Key > row).OrderBy(r => r.Key).Select(r => (XmlNode)r.Value).FirstOrDefault();
                data.InsertBefore(rowEl, after);
                rows[row] = rowEl;
            }
            XmlElement c = null;
            XmlNode next = null;
            foreach (XmlNode n in rowEl.ChildNodes)
            {
                var el = n as XmlElement;
                int r2, c2;
                if (el == null || el.LocalName != "c" || !ParseRef(el.GetAttribute("r"), out r2, out c2)) continue;
                if (c2 == col) { c = el; break; }
                if (c2 > col) { next = el; break; }
            }
            if (c == null)
            {
                c = doc.CreateElement(prefix, "c", Ns);
                c.SetAttribute("r", ColName(col) + row);
                rowEl.InsertBefore(c, next);
            }
            foreach (XmlNode n in c.ChildNodes.Cast<XmlNode>().ToList()) c.RemoveChild(n);
            c.RemoveAttribute("t");
            XCell known = sheet.At(row, col);
            if (value is DateTime && known != null && known.IsDate)
                value = (decimal)((DateTime)value).ToOADate() - (date1904 ? 1462 : 0);
            else if (value is DateTime) value = Dates.Show((DateTime)value);
            if (value is decimal)
            {
                XmlElement v = doc.CreateElement(prefix, "v", Ns);
                v.InnerText = ((decimal)value).ToString(CultureInfo.InvariantCulture);
                c.AppendChild(v);
                return;
            }
            c.SetAttribute("t", "inlineStr");
            XmlElement s = doc.CreateElement(prefix, "is", Ns), t = doc.CreateElement(prefix, "t", Ns);
            t.SetAttribute("space", "http://www.w3.org/XML/1998/namespace", "preserve");
            t.InnerText = CleanXml((string)value);
            s.AppendChild(t);
            c.AppendChild(s);
        }

        public static string CleanXml(string s) { return new string(s.Where(ch => ch >= ' ' || ch == '\n' || ch == '\r' || ch == '\t').ToArray()); }

        /// <summary>Writes a simple new workbook. Cells are strings or decimals; style 1 is bold, 2 is a number, 3 is a bold number.</summary>
        public static void Write(string path, string sheetName, double[] widths, List<object[]> rows, List<int> boldRows)
        {
            var sb = new StringBuilder("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><worksheet xmlns=\"" + Ns + "\"><sheetViews><sheetView workbookViewId=\"0\"><pane ySplit=\"1\" topLeftCell=\"A2\" activePane=\"bottomLeft\" state=\"frozen\"/></sheetView></sheetViews><cols>");
            for (int i = 0; i < widths.Length; i++) sb.AppendFormat(CultureInfo.InvariantCulture, "<col min=\"{0}\" max=\"{0}\" width=\"{1}\" customWidth=\"1\"/>", i + 1, widths[i]);
            sb.Append("</cols><sheetData>");
            for (int r = 0; r < rows.Count; r++)
            {
                bool bold = boldRows.Contains(r);
                sb.Append("<row r=\"" + (r + 1) + "\">");
                for (int c = 0; c < rows[r].Length; c++)
                {
                    object v = rows[r][c];
                    if (v == null || (v as string) == "") continue;
                    string at = ColName(c + 1) + (r + 1);
                    if (v is decimal) sb.Append("<c r=\"" + at + "\" s=\"" + (bold ? 3 : 2) + "\"><v>" + ((decimal)v).ToString(CultureInfo.InvariantCulture) + "</v></c>");
                    else sb.Append("<c r=\"" + at + "\" s=\"" + (bold ? 1 : 0) + "\" t=\"inlineStr\"><is><t xml:space=\"preserve\">" + System.Security.SecurityElement.Escape(CleanXml((string)v)) + "</t></is></c>");
                }
                sb.Append("</row>");
            }
            sb.Append("</sheetData></worksheet>");
            string tmp = path + ".tmp";
            if (File.Exists(tmp)) File.Delete(tmp);
            const string head = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>";
            const string pkg = "http://schemas.openxmlformats.org/package/2006/";
            const string type = "application/vnd.openxmlformats-officedocument.spreadsheetml.";
            using (ZipArchive zip = ZipFile.Open(tmp, ZipArchiveMode.Create))
            {
                Action<string, string> add = (name, text) => { using (var w = new StreamWriter(zip.CreateEntry(name).Open(), new UTF8Encoding(false))) w.Write(text); };
                add("[Content_Types].xml", head + "<Types xmlns=\"" + pkg + "content-types\"><Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/><Default Extension=\"xml\" ContentType=\"application/xml\"/><Override PartName=\"/xl/workbook.xml\" ContentType=\"" + type + "sheet.main+xml\"/><Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"" + type + "worksheet+xml\"/><Override PartName=\"/xl/styles.xml\" ContentType=\"" + type + "styles+xml\"/></Types>");
                add("_rels/.rels", head + "<Relationships xmlns=\"" + pkg + "relationships\"><Relationship Id=\"rId1\" Type=\"" + RelNs + "/officeDocument\" Target=\"xl/workbook.xml\"/></Relationships>");
                add("xl/workbook.xml", head + "<workbook xmlns=\"" + Ns + "\" xmlns:r=\"" + RelNs + "\"><sheets><sheet name=\"" + sheetName + "\" sheetId=\"1\" r:id=\"rId1\"/></sheets></workbook>");
                add("xl/_rels/workbook.xml.rels", head + "<Relationships xmlns=\"" + pkg + "relationships\"><Relationship Id=\"rId1\" Type=\"" + RelNs + "/worksheet\" Target=\"worksheets/sheet1.xml\"/><Relationship Id=\"rId2\" Type=\"" + RelNs + "/styles\" Target=\"styles.xml\"/></Relationships>");
                add("xl/styles.xml", head + "<styleSheet xmlns=\"" + Ns + "\"><numFmts count=\"1\"><numFmt numFmtId=\"164\" formatCode=\"[&gt;=10000000]##\\,##\\,##\\,##0.##;[&gt;=100000]##\\,##\\,##0.##;##,##0.##\"/></numFmts><fonts count=\"2\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font><font><b/><sz val=\"11\"/><name val=\"Calibri\"/></font></fonts><fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill></fills><borders count=\"1\"><border/></borders><cellStyleXfs count=\"1\"><xf/></cellStyleXfs><cellXfs count=\"4\"><xf applyAlignment=\"1\"><alignment wrapText=\"1\" vertical=\"top\"/></xf><xf fontId=\"1\" applyFont=\"1\"/><xf numFmtId=\"4\" applyNumberFormat=\"1\"/><xf numFmtId=\"4\" fontId=\"1\" applyNumberFormat=\"1\" applyFont=\"1\"/></cellXfs></styleSheet>");
                add("xl/worksheets/sheet1.xml", sb.ToString());
            }
            if (File.Exists(path)) File.Delete(path);
            File.Move(tmp, path);
        }
    }
}
