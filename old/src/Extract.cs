using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.ComponentModel;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace Aoc4
{
    /// <summary>A piece of text on a line. X is its right edge, or the column number in a spreadsheet.</summary>
    public class Tok
    {
        public string Text;
        public double Left, X;
        public decimal? Number;
    }

    public class Line
    {
        public string Where;
        public List<Tok> Toks = new List<Tok>();
    }

    /// <summary>One figure found in a file or in Tally, with the form field it should go to.</summary>
    public class Found : INotifyPropertyChanged
    {
        string target = "", cy = "", py = "";
        public string Label { get; set; }
        public string Where { get; set; }
        public string Hint { get; set; }
        /// <summary>Tally and trial balance amounts are credit positive and turn sign for debit heads.</summary>
        public bool CreditPositive;
        public bool Scanned;
        public string Cy { get { return cy; } set { cy = value; Changed("Cy"); } }
        public string Py { get { return py; } set { py = value; Changed("Py"); } }
        public string Target { get { return target; } set { target = value ?? ""; Changed("Target"); } }
        public event PropertyChangedEventHandler PropertyChanged;
        void Changed(string n) { if (PropertyChanged != null) PropertyChanged(this, new PropertyChangedEventArgs(n)); }
    }

    public class FoundSet
    {
        public string Source;
        public bool Ledgers;
        public decimal Unit = 1;
        public List<Found> Rows = new List<Found>();
        public List<string> Notes = new List<string>();
    }

    public static class Extract
    {
        static readonly Dictionary<string, string> Contexts = new Dictionary<string, string>
        {
            { "non current liabilities", "ncl" }, { "current liabilities", "cl" }, { "non current assets", "nca" }, { "current assets", "ca" },
            { "shareholders funds", "eq" }, { "shareholder s funds", "eq" }, { "shareholders fund", "eq" }, { "equity", "eq" }, { "equity and liabilities", "eq" },
            { "income", "inc" }, { "incomes", "inc" }, { "revenue", "inc" }, { "expenses", "exp" }, { "expenditure", "exp" }, { "assets", "nca" }
        };

        static readonly ConcurrentDictionary<string, string> normals = new ConcurrentDictionary<string, string>();
        static readonly ConcurrentDictionary<string, HashSet<string>> words = new ConcurrentDictionary<string, HashSet<string>>();

        public static string Normal(string s)
        {
            if (normals.Count > 50000) normals.Clear();
            return normals.GetOrAdd(s, Clean);
        }

        static HashSet<string> Words(string s)
        {
            if (words.Count > 50000) words.Clear();
            return words.GetOrAdd(s, t => new HashSet<string>(t.Split(' ').Select(Stem)));
        }

        static string Clean(string s)
        {
            s = s.ToLowerInvariant().Replace("&", " and ").Replace("amortisation", "amortization");
            s = Regex.Replace(s, @"^\s*(\(?([ivx]+|[a-z]|\d{1,2})[\).]\s*|\([ivx\d]+\)\s*)+", "");
            s = Regex.Replace(s, @"\(?\brefer\b.*$|\bnote\s*(no\.?)?\s*\d+.*$|\(\s*[ivx]+\s*[-+][^)]*\)", "");
            s = Regex.Replace(s, "[^a-z0-9]+", " ");
            return s.Trim();
        }

        static decimal UnitIn(string text)
        {
            Match m = Regex.Match(text.ToLowerInvariant().Replace("'", ""), @"\bin\s+(rs\.?|inr|rupees|\u20b9)?\s*(in\s+)?(hundreds?|thousands?|lakhs?|lacs?|millions?|crores?|000s?)\b");
            if (!m.Success) return 1;
            string u = m.Groups[3].Value;
            if (u.StartsWith("hund")) return 100;
            if (u.StartsWith("thou") || u.StartsWith("000")) return 1000;
            if (u.StartsWith("mill")) return 1000000;
            if (u.StartsWith("cror")) return 10000000;
            return 100000;
        }

        public static FoundSet File(string path)
        {
            string ext = Path.GetExtension(path).ToLowerInvariant();
            if (ext == ".pdf") return PdfSource.Read(path);
            var lines = ext == ".csv" || ext == ".txt" ? Csv(path) : Sheets(XBook.Read(path));
            return FromLines(lines, Path.GetFileName(path), false);
        }

        static List<Line> Sheets(XBook book)
        {
            var lines = new List<Line>();
            foreach (XSheet s in book.Sheets)
                foreach (var row in s.Cells.Values.Where(c => c.Text.Trim().Length > 0).GroupBy(c => c.Row))
                {
                    var line = new Line { Where = s.Name };
                    foreach (XCell c in row) line.Toks.Add(new Tok { Text = c.Text.Trim(), Left = c.Col, X = c.Col, Number = c.Number ?? Num.Parse(c.Text) });
                    lines.Add(line);
                }
            return lines;
        }

        static List<Line> Csv(string path)
        {
            var lines = new List<Line>();
            foreach (string raw in System.IO.File.ReadAllLines(path, Encoding.Default))
            {
                var line = new Line { Where = Path.GetFileName(path) };
                int col = 0;
                foreach (Match m in Regex.Matches(raw, "(?:^|,)(?:\"((?:[^\"]|\"\")*)\"|([^,]*))"))
                {
                    col++;
                    string text = (m.Groups[1].Success ? m.Groups[1].Value.Replace("\"\"", "\"") : m.Groups[2].Value).Trim();
                    if (text.Length > 0) line.Toks.Add(new Tok { Text = text, Left = col, X = col, Number = Num.Parse(text) });
                }
                if (line.Toks.Count > 0) lines.Add(line);
            }
            return lines;
        }

        public static FoundSet FromLines(List<Line> lines, string source, bool scanned)
        {
            var set = new FoundSet { Source = source };
            if (scanned) set.Notes.Add("These figures were read from a scan. Compare each one with the document.");
            foreach (var part in lines.GroupBy(l => l.Where))
            {
                decimal unit = part.Select(l => UnitIn(string.Join(" ", l.Toks.Select(t => t.Text)))).FirstOrDefault(u => u != 1);
                if (unit > 1 && set.Unit == 1) set.Unit = unit;
                Page(part.ToList(), set, scanned);
            }
            if (set.Unit > 1) set.Notes.Add("The document is rounded, so converted figures are not exact rupees. Use the accounts in full rupees if you can.");

            var used = new HashSet<string>();
            foreach (Found f in set.Rows)
                if (f.Target.Length > 0 && !set.Ledgers && !used.Add(f.Target)) { f.Hint = "Already found above"; f.Target = ""; }
            return set;
        }

        static readonly Regex YearRx = new Regex(@"\b(?:31|30|29|28)(?:st|th)?[\s./-]*(?:mar(?:ch)?|jun(?:e)?|sep(?:t(?:ember)?)?|dec(?:ember)?|0?3|0?6|0?9|12)[\s,./-]*(20\d\d|\d\d)\b|\b(20\d\d)\s*[-/\u2013]\s*(\d\d|20\d\d)\b", RegexOptions.IgnoreCase);

        static int YearOf(string s)
        {
            Match m = YearRx.Match(s);
            if (!m.Success) return 0;
            if (m.Groups[1].Success) { int y = int.Parse(m.Groups[1].Value); return y < 100 ? 2000 + y : y; }
            int end = int.Parse(m.Groups[3].Value);
            return end < 100 ? 2000 + end : end;
        }

        static void Page(List<Line> lines, FoundSet set, bool scanned)
        {
            double cyX = -1, pyX = -1, noteX = -1, drX = -1, crX = -1;
            int header = -1;
            for (int i = 0; i < lines.Count && header < 0; i++)
            {
                var years = lines[i].Toks.Select(t => new { t, y = YearOf(t.Text) }).Where(a => a.y > 0 && a.t.Text.Length < 45).GroupBy(a => a.y).OrderByDescending(g => g.Key).ToList();
                if (years.Count >= 2) { cyX = years[0].Last().t.X; pyX = years[1].Last().t.X; header = i; }
                Tok dr = lines[i].Toks.FirstOrDefault(t => Regex.IsMatch(t.Text, @"^debit\b", RegexOptions.IgnoreCase)), cr = lines[i].Toks.FirstOrDefault(t => Regex.IsMatch(t.Text, @"^credit\b", RegexOptions.IgnoreCase));
                if (dr != null && cr != null) { drX = dr.X; crX = cr.X; header = i; set.Ledgers = true; }
            }
            foreach (Line l in lines.Take(Math.Max(header + 3, 12)))
            {
                Tok n = l.Toks.FirstOrDefault(t => Regex.IsMatch(t.Text, @"^(note|notes|sch|schedule)\b\.?(\s*no\.?s?)?$", RegexOptions.IgnoreCase));
                if (n != null) { noteX = n.X; break; }
            }
            if (cyX < 0 && drX < 0)
            {
                var pairs = lines.Select(l => l.Toks.Where(t => t.Number.HasValue && !SmallInt(t)).ToList()).Where(n => n.Count >= 2).ToList();
                if (pairs.Count > 0) { cyX = Median(pairs.Select(p => p[p.Count - 2].X)); pyX = Median(pairs.Select(p => p[p.Count - 1].X)); }
                else
                {
                    var single = lines.SelectMany(l => l.Toks.Where(t => t.Number.HasValue && !SmallInt(t))).ToList();
                    if (single.Count == 0) return;
                    cyX = Median(single.Select(t => t.X));
                }
            }

            string ctx = "", pending = "";
            for (int i = header + 1; i < lines.Count; i++)
            {
                Line l = lines[i];
                var label = new List<string>();
                foreach (Tok t in l.Toks)
                {
                    if (t.Number.HasValue) { if (label.Count > 0) break; continue; }
                    if (Regex.IsMatch(t.Text, @"^[\(\[]?([ivxIVX]+|[a-zA-Z]|\d{1,2})[\)\].]*$") && label.Count == 0) continue;
                    if (Regex.IsMatch(t.Text, "[A-Za-z]{2}")) label.Add(t.Text);
                }
                string text = string.Join(" ", label).Trim(), normal = Normal(text), newCtx;
                bool heading = Contexts.TryGetValue(normal, out newCtx);
                if (heading) ctx = newCtx;

                decimal? cy = null, py = null;
                foreach (Tok t in l.Toks.Where(t => t.Number.HasValue))
                {
                    if (drX >= 0)
                    {
                        if (Math.Abs(t.X - drX) <= Math.Abs(t.X - crX)) cy = (cy ?? 0) - t.Number; else cy = (cy ?? 0) + t.Number;
                        continue;
                    }
                    double dc = Math.Abs(t.X - cyX), dp = pyX >= 0 ? Math.Abs(t.X - pyX) : double.MaxValue, dn = noteX >= 0 ? Math.Abs(t.X - noteX) : double.MaxValue;
                    double near = Math.Min(dc, dp), limit = pyX >= 0 ? Math.Abs(cyX - pyX) * 0.5 : double.MaxValue;
                    if (near > limit || (dn < near) || (SmallInt(t) && near > limit * 0.5)) continue;
                    if (dc <= dp) cy = t.Number; else py = t.Number;
                }
                if (!cy.HasValue && !py.HasValue)
                {
                    string missed = scanned && !heading && drX < 0 ? Match(normal, ctx) : "";
                    if (missed.Length > 0 && !Form.ByKey[missed].IsTotal)
                        set.Rows.Add(new Found { Label = text, Where = l.Where, Hint = "Not read. Type it in.", Scanned = true, Target = missed });
                    pending = heading || text.Length == 0 || label.Count == 0 ? "" : text;
                    continue;
                }
                if (text.Length == 0) { if (pending.Length == 0) continue; text = pending; normal = Normal(text); pending = ""; }
                bool ledger = drX >= 0;
                var f = new Found { Label = text, Where = l.Where, Hint = "", Scanned = scanned, CreditPositive = ledger, Cy = cy.HasValue ? Num.Show(cy.Value) : "", Py = py.HasValue ? Num.Show(py.Value) : "" };
                if (ledger)
                {
                    if (Regex.IsMatch(normal, @"^(grand )?total")) continue;
                    f.Target = Ledger.Guess(text, "");
                }
                else
                {
                    f.Target = Match(normal, ctx);
                    if (scanned && pyX >= 0 && (!cy.HasValue || !py.HasValue)) f.Hint = "One figure was not read";
                    if (f.Target.Length == 0 && pending.Length > 0) f.Target = Match(Normal(pending + " " + text), ctx);
                    if (f.Target.Length == 0 && normal == "total") f.Target = ctx == "cl" || ctx == "ncl" || ctx == "eq" ? "bs.total_el" : ctx == "ca" || ctx == "nca" ? "bs.total_a" : "";
                }
                pending = "";
                set.Rows.Add(f);
            }
        }

        static bool SmallInt(Tok t) { return t.Number.HasValue && t.Number.Value > 0 && t.Number.Value < 100 && !t.Text.Contains(",") && Regex.IsMatch(t.Text, @"^\d{1,2}(\.\d)?$"); }

        static double Median(IEnumerable<double> values)
        {
            var v = values.OrderBy(x => x).ToList();
            return v[v.Count / 2];
        }

        /// <summary>Finds the form row for a label, using the heading above it to tell apart rows with the same name.</summary>
        public static string Match(string normal, string ctx)
        {
            if (normal.Length < 3) return "";
            string best = "";
            double score = 0;
            foreach (Row r in Form.Rows)
            {
                if (!r.IsYear && r.Aliases.Count == 0) continue;
                if (!r.Cols.Any(c => c.Type == "amt" || c.Type == "dec")) continue;
                if (r.Section.Id != "bs" && r.Section.Id != "pl" && r.Section.Id != "bsparam") continue;
                bool ctxOk = r.Ctx.Length == 0 || ctx.Length == 0 || r.Ctx == ctx;
                double s = ctxOk || r.Ctx == "eq" || r.Ctx == "inc" || r.Ctx == "exp" ? Alike(normal, Normal(r.Label)) : 0;
                if (normal == Normal(r.Label)) s = 1;
                foreach (string a in r.Aliases)
                {
                    if (a.StartsWith("~")) { if (r.Ctx.Length > 0 && r.Ctx == ctx && normal == Normal(a.Substring(1))) s = 1; }
                    else if (normal == Normal(a)) s = Math.Max(s, ctxOk ? 1 : 0.9);
                    else if (ctxOk) s = Math.Max(s, Alike(normal, Normal(a)) * 0.98);
                }
                if (s > score) { score = s; best = r.Key; }
            }
            return score >= 0.8 ? best : "";
        }

        public static double Alike(string a, string b)
        {
            if (a == b) return 1;
            HashSet<string> x = Words(a), y = Words(b);
            if (x.Contains("non") != y.Contains("non") || x.Contains("total") != y.Contains("total") || x.Contains("before") != y.Contains("before") || x.Contains("due") != y.Contains("due")) return 0;
            int both = x.Count(y.Contains);
            return both == 0 ? 0 : (double)both / (x.Count + y.Count - both);
        }

        static string Stem(string w) { return w.Length > 3 && w.EndsWith("s") && !w.EndsWith("ss") ? w.Substring(0, w.Length - 1) : w; }

        /// <summary>Copies the chosen rows into the filing. Rows with the same target are added together.</summary>
        public static int Apply(FoundSet set, Filing f)
        {
            int count = 0;
            foreach (var g in set.Rows.Where(r => r.Target.Length > 0).GroupBy(r => r.Target))
            {
                Row row = Form.ByKey[g.Key];
                foreach (Col col in row.Cols)
                {
                    if (col.Suffix == "py" && !row.IsYear) continue;
                    var parts = g.Select(r => new { r, v = Num.Parse(col.Suffix == "py" ? r.Py : r.Cy) }).Where(a => a.v.HasValue).ToList();
                    if (parts.Count == 0) continue;
                    decimal sum = parts.Sum(a => a.r.CreditPositive && row.Nature == "dr" ? -a.v.Value : a.v.Value);
                    if (col.Type == "amt") sum *= set.Unit;
                    string key = row.CellKey(col);
                    if (row.IsTotal) { f.Stated[key] = Num.Raw(sum); continue; }
                    f.Set(key, Num.Raw(sum), set.Source + ": " + string.Join(", ", parts.Select(a => a.r.Label).Distinct().Take(6)));
                    f.Unconfirmed.Remove(key);
                    if (parts.Any(a => a.r.Scanned)) f.Unconfirmed.Add(key);
                    count++;
                }
            }
            return count;
        }
    }

    public static class Ledger
    {
        static readonly string[][] ByName =
        {
            new[] { @"share capital", "bs.share_capital" }, new[] { @"securities premium|general reserve|surplus|retained|profit (and|&) loss|p ?& ?l a", "bs.reserves" },
            new[] { @"depreciation|amorti[sz]ation", "pl.depr" }, new[] { @"director.*(remuneration|salary)|managerial", "pl.mgr_rem" },
            new[] { @"audit(or)?s?'?.*(fee|remuneration)|payment to auditor", "pl.audit_fee" },
            new[] { @"salar|wages|bonus|staff|employee|provident fund contribution|esi? contribution|gratuity exp", "pl.employee" },
            new[] { @"insurance", "pl.insurance" }, new[] { @"electric|power|fuel|diesel", "pl.power" },
            new[] { @"interest (on|paid)|bank charges|loan processing|finance (cost|charge)", "pl.finance" },
            new[] { @"interest (received|income|on fd|on fixed)", "pl.oi_int" }, new[] { @"dividend (received|income)", "pl.oi_div" },
            new[] { @"income tax|current tax", "pl.cur_tax" }, new[] { @"deferred tax", "pl.def_tax" }
        };

        static readonly Dictionary<string, string> ByGroup = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
        {
            { "Capital Account", "bs.share_capital" }, { "Reserves & Surplus", "bs.reserves" }, { "Secured Loans", "bs.lt_borrow" }, { "Unsecured Loans", "bs.lt_borrow" }, { "Loans (Liability)", "bs.lt_borrow" },
            { "Bank OD A/c", "bs.st_borrow" }, { "Bank OCC A/c", "bs.st_borrow" }, { "Sundry Creditors", "bs.tp_other" }, { "Duties & Taxes", "bs.other_cl" }, { "Provisions", "bs.st_prov" }, { "Current Liabilities", "bs.other_cl" },
            { "Fixed Assets", "bs.ppe" }, { "Investments", "bs.nc_inv" }, { "Stock-in-Hand", "bs.inventory" }, { "Sundry Debtors", "bs.receivables" }, { "Cash-in-Hand", "bs.cash" }, { "Bank Accounts", "bs.cash" },
            { "Loans & Advances (Asset)", "bs.st_loans" }, { "Deposits (Asset)", "bs.other_ca" }, { "Current Assets", "bs.other_ca" }, { "Misc. Expenses (ASSET)", "bs.other_nca" },
            { "Purchase Accounts", "pl.purchases" }, { "Direct Expenses", "pl.other_exp" }, { "Indirect Expenses", "pl.other_exp" }, { "Direct Incomes", "pl.d_service" }, { "Indirect Incomes", "pl.oi_oth" }
        };

        public static bool Knows(string group) { return ByGroup.ContainsKey(group) || group.Equals("Sales Accounts", StringComparison.OrdinalIgnoreCase); }

        /// <summary>Suggests a head from the Tally group first, then from the ledger's name.</summary>
        public static string Guess(string name, string group)
        {
            string low = name.ToLowerInvariant(), hit = "";
            foreach (var p in ByName) if (Regex.IsMatch(low, p[0])) { hit = p[1]; break; }
            string byGroup;
            if (string.Equals(group, "Sales Accounts", StringComparison.OrdinalIgnoreCase)) return "";
            if (!ByGroup.TryGetValue(group ?? "", out byGroup)) return hit;
            bool expense = group.EndsWith("Expenses", StringComparison.OrdinalIgnoreCase), income = group.EndsWith("Incomes", StringComparison.OrdinalIgnoreCase);
            if (expense && hit.StartsWith("pl.") && !hit.StartsWith("pl.oi_")) return hit;
            if (income && hit.StartsWith("pl.oi_")) return hit;
            if (income && low.Contains("interest")) return "pl.oi_int";
            if (byGroup == "bs.share_capital" && hit == "bs.reserves") return hit;
            return byGroup;
        }
    }
}
