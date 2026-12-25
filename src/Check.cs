using System;
using System.Collections.Generic;
using System.Linq;
using System.Text.RegularExpressions;

namespace Aoc4
{
    public class Issue
    {
        public bool Error;
        public string Key, Text;
        public Section Section { get { Col c; Row r = Form.Find(Key, out c); return r == null ? null : r.Section; } }
    }

    public static class Check
    {
        const string Cin = @"^[LU]\d{5}[A-Z]{2}\d{4}[A-Z]{3}\d{6}$";
        const string Pan = @"^[A-Z]{5}\d{4}[A-Z]$";
        const string Din = @"^\d{8}$";

        public static List<Issue> Run(Filing f)
        {
            var issues = new List<Issue>();
            Action<string, string> error = (k, t) => issues.Add(new Issue { Error = true, Key = k, Text = t });
            Action<string, string> warn = (k, t) => issues.Add(new Issue { Key = k, Text = t });

            Values(f, error);
            Company(f, error, warn);
            Order(f, error, warn);
            Figures(f, error, warn);

            foreach (string k in f.Unconfirmed) error(k, Form.LabelOf(k) + ": read from a scan. Compare it with the document and tick it.");
            foreach (var s in f.Stated)
            {
                decimal? theirs = Num.Parse(s.Value);
                decimal ours = f.Zero(s.Key);
                if (theirs.HasValue && Math.Abs(theirs.Value - ours) > 1m)
                    error(s.Key, Form.LabelOf(s.Key) + ": the document shows " + Num.Show(theirs.Value) + " but the lines here add up to " + Num.Show(ours) + ".");
            }
            return issues.OrderByDescending(i => i.Error).ToList();
        }

        static void Values(Filing f, Action<string, string> error)
        {
            bool lastYear = Form.Rows.Any(r => r.IsYear && !r.IsTotal && f.Get(r.Key + ".py").Length > 0);
            foreach (Section s in Form.Sections)
                foreach (bool previous in new[] { false, true })
                {
                    if (previous && !lastYear) continue;
                    var empty = s.Rows.SelectMany(r => r.Cols.Where(c => r.ZeroIfNone(c) && (c.Suffix == "py") == previous).Select(r.CellKey)).Where(k => f.Get(k).Length == 0).ToList();
                    if (empty.Count > 0)
                        error(empty[0], (empty.Count == 1 ? "1 amount box is" : empty.Count + " amount boxes are") + " empty" + (previous ? " for the previous year" : "") + ". MCA needs a figure in each, with 0 where nothing applies.");
                }
            foreach (Row r in Form.Rows)
            {
                if (r.IsTotal) continue;
                foreach (Col c in r.Cols)
                {
                    string key = r.CellKey(c), v = f.Get(key), label = Form.LabelOf(key);
                    if (v.Length == 0)
                    {
                        bool must = r.Required || (r.IfKey.Length > 0 && !r.Auto);
                        if (must && f.Applies(r) && c.Suffix != "py") error(key, label + " is missing.");
                        continue;
                    }
                    if (c.Type == "date" && !Dates.Parse(v).HasValue) error(key, label + ": use a date like 31/03/2026.");
                    if (c.Type == "amt" || c.Type == "num" || c.Type == "pct" || c.Type == "dec")
                    {
                        decimal? n = Num.Parse(v);
                        if (!n.HasValue) error(key, label + ": this is not a number.");
                        else if (n.Value < 0 && !r.Negative) error(key, label + " cannot be negative.");
                        else if (c.Type == "num" && n.Value != Math.Truncate(n.Value)) error(key, label + " must be a whole number.");
                        else if (c.Type == "pct" && n.Value > 100 && r.Key.StartsWith("p.")) error(key, label + " cannot be more than 100.");
                    }
                }
            }
        }

