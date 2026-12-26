using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Net;
using System.Runtime.CompilerServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;

namespace Aoc4
{
    /// <summary>Runs as a 32-bit and as a 64-bit program. All company data here is invented.</summary>
    public static class Tests
    {
        static int failed, passed;
        static string root, work;

        static void Is(object actual, object expected, string what)
        {
            if (Equals(actual, expected)) { passed++; return; }
            failed++;
            Console.WriteLine("  FAIL " + what + "\n    expected: " + expected + "\n    actual:   " + actual);
        }

        static void Has(IEnumerable<Issue> issues, string part, string what)
        {
            Is(issues.Any(i => i.Text.Contains(part)), true, what);
        }

        [STAThread]
        public static int Main(string[] args)
        {
            AppDomain.CurrentDomain.AssemblyResolve += App.Unpack;
            root = args[0];
            work = Path.Combine(root, "obj", "work-" + args[1]);
            if (Directory.Exists(work)) Directory.Delete(work, true);
            Directory.CreateDirectory(work);
            Is(IntPtr.Size, args[1] == "x86" ? 4 : 8, "process size");
            var all = new Dictionary<string, Action>
            {
                { "form definition", Definition }, { "numbers and dates", Numbers }, { "valid filing", Valid }, { "checks catch mistakes", Mistakes }, { "due dates", DueDates },
                { "next year", NextYear }, { "storage and backup", Storage }, { "excel import", ExcelImport }, { "trial balance import", TrialBalance }, { "pdf import", PdfImport }, { "scan import", ScanImport }, { "lost decimal point", LostPoint }, { "typing", () => Is(Keys.InputSize, IntPtr.Size == 4 ? 28 : 40, "size Windows expects for typed keys") },
                { "tally import", TallyImport }, { "fill excel", FillExcel }, { "website list", Website }, { "printed copy", Printed }, { "no private files in git", Privacy }, { "screens", () => Screens.Run(Path.Combine(root, "obj", "screens-" + args[1]), Sample(), work, Is) }
            };
            foreach (var t in all)
            {
                var clock = Stopwatch.StartNew();
                try { t.Value(); }
                catch (Exception e) { failed++; Console.WriteLine("  FAIL " + t.Key + ": " + e); }
                if (clock.ElapsedMilliseconds > 5000) Console.WriteLine("  " + t.Key + " took " + clock.ElapsedMilliseconds / 1000 + " s");
            }
            Console.WriteLine(args[1] + ": " + passed + " checks passed, " + failed + " failed");
            return failed == 0 ? 0 : 1;
        }

        static void Definition()
        {
            foreach (Row r in Form.Rows)
            {
                foreach (Match m in Regex.Matches(r.Sum, "[a-z0-9_.]+")) Is(Form.ByKey.ContainsKey(m.Value), true, r.Key + " adds " + m.Value);
                if (r.IfKey.Length > 0)
                {
                    Is(Form.ByKey.ContainsKey(r.IfKey), true, r.Key + " depends on " + r.IfKey);
                    Row other = Form.ByKey[r.IfKey];
                    if (other.Type == "opt") Is(other.Options.Contains(r.IfValue), true, r.Key + " depends on a real option");
                }
                if (r.Type == "opt") Is(r.Options.Length > 1, true, r.Key + " has options");
            }
            Is(Form.ByKey["bd.nature"].Options[2], "Revised Financial statements u/s 130", "option text");
        }

        static void Numbers()
        {
            Is(Num.Parse("1,23,456.50"), 123456.50m, "indian grouping");
            Is(Num.Parse("(5,000)"), -5000m, "brackets are negative");
            Is(Num.Parse("\u20b9 12,000"), 12000m, "rupee sign");
            Is(Num.Parse("-"), 0m, "dash is zero");
            Is(Num.Parse("12 lakhs"), null, "words are not numbers");
            Is(Num.Parse("31/03/2026"), null, "dates are not numbers");
            Is(Num.Show(12345678m), "1,23,45,678", "show crores");
            Is(Num.Show(-123456.5m), "-1,23,456.5", "show negative");
            Is(Num.Show(999m), "999", "show small");
            Is(Dates.Parse("31/02/2026"), null, "impossible date");
            Is(Dates.Show(Dates.Parse("1-4-2025").Value), "01/04/2025", "date format");
        }

        public static Filing Sample()
        {
            var f = new Filing { Id = "0123456789abcdef0123456789abcdef" };
            var v = @"co.cin=U62010DL2018PTC123456|co.name=Sample Widgets Private Limited|co.auth_capital=1000000|co.members=2|fy.from=01/04/2025|fy.to=31/03/2026|bd.date=01/09/2026|bd.nature=Adopted Financial statements|bd.prov_filed=No|bd.adjourned=No
sign.1.id=01234567|sign.1.name=Asha Example|sign.1.role=Director|sign.1.date=01/09/2026|sign.2.id=07654321|sign.2.name=Ravi Example|sign.2.role=Director|sign.2.date=01/09/2026
br.date=01/09/2026|brsign.1.id=01234567|brsign.1.name=Asha Example|brsign.1.role=Director|brsign.1.date=01/09/2026|au.date=02/09/2026|agm.held=Yes|agm.date=30/09/2026|agm.due=30/09/2026|agm.ext=No
sub.is=No|sub.has=No|aud.adt1=X12345678|gen.industry=Commercial & Industrial|gen.sch3=Yes|gen.cfs=No|bk.elec=No
bs.share_capital.cy=100000|bs.share_capital.py=100000|bs.reserves.cy=465321|bs.reserves.py=250110|bs.lt_borrow.cy=300000|bs.lt_borrow.py=400000|bs.tp_msme.cy=20000|bs.tp_msme.py=10000|bs.tp_other.cy=80455|bs.tp_other.py=60220|bs.other_cl.cy=15000|bs.other_cl.py=12000|bs.st_prov.cy=50000|bs.st_prov.py=30000
bs.ppe.cy=410000|bs.ppe.py=450000|bs.inventory.cy=120776|bs.inventory.py=90330|bs.receivables.cy=250000|bs.receivables.py=182000|bs.cash.cy=250000|bs.cash.py=140000
ba.tl_bank.cy=100000|ba.tl_bank.py=150000|be.unsecured.cy=250000|be.unsecured.py=182000|p.networth=565321|p.depr=40000|p.gross_ppe=600000|p.reissued=No|p.lease_conv=No
eq.open.shares=10000|eq.open.nominal=100000|eq.open.paid=100000
pl.d_traded.cy=2000000|pl.d_traded.py=1500000|pl.d_service.cy=500000|pl.d_service.py=400000|pl.oi_int.cy=5211|pl.oi_int.py=3110|pl.purchases.cy=1400000|pl.purchases.py=1100000|pl.chg_sit.cy=-30446|pl.chg_sit.py=-10330|pl.employee.cy=500000|pl.employee.py=420000|pl.audit_fee.cy=20000|pl.audit_fee.py=20000|pl.finance.cy=35000|pl.finance.py=42000|pl.depr.cy=40000|pl.depr.py=45000|pl.other_exp.cy=255446|pl.other_exp.py=216440|pl.cur_tax.cy=70000|pl.cur_tax.py=20000
pl.eps_b1.cy=21.52|pl.eps_b1.py=5|pl.eps_d1.cy=21.52|pl.eps_d1.py=5|pl.eps_b2.cy=21.52|pl.eps_b2.py=5|pl.eps_d2.cy=21.52|pl.eps_d2.py=5|q.eps_b=21.52|q.eps_d=21.52
prod.count=1|prod.1.code=4659|prod.1.desc=Widgets|prod.1.turn=2000000|rp.any=No|csr.app=Not applicable|sa.app=No|cag.comment=Not applicable
dec.res_no=5|dec.res_date=01/09/2026|dec.role=Director|dec.id=01234567|dec.pro=Chartered accountant (in whole-time practice)|dec.pro_type=Associate|dec.pro_mem=123456";
            foreach (string p in Regex.Split(v, @"\r?\n|\|"))
            {
                int eq = p.IndexOf('=');
                Col c;
                if (Form.Find(p.Substring(0, eq), out c) == null) throw new Exception("Sample uses an unknown field: " + p);
                f.Set(p.Substring(0, eq), p.Substring(eq + 1), "");
            }
            foreach (Row r in Form.Rows) foreach (Col c in r.Cols) if (r.ZeroIfNone(c) && f.Get(r.CellKey(c)).Length == 0) f.Set(r.CellKey(c), "0", "");
            return f;
        }