        static void Company(Filing f, Action<string, string> error, Action<string, string> warn)
        {
            string cin = f.Get("co.cin");
            if (cin.Length > 0 && !Regex.IsMatch(cin, Cin)) error("co.cin", "The CIN is not in the right format, for example U12345DL2010PTC123456.");
            string mail = f.Get("co.email");
            if (mail.Length > 0 && !Regex.IsMatch(mail, @"^[^@\s]+@[^@\s]+\.[^@\s]+$")) error("co.email", "The e-mail ID does not look right.");
            foreach (string k in new[] { "aud.pan", "sa.pan" })
                if (f.Get(k).Length > 0 && !Regex.IsMatch(f.Get(k), Pan)) error(k, Form.LabelOf(k) + ": a PAN looks like ABCDE1234F.");
            foreach (string g in new[] { "sign", "brsign" })
            {
                bool any = false;
                for (int i = 1; Form.ByKey.ContainsKey(g + "." + i); i++)
                {
                    string p = g + "." + i + ".", id = f.Get(p + "id");
                    var parts = new[] { "id", "name", "role", "date" };
                    if (parts.All(x => f.Get(p + x).Length == 0)) continue;
                    any = true;
                    foreach (string x in parts) if (f.Get(p + x).Length == 0) error(p + x, Form.LabelOf(p + x) + " is missing.");
                    if (id.Length > 0 && !Regex.IsMatch(id, Din) && !Regex.IsMatch(id, Pan)) error(p + "id", Form.LabelOf(p + "id") + ": a DIN has 8 digits and a PAN looks like ABCDE1234F.");
                }
                if (!any) error(g + ".1.id", (g == "sign" ? "Nobody is listed as signing the financial statements." : "Nobody is listed as signing the Board's report."));
            }
            string industry = f.Get("gen.industry");
            bool exempt = industry.StartsWith("Banking") || industry.StartsWith("Insurance") || industry.StartsWith("Non-banking");
            if (!exempt && (cin.StartsWith("L") || f.Zero("eq.close.paid") + f.Zero("pr.close.paid") >= 50000000m || f.Zero("pl.revenue.cy") >= 1000000000m))
                warn("co.cin", "This company may need AOC-4 XBRL and not AOC-4. It is listed, or has paid-up capital of Rs 5 crore or more, or turnover of Rs 100 crore or more.");
        }

        static void Order(Filing f, Action<string, string> error, Action<string, string> warn)
        {
            Func<string, DateTime?> d = k => Dates.Parse(f.Get(k));
            DateTime? from = d("fy.from"), to = d("fy.to"), board = d("bd.date"), audit = d("au.date"), agm = d("agm.date"), report = d("br.date"), due = d("agm.due");
            if (from.HasValue && from < new DateTime(2014, 4, 1)) error("fy.from", "This form is for years that start on or after 01/04/2014.");
            if (from.HasValue && to.HasValue)
            {
                if (to <= from) error("fy.to", "The financial year must end after it starts.");
                else if (to > from.Value.AddMonths(18)) error("fy.to", "The financial year is longer than 18 months.");
            }
            foreach (string k in new[] { "bd.date", "bd.adj_date", "bd.order_date", "br.date", "au.date", "agm.date", "sa.date", "dec.res_date" })
                if (d(k) > DateTime.Today) error(k, Form.LabelOf(k) + " cannot be in the future.");
            if (to.HasValue && board < to) error("bd.date", "The Board approved the statements before the year ended.");
            if (board.HasValue && report < board) error("br.date", "The Board's report cannot be approved before the financial statements.");
            for (int i = 1; Form.ByKey.ContainsKey("sign." + i); i++)
            {
                string k = "sign." + i + ".date";
                DateTime? signed = d(k);
                if (signed > DateTime.Today) error(k, Form.LabelOf(k) + " cannot be in the future.");
                if (audit < signed) error("au.date", "The auditors cannot sign before the directors sign the financial statements.");
                if (board.HasValue && signed.HasValue && signed != board) warn(k, Form.LabelOf(k) + " is not the date of the Board meeting. MCA's kit does not expect a later date, so check this on the website.");
            }
            for (int i = 1; Form.ByKey.ContainsKey("brsign." + i); i++)
            {
                string k = "brsign." + i + ".date";
                if (d(k) > DateTime.Today) error(k, Form.LabelOf(k) + " cannot be in the future.");
                if (d(k) < report) error(k, "The Board's report cannot be signed before the meeting that approved it.");
            }

            string nature = f.Get("bd.nature"), held = f.Get("agm.held");
            bool opc = Regex.IsMatch(f.Get("co.cin"), "OPC");
            if (nature.StartsWith("Revised"))
            {
                foreach (string k in new[] { "bd.revision", "bd.inc28", "bd.aoc4", "bd.order_date" })
                    if (f.Get(k).Length == 0) error(k, Form.LabelOf(k) + " is needed for revised statements.");
                if (nature.Contains("130") && f.Get("bd.revision").Length > 0 && f.Get("bd.revision") != "Both") error("bd.revision", "A revision under section 130 must be \"Both\".");
            }
            else if (f.Get("bd.prov_filed") == "Yes" && f.Get("bd.aoc4").Length == 0) error("bd.aoc4", "Enter the SRN of the provisional AOC-4 filed earlier.");
            if (nature.StartsWith("Adopted") && !opc && held.Length > 0 && held != "Yes") error("agm.held", "Adopted statements need an AGM that was held.");
            if (held == "Yes" || held == "No")
            {
                if (f.Get("agm.due").Length == 0) error("agm.due", "Due date of AGM is missing.");
                if (f.Get("agm.ext").Length == 0) error("agm.ext", "Whether any extension for AGM granted is missing.");
            }
            if (to.HasValue && due.HasValue && (due < to || due > to.Value.AddMonths(9))) error("agm.due", "The due date of the AGM must be within 9 months after the year ends.");
            if (agm.HasValue)
            {
                if (to.HasValue && agm < to) error("agm.date", "The AGM is before the year ended.");
                else if (board.HasValue && agm < board) warn("agm.date", "The AGM is before the Board meeting that approved the statements.");
                else if (audit.HasValue && agm < audit) warn("agm.date", "The AGM is before the auditors signed.");
            }
            if (!opc && f.Get("dec.pro").Length == 0) warn("dec.pro", "A practising professional must certify the form unless this is a One Person Company or a small company.");
            else if (f.Get("dec.pro").StartsWith("Company") && f.Get("dec.pro_cop").Length == 0) error("dec.pro_cop", "A company secretary needs a certificate of practice number.");
            else if (f.Get("dec.pro").Length > 0 && !f.Get("dec.pro").StartsWith("Company") && f.Get("dec.pro_mem").Length == 0) error("dec.pro_mem", "The professional's membership number is missing.");
        }