        static void Valid()
        {
            Filing f = Sample();
            Is(f.Amount("bs.total_el.cy"), 1030776m, "liabilities total");
            Is(f.Amount("bs.total_a.cy"), 1030776m, "assets total");
            Is(f.Amount("pl.income.cy"), 2505211m, "income");
            Is(f.Amount("pl.expenses.cy"), 2220000m, "expenses");
            Is(f.Amount("pl.profit.cy"), 215211m, "profit");
            Is(f.Amount("eq.close.paid"), 100000m, "closing capital");
            var issues = Check.Run(f);
            Is(string.Join("; ", issues.Where(i => i.Error).Select(i => i.Text)), "", "sample has no errors");
            Is(string.Join("; ", issues.Where(i => !i.Error).Select(i => i.Text)), "", "sample has no warnings");
            Is(Check.Run(new Filing()).Count(i => i.Error) > 20, true, "an empty filing has errors");
            Is(Check.Run(new Filing()).All(i => i.Section != null), true, "every issue leads to a section");
        }

        static void Bad(string key, string value, string expect)
        {
            Filing f = Sample();
            f.Set(key, value, "");
            Has(Check.Run(f), expect, key + "=" + value);
        }

        static void Mistakes()
        {
            Bad("bs.cash.cy", "250001", "does not balance for the current year");
            Bad("bs.cash.py", "1", "does not balance for the previous year");
            Bad("co.cin", "U62010DL2018PTC12345", "CIN is not in the right format");
            Bad("bd.date", "30/03/2026", "before the year ended");
            Bad("au.date", "31/08/2026", "auditors cannot sign before");
            Bad("agm.date", "01/01/2999", "cannot be in the future");
            Bad("agm.held", "No", "need an AGM that was held");
            Bad("agm.due", "31/01/2027", "within 9 months");
            Bad("be.unsecured.cy", "1", "Net trade receivables");
            Bad("ba.tl_bank.cy", "300001", "Unsecured long-term borrowings are more");
            Bad("prod.1.turn", "99999999", "more than revenue");
            Bad("gen.sch3", "No", "Schedule III must be Yes");
            Bad("pl.finance.cy", "", "1 amount box is empty");
            Bad("bs.ppe.cy", "-5", "cannot be negative");
            Bad("bs.reserves.cy", "465320", "Reserves moved by");
            Bad("eq.open.paid", "90000", "in the share table");
            Bad("eq.public.premium", "10", "premium needs a number of shares");
            Bad("bd.nature", "Revised Financial statements u/s 130", "is needed for revised statements");
            Bad("dec.pro", "Company secretary (in whole-time practice)", "certificate of practice");
            Bad("sign.1.id", "123", "a DIN has 8 digits");
            Bad("co.cin", "L62010DL2018PLC123456", "may need AOC-4 XBRL");
            Filing f = Sample();
            f.Unconfirmed.Add("bs.cash.cy");
            Has(Check.Run(f), "read from a scan", "scanned figures must be confirmed");
            f = Sample();
            f.Stated["pl.revenue.cy"] = "2600000";
            Has(Check.Run(f), "the document shows 26,00,000", "document totals are compared");
        }

        static void DueDates()
        {
            string why;
            Filing f = Sample();
            Is(Check.DueDate(f, out why), new DateTime(2026, 10, 30), "30 days after the AGM");
            f.Set("agm.date", "15/09/2026", "");
            Is(Check.DueDate(f, out why), new DateTime(2026, 10, 15), "the earlier of AGM and due date counts");
            f.Set("co.cin", "U62010DL2018OPC123456", "");
            Is(Check.DueDate(f, out why), new DateTime(2026, 9, 27), "one person company");
            Is(Check.AlsoNeeded(Sample()).Count, 3, "linked forms for a simple company");
        }

        static void NextYear()
        {
            Filing n = Sample().NextYear();
            Is(n.Year, "FY 2026-27", "year moves on");
            Is(n.Get("fy.from"), "01/04/2026", "start date");
            Is(n.Get("bs.cash.py"), "250000", "this year becomes last year");
            Is(n.Get("bs.cash.cy"), "", "current year is empty");
            Is(n.Get("eq.open.paid"), "100000", "closing shares become opening shares");
            Is(n.Get("sign.1.date") + n.Get("bd.date") + n.Get("dec.res_no"), "", "dates are not carried over");
            Is(n.Get("sign.1.name"), "Asha Example", "signatories are kept");
            var leap = new Filing();
            leap.Set("fy.to", "31/03/2027", "");
            Is(leap.NextYear().Get("fy.to"), "31/03/2028", "leap year");
        }

        static void Storage()
        {
            var a = new Store(Path.Combine(work, "a"));
            Filing f = Sample();
            f.Set("co.address", "1 \"Quoted\" Road\n\u0928\u0908 \u0926\u093f\u0932\u094d\u0932\u0940", "typed");
            a.Save(f);
            a.Save(f);
            a.SaveLedgers(f, new Dictionary<string, string> { { "Rent", "pl.other_exp" } });
            Filing back = a.All().Single();
            Is(back.Get("co.address"), f.Get("co.address"), "text survives saving");
            Is(back.Values.Count, f.Values.Count, "all values survive saving");
            File.WriteAllText(Path.Combine(a.Root, "filings", "broken.json"), "{");
            Is(a.All().Count, 1, "a damaged file does not hide the others");
            Is(a.Unreadable.Single(), "broken.json", "a damaged file is reported");
            string zip = Path.Combine(work, "b.zip");
            a.Backup(zip);
            var b = new Store(Path.Combine(work, "b"));
            Is(b.Restore(zip), 1, "restore");
            Is(b.Ledgers(f)["Rent"], "pl.other_exp", "ledger choices are restored");
            Filing newer = b.All().Single();
            newer.Set("co.members", "3", "");
            b.Save(newer);
            Is(b.Restore(zip), 0, "restore keeps newer work");
            Is(b.All().Single().Get("co.members"), "3", "newer work is still there");
            b.Remove(newer);
            Is(b.All().Count + "/" + Directory.GetFiles(Path.Combine(b.Root, "deleted")).Length, "0/1", "removed filings are kept aside");
        }