        /// <summary>Last day to file without a late fee, from the fee rules in MCA's instruction kit.</summary>
        public static DateTime? DueDate(Filing f, out string why)
        {
            Func<string, DateTime?> d = k => Dates.Parse(f.Get(k));
            why = "";
            string nature = f.Get("bd.nature");
            if (nature.StartsWith("Revised"))
            {
                why = "30 days from the order";
                return d("bd.order_date").HasValue ? d("bd.order_date").Value.AddDays(30) : (DateTime?)null;
            }
            if (f.Get("co.cin").Contains("OPC"))
            {
                why = "180 days from the end of the year, for a One Person Company";
                return d("fy.to").HasValue ? d("fy.to").Value.AddDays(180) : (DateTime?)null;
            }
            DateTime? due = d("agm.ext_due") ?? d("agm.due"), held = d("bd.adj_date") ?? d("agm.date");
            why = "30 days from the AGM or its due date";
            if (nature.StartsWith("Provisional")) return (d("agm.date") ?? due).HasValue ? (d("agm.date") ?? due).Value.AddDays(30) : (DateTime?)null;
            DateTime? start = held.HasValue && due.HasValue ? (held < due ? held : due) : held ?? due;
            return start.HasValue ? start.Value.AddDays(30) : (DateTime?)null;
        }

        /// <summary>Linked forms and attachments this filing needs besides the figures.</summary>
        public static List<string> AlsoNeeded(Filing f)
        {
            var list = new List<string> { "Extract of Board's Report (linked form)", "Extract of Auditor's Report, standalone (linked form)" };
            if (f.Get("sub.has") == "Yes") list.Add("AOC-1 (linked form)");
            if (f.Get("rp.any") == "Yes") list.Add("AOC-2 (linked form)");
            if (f.Get("gen.cfs") == "Yes") { list.Add("AOC-4 CFS (linked form)"); list.Add("Extract of Auditor's Report, consolidated (linked form)"); }
            if ((f.Get("csr.app").StartsWith("Section") || f.Get("csr.app").StartsWith("Report")) && !f.Get("bd.nature").StartsWith("Provisional")) list.Add("CSR-2 (linked form)");
            list.Add("Signed copy of the financial statements with the auditors' report (attachment)");
            if (f.Get("cag.supp") == "Yes") list.Add("Supplementary or test audit report (attachment)");
            if (f.Get("cag.comment") == "Yes") list.Add("Comments of CAG of India (attachment)");
            if (f.Get("sa.app") == "Yes") list.Add("Secretarial audit report (attachment)");
            if (f.Get("bd.adjourned") == "Yes") list.Add("Statement of why the statements were not adopted in the AGM (attachment)");
            if (f.Get("agm.held") == "No") list.Add("Statement of why the AGM was not held (attachment)");
            return list;
        }