        public static readonly object[][] Accounts =
        {
            new object[] { "Sample Widgets Private Limited" }, new object[] { "Balance Sheet as at 31st March, 2026" }, new object[] { null, "Particulars", "Note No.", "As at 31 March 2026", "As at 31 March 2025" },
            new object[] { "I.", "EQUITY AND LIABILITIES" }, new object[] { "(1)", "Shareholder's Funds" },
            new object[] { "(a)", "Share Capital", 2m, 100000m, 100000m }, new object[] { "(b)", "Reserves and Surplus", 3m, 465321m, 250110m },
            new object[] { "(2)", "Non-Current Liabilities" }, new object[] { "(a)", "Long-term borrowings", 4m, 300000m, 400000m }, new object[] { "(b)", "Provisions", 5m, 0m, 0m },
            new object[] { "(3)", "Current Liabilities" }, new object[] { "(a)", "Trade Payables" },
            new object[] { null, "(A) total outstanding dues of micro enterprises and small enterprises", 6m, 20000m, 10000m },
            new object[] { null, "(B) total outstanding dues of creditors other than micro enterprises and small enterprises", 6m, 80455m, 60220m },
            new object[] { "(b)", "Other Current Liabilities", 7m, 15000m, 12000m }, new object[] { "(c)", "Provisions", 8m, 50000m, 30000m },
            new object[] { null, "TOTAL", null, 1030776m, 862330m },
            new object[] { "II.", "ASSETS" }, new object[] { "(1)", "Non-current assets" }, new object[] { "(a)", "Property, Plant and Equipment", 9m, 410000m, 450000m },
            new object[] { "(2)", "Current assets" }, new object[] { "(a)", "Inventories", 10m, 120776m, 90330m }, new object[] { "(b)", "Trade receivables", 11m, 250000m, 182000m }, new object[] { "(c)", "Cash and cash equivalents", 12m, 250000m, 140000m },
            new object[] { null, "TOTAL", null, 1030776m, 862330m }
        };

        static readonly string[] Expect = { "bs.share_capital", "bs.reserves", "bs.lt_borrow", "bs.lt_prov", "bs.tp_msme", "bs.tp_other", "bs.other_cl", "bs.st_prov", "bs.ppe", "bs.inventory", "bs.receivables", "bs.cash" };

        static void Compare(Filing f, string what)
        {
            Filing s = Sample();
            foreach (string k in Expect) foreach (string y in new[] { ".cy", ".py" }) Is(Num.Parse(f.Get(k + y)), Num.Parse(s.Get(k + y)), what + " " + k + y);
            Is(f.Stated.ContainsKey("bs.total_a.cy") && f.Stated["bs.total_a.cy"] == "1030776" && f.Stated["bs.total_el.py"] == "862330", true, what + " totals are kept to compare");
        }

        static void ExcelImport()
        {
            string path = Path.Combine(work, "accounts.xlsx");
            XBook.Write(path, "BS", new double[] { 6, 60, 10, 18, 18 }, Accounts.ToList(), new List<int>());
            FoundSet set = Extract.File(path);
            var f = new Filing();
            Extract.Apply(set, f);
            Compare(f, "excel");
            Is(f.Sources["bs.cash.cy"].StartsWith("accounts.xlsx"), true, "source is kept");
            Is(f.Unconfirmed.Count, 0, "excel figures need no scan check");

            var lakhs = Accounts.Select(r => (object[])r.Clone()).ToList();
            lakhs[1][0] = "Balance Sheet (Rs. in lakhs)";
            foreach (var r in lakhs) for (int i = 3; i < r.Length; i++) if (r[i] is decimal) r[i] = (decimal)r[i] / 100000m;
            XBook.Write(path, "BS", new double[] { 6, 60, 10, 18, 18 }, lakhs, new List<int>());
            set = Extract.File(path);
            Is(set.Unit, 100000m, "lakhs are noticed");
            f = new Filing();
            Extract.Apply(set, f);
            Is(f.Get("bs.ppe.cy"), "410000", "lakhs become rupees");

            File.WriteAllText(Path.Combine(work, "old.xls"), "not a zip");
            string message = "";
            try { Extract.File(Path.Combine(work, "old.xls")); } catch (InvalidDataException e) { message = e.Message; }
            Is(message.Contains("saved as .xlsx"), true, "old .xls files get a clear message");
        }

        static void TrialBalance()
        {
            string path = Path.Combine(work, "tb.csv");
            File.WriteAllText(path, "Particulars,Debit,Credit\r\nEquity Share Capital,,\"1,00,000.00\"\r\nSalary to staff,\"5,00,000.00\",\r\nWages,1000,\r\nGrand Total,\"5,01,000\",\"1,00,000\"\r\n");
            FoundSet set = Extract.File(path);
            Is(set.Ledgers, true, "debit and credit columns mean ledgers");
            Is(set.Rows.Count, 3, "grand total is left out");
            var f = new Filing();
            Extract.Apply(set, f);
            Is(f.Get("pl.employee.cy"), "501000", "ledgers with one target are added, debit is positive for expenses");
            Is(f.Get("bs.share_capital.cy"), "100000", "credit is positive for capital");
        }

        [MethodImpl(MethodImplOptions.NoInlining)]
        static void PdfImport()
        {
            string path = Path.Combine(work, "accounts.pdf");
            File.WriteAllBytes(path, SamplePdf.Digital(Accounts));
            var f = new Filing();
            Extract.Apply(Extract.File(path), f);
            Compare(f, "pdf");
            Is(f.Unconfirmed.Count, 0, "digital pdf needs no scan check");
        }

        [MethodImpl(MethodImplOptions.NoInlining)]
        static void ScanImport()
        {
            foreach (bool rough in new[] { false, true })
            {
                string path = Path.Combine(work, rough ? "rough.pdf" : "scan.pdf"), what = rough ? "rough scan" : "scan";
                File.WriteAllBytes(path, SamplePdf.Scan(Accounts, rough));
                FoundSet set = Extract.File(path);
                if (set.Rows.Count == 0 && set.Notes.Any(n => n.Contains("cannot read them"))) { Console.WriteLine("  skipped: this Windows has no text recognition"); return; }
                Found dash = set.Rows.FirstOrDefault(r => r.Target == "bs.lt_prov");
                Is(dash != null && dash.Cy.Length == 0 && dash.Hint == "Not read. Type it in.", true, what + " marks what it could not read");
                dash.Cy = dash.Py = "0";
                var f = new Filing();
                Extract.Apply(set, f);
                if (!rough) Compare(f, what);
                else
                {
                    Filing right = Sample();
                    int read = 0;
                    foreach (string k in Expect)
                        foreach (string y in new[] { ".cy", ".py" })
                        {
                            if (f.Get(k + y).Length == 0) { Is(set.Rows.First(r => r.Target == k).Hint.Length > 0, true, what + " says that " + k + y + " was not read"); continue; }
                            read++;
                            Is(Num.Parse(f.Get(k + y)), Num.Parse(right.Get(k + y)), what + " is never silently wrong at " + k + y);
                        }
                    Is(read >= 20, true, what + " reads most figures, got " + read);
                }
                Is(f.Values.Keys.All(f.Unconfirmed.Contains), true, "every scanned figure must be confirmed");
            }
        }

        [MethodImpl(MethodImplOptions.NoInlining)]
        static void LostPoint()
        {
            var words = new List<Word>();
            string[] figures = { "100000.00", "250110.00", "9033000", "7.50" };
            for (int i = 0; i < figures.Length; i++) words.Add(new Word { Text = figures[i], Left = 10, Right = 90, Mid = i * 40, Height = 10 });
            var numbers = PdfSource.DropUnsure(PdfSource.Lines(words, "p")).SelectMany(l => l.Toks).Select(t => t.Number).ToList();
            Is(numbers[2], null, "a figure that lost its decimal point is not used");
            Is(numbers[1], 250110m, "figures with paise are used");
        }