        static void Figures(Filing f, Action<string, string> error, Action<string, string> warn)
        {
            foreach (string y in new[] { ".cy", ".py" })
            {
                string when = y == ".cy" ? "current year" : "previous year";
                decimal gap = f.Zero("bs.total_el" + y) - f.Zero("bs.total_a" + y);
                if (gap != 0) error("bs.total_a" + y, "The balance sheet does not balance for the " + when + ". The difference is " + Num.Show(Math.Abs(gap)) + ".");

                Action<string, string, string> within = (part, whole, text) =>
                {
                    if (f.Zero(part + y) > f.Zero(whole + y)) error(part + y, text + " (" + when + ").");
                };
                within("ba.total", "bs.lt_borrow", "Unsecured long-term borrowings are more than all long-term borrowings");
                within("bb.total", "bs.st_borrow", "Unsecured short-term borrowings are more than all short-term borrowings");
                within("ba.guar", "ba.total", "Long-term borrowings guaranteed by directors are more than the total");
                within("bb.guar", "bb.total", "Short-term borrowings guaranteed by directors are more than the total");
                within("bc.dir", "bc.total", "Loans due by directors are more than the total loans and advances");
                within("bd2.dir", "bd2.total", "Doubtful loans due by directors are more than the total");
                within("be.dir", "be.total", "Debt due by directors is more than total trade receivables");
                if (f.Zero("bc.net" + y) + f.Zero("bd2.net" + y) > f.Zero("bs.lt_loans" + y))
                    error("bc.net" + y, "The loans and advances break-up is more than the balance sheet figure (" + when + ").");
                if (f.Zero("be.net" + y) != f.Zero("bs.receivables" + y))
                    error("be.net" + y, "Net trade receivables in the break-up differ from the balance sheet (" + when + ").");
            }

            decimal profit = f.Zero("pl.profit.cy"), moved = f.Zero("bs.reserves.cy") - f.Zero("bs.reserves.py");
            if (f.Amount("pl.profit.cy").HasValue && profit != moved)
                warn("bs.reserves.cy", "Reserves moved by " + Num.Show(moved) + " but the profit is " + Num.Show(profit) + ". Check that dividends, premium or adjustments explain this.");

            foreach (var pair in new[] { new[] { "open", "py", "start" }, new[] { "close", "cy", "end" } })
            {
                decimal table = f.Zero("eq." + pair[0] + ".paid") + f.Zero("pr." + pair[0] + ".paid"), sheet = f.Zero("bs.share_capital." + pair[1]);
                if (table != sheet) error("eq." + pair[0] + ".paid", "Paid-up capital at the " + pair[2] + " of the year is " + Num.Show(table) + " in the share table but " + Num.Show(sheet) + " in the balance sheet.");
            }

            Same(f, warn, "p.depr", "pl.depr.cy", "Depreciation in the balance sheet details differs from profit and loss.");
            Same(f, warn, "q.eps_b", "pl.eps_b2.cy", "Basic earnings per share differs from profit and loss.");
            Same(f, warn, "q.eps_d", "pl.eps_d2.cy", "Diluted earnings per share differs from profit and loss.");
            if (f.Get("rp.any") == "No" && f.Zero("p.as18") + f.Zero("q.rpt") > 0)
                error("rp.any", "Related party amounts are entered, but the answer here is No.");
            string industry = f.Get("gen.industry");
            if (f.Get("gen.sch3") == "No" && (industry.StartsWith("Commercial") || industry.StartsWith("Non-banking"))) error("gen.sch3", "Schedule III must be Yes for this type of industry.");
            decimal products = 0;
            for (int i = 1; Form.ByKey.ContainsKey("prod." + i); i++) products += f.Zero("prod." + i + ".turn");
            if (f.Zero("pl.revenue.cy") > 0 && f.Get("prod.count") == "0") error("prod.count", "There is revenue, so at least one product or service category is needed.");
            if (products > f.Zero("pl.revenue.cy")) error("prod.1.turn", "Turnover of the product categories is more than revenue from operations.");
            foreach (Row r in Form.Rows.Where(x => (x.Key.StartsWith("eq.") || x.Key.StartsWith("pr.")) && x.Type == "grid" && !x.IsTotal && !x.Key.EndsWith(".open")))
                if (f.Zero(r.Key + ".premium") != 0 && f.Zero(r.Key + ".shares") == 0) error(r.Key + ".premium", r.FullLabel + ": premium needs a number of shares.");
            if (f.Get("sub.is") == "Yes" && f.Get("sub.hold_cin").Length > 0 && f.Get("sub.hold_cin") == f.Get("co.cin")) error("sub.hold_cin", "The holding company's CIN is the same as this company's.");

            var big = Form.Rows.Where(r => r.IsYear && !r.IsTotal && r.Type == "amt").Select(r => Math.Abs(f.Zero(r.Key + ".cy"))).Where(v => v > 0).ToList();
            if (big.Count >= 5 && big.All(v => v % 100 == 0))
                warn("bs.share_capital.cy", "Every figure ends in 00. The form needs exact rupees, not rounded hundreds, thousands or lakhs.");
            else if (big.Count >= 5 && f.Zero("bs.total_a.cy") < 100000m)
                warn("bs.total_a.cy", "Total assets are under Rs 1 lakh. Check that the figures are in rupees and not in thousands or lakhs.");
        }

        static void Same(Filing f, Action<string, string> warn, string a, string b, string text)
        {
            decimal? x = f.Amount(a), y = f.Amount(b);
            if (x.HasValue && y.HasValue && x != y) warn(a, text);
        }
    }
}