        static void TallyImport()
        {
            var asked = new List<string>();
            var server = new HttpListener();
            int port = 20000 + Process.GetCurrentProcess().Id % 20000;
            string url = "http://localhost:" + port + "/";
            server.Prefixes.Add(url);
            server.Start();
            var thread = new Thread(() =>
            {
                for (int i = 0; i < 2; i++)
                {
                    var c = server.GetContext();
                    string body = new StreamReader(c.Request.InputStream).ReadToEnd();
                    asked.Add(body);
                    bool now = body.Contains("20260331");
                    Func<string, string, string, string> l = (n, g, v) => "<LEDGER NAME=\"" + n + "\"><PARENT TYPE=\"String\">" + g + "</PARENT><CLOSINGBALANCE TYPE=\"Amount\">" + v + "</CLOSINGBALANCE><AOC4GROUP>" + g + "</AOC4GROUP></LEDGER>";
                    string xml = "<ENVELOPE><BODY><DATA><COLLECTION>" + l("Share Capital", "Capital Account", "100000.00") + l("HDFC &amp; Co", "Bank Accounts", now ? "-250000.00" : "-140000.00") + l("Office Salary", "Indirect Expenses", "-500000.00") + l("Sales 18%", "Sales Accounts", "2000000.00") + l("Unused", "&#4; Primary", "0.00") + "</COLLECTION></DATA></BODY></ENVELOPE>";
                    byte[] b = Encoding.UTF8.GetBytes(xml);
                    c.Response.OutputStream.Write(b, 0, b.Length);
                    c.Response.Close();
                }
            }) { IsBackground = true };
            thread.Start();
            FoundSet set = Tally.Import(url, "A & B", new DateTime(2025, 4, 1), new DateTime(2026, 3, 31), new Dictionary<string, string> { { "Sales 18%", "pl.d_traded" } });
            thread.Join(5000);
            server.Close();
            Is(asked.All(a => a.Contains("<TALLYREQUEST>Export</TALLYREQUEST>") && !a.Contains("Import")), true, "tally is only read");
            Is(asked[0].Contains("A &amp; B"), true, "company name is escaped");
            Is(asked[1].Contains("20240401") && asked[1].Contains("20250331"), true, "previous year is asked for");
            Is(set.Rows.Count, 4, "empty ledgers are left out");
            var f = new Filing();
            Extract.Apply(set, f);
            Is(f.Get("bs.cash.cy") + "/" + f.Get("bs.cash.py"), "250000/140000", "bank balance");
            Is(f.Get("pl.employee.cy"), "500000", "salary goes to employee cost");
            Is(f.Get("pl.d_traded.cy"), "2000000", "earlier choices are used");
            string message = "";
            try { Tally.Fetch("http://localhost:1", "", DateTime.Today, DateTime.Today); } catch (InvalidOperationException e) { message = e.Message; }
            Is(message.StartsWith("TallyPrime did not answer"), true, "clear message when tally is closed");
        }

        public static string BlankForm(string path)
        {
            var rows = new List<object[]> { new object[] { "Form AOC-4" }, new object[] { "Corporate Identity Number (CIN)", "" }, new object[] { "Date of AGM", "" }, new object[] { "Whether any transactions entered with related party?", "" }, new object[] { "Particulars", "Current reporting period", "Previous reporting period", "Reason for change" } };
            foreach (string id in new[] { "bs", "breakup", "pl" })
                foreach (Row r in Form.Sections.First(s => s.Id == id).Rows)
                    rows.Add(new object[] { r.Label.Contains(": ") ? r.Label.Substring(r.Label.IndexOf(": ") + 2) : r.Label });
            XBook.Write(path, "AOC-4", new double[] { 60, 20, 20, 20 }, rows, new List<int>());
            return path;
        }

        static void FillExcel()
        {
            string blank = BlankForm(Path.Combine(work, "blank.xlsx")), done = Path.Combine(work, "done.xlsx");
            byte[] before = File.ReadAllBytes(blank);
            Filing f = Sample();
            XBook book = XBook.Read(blank);
            // Processor time, so that other programs keeping the computer busy do not matter.
            TimeSpan before = Process.GetCurrentProcess().TotalProcessorTime;
            var places = Template.Suggest(book, f, new Dictionary<string, string>());
            double used = (Process.GetCurrentProcess().TotalProcessorTime - before).TotalMilliseconds;
            Is(used < 4000, true, "matching a form is quick, took " + used + " ms");
            FillResult r = Template.Fill(blank, done, places);
            Is(File.ReadAllBytes(blank).SequenceEqual(before), true, "the blank file is not changed");
            XSheet sheet = XBook.Read(done).Sheets[0];
            int line = 5;
            foreach (string id in new[] { "bs", "breakup", "pl" })
                foreach (Row row in Form.Sections.First(s => s.Id == id).Rows)
                {
                    line++;
                    for (int c = 0; c < 2; c++)
                    {
                        XCell cell = sheet.At(line, c + 2);
                        string got = cell == null || !cell.Number.HasValue ? "" : Num.Raw(cell.Number.Value);
                        Is(got, f.Output(row.CellKey(row.Cols[c])), "filled " + row.CellKey(row.Cols[c]) + " at line " + line);
                    }
                }
            Is(sheet.At(3, 2).Text + "/" + sheet.At(4, 2).Text, "30/09/2026/No", "AGM date and a question that is out of order");
            Is(Template.IdOf(XBook.Read(done)), Template.IdOf(book), "a filled file has the same layout id");
            var moved = Template.Suggest(book, f, new Dictionary<string, string> { { "bs.cash.cy", "AOC-4!D30" } });
            Is(moved.First(p => p.Key == "bs.cash.cy").Cell, "D30", "remembered cells are used");
            string message = "";
            try { Template.Fill(blank, blank, places); } catch (InvalidOperationException e) { message = e.Message; }
            Is(message.Contains("new name"), true, "the blank file cannot be overwritten");
            string sheetPath = Path.Combine(work, "values.xlsx");
            Template.CopySheet(sheetPath, f);
            Is(XBook.Read(sheetPath).Sheets[0].Cells.Values.Any(c => c.Number == 1030776m), true, "copy sheet has the totals");
        }

        static void Website()
        {
            var list = Template.ForWebsite(Sample());
            Is(list.Any(i => i.Key.Contains("Name of the company") || i.Key.Contains("Entry 1 (name)")), false, "fields the website fills are left out");
            Is(list.First().Value, "U62010DL2018PTC123456", "starts with the CIN");
            Is(list.Any(i => i.Key.Contains("Cash and cash equivalents (current year)") && i.Value == "250000"), true, "amounts have no commas");
        }

        [MethodImpl(MethodImplOptions.NoInlining)]
        static void Printed()
        {
            string path = Path.Combine(work, "copy.pdf");
            Filing f = Sample();
            f.Set("co.address", "12 \u0915 Road, Rs \u20b95, " + new string('x', 200), "");
            Paper.Save(path, f, true);
            using (var pdf = UglyToad.PdfPig.PdfDocument.Open(path))
            {
                var words = pdf.GetPages().SelectMany(p => p.GetWords()).ToList();
                string text = string.Join(" ", words.Select(w => w.Text));
                foreach (string want in new[] { "DRAFT.", "U62010DL2018PTC123456", "2,50,000", "10,30,776", "cannot be submitted.", "Page 1 of " + pdf.NumberOfPages })
                    Is(text.Contains(want), true, "the printed copy shows " + want);
                Is(words.All(w => w.BoundingBox.Left > 30 && w.BoundingBox.Right < 565 && w.BoundingBox.Bottom > 20), true, "nothing runs off the printed page");
                foreach (Row r in Form.Rows.Where(r => r.IsYear))
                    foreach (Col c in r.Cols)
                    {
                        decimal? v = Num.Parse(f.Output(r.CellKey(c)));
                        if (v.HasValue && !text.Contains(Num.Show(v.Value))) Is("missing", Num.Show(v.Value), "printed " + r.CellKey(c));
                    }
            }
        }

        static void Privacy()
        {
            var p = Process.Start(new ProcessStartInfo("git", "-C \"" + root + "\" ls-files -co --exclude-standard") { UseShellExecute = false, RedirectStandardOutput = true, CreateNoWindow = true });
            string[] files = p.StandardOutput.ReadToEnd().Split('\n');
            p.WaitForExit();
            Is(string.Join(", ", files.Where(f => Regex.IsMatch(f.Trim(), @"\.(xlsx?|xlsm|pdf|csv|zip|xml|jpe?g|png)$|AOC4-Data|filings/", RegexOptions.IgnoreCase))), "", "client files stay out of git");
        }
    }
}
