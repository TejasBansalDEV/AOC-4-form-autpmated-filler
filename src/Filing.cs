using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;

namespace Aoc4
{
    /// <summary>One company's AOC-4 for one financial year.</summary>
    public class Filing
    {
        public string Id { get; set; }
        public string Status { get; set; }
        public string Srn { get; set; }
        public DateTime Updated { get; set; }
        public Dictionary<string, string> Values { get; set; }
        /// <summary>Where each figure came from.</summary>
        public Dictionary<string, string> Sources { get; set; }
        /// <summary>Totals printed in the source document, compared with ours.</summary>
        public Dictionary<string, string> Stated { get; set; }
        /// <summary>Keys read from a scan that a person has not confirmed yet.</summary>
        public List<string> Unconfirmed { get; set; }

        public static readonly string[] Statuses = { "Draft", "Ready", "Uploaded", "Filed" };

        public Filing()
        {
            Id = Guid.NewGuid().ToString("N");
            Status = "Draft";
            Srn = "";
            Updated = DateTime.UtcNow;
            Values = new Dictionary<string, string>();
            Sources = new Dictionary<string, string>();
            Stated = new Dictionary<string, string>();
            Unconfirmed = new List<string>();
        }

        [ScriptIgnore] public string Company { get { string n = Get("co.name"); return n.Length > 0 ? n : "Unnamed company"; } }

        [ScriptIgnore]
        public string Year
        {
            get
            {
                DateTime? to = Dates.Parse(Get("fy.to"));
                return to.HasValue ? "FY " + (to.Value.Year - 1) + "-" + (to.Value.Year % 100).ToString("00") : "Year not set";
            }
        }

        public string Get(string key)
        {
            string v;
            return Values.TryGetValue(key, out v) && v != null ? v : "";
        }

        public void Set(string key, string value, string source)
        {
            value = (value ?? "").Trim();
            if (value.Length == 0) { Values.Remove(key); Sources.Remove(key); Unconfirmed.Remove(key); return; }
            Values[key] = value;
            if (string.IsNullOrEmpty(source)) Sources.Remove(key); else Sources[key] = source;
        }

        /// <summary>Value of a cell, with totals worked out. Null when nothing has been entered.</summary>
        public decimal? Amount(string cellKey)
        {
            Col col;
            Row row = Form.Find(cellKey, out col);
            if (row == null || !row.IsTotal) return Num.Parse(Get(cellKey));
            decimal total = 0;
            bool any = false;
            foreach (Match m in Regex.Matches(row.Sum, @"([+-]?)([a-z0-9_.]+)"))
            {
                decimal? part = Amount(m.Groups[2].Value + (col.Suffix.Length > 0 ? "." + col.Suffix : ""));
                if (!part.HasValue) continue;
                any = true;
                total += m.Groups[1].Value == "-" ? -part.Value : part.Value;
            }
            return any ? total : (decimal?)null;
        }

        public decimal Zero(string cellKey) { return Amount(cellKey) ?? 0m; }

        /// <summary>Text to put in the form for a cell.</summary>
        public string Output(string cellKey)
        {
            Col col;
            Row row = Form.Find(cellKey, out col);
            if (row != null && row.IsTotal)
            {
                decimal? v = Amount(cellKey);
                return v.HasValue ? Num.Raw(v.Value) : "";
            }
            return Get(cellKey);
        }

        public bool Applies(Row row) { return row.IfKey.Length == 0 || Get(row.IfKey) == row.IfValue; }

        /// <summary>Starts next year's filing: company details stay, this year's figures become last year's.</summary>
        public Filing NextYear()
        {
            var n = new Filing();
            foreach (string id in new[] { "company", "other" })
                foreach (Row r in Form.Sections.First(s => s.Id == id).Rows)
                    if (!r.Key.StartsWith("bd.") && !r.Key.StartsWith("fy."))
                        foreach (Col c in r.Cols) n.Set(r.CellKey(c), Get(r.CellKey(c)), "Last year's filing");
            foreach (string key in new[] { "sign", "brsign" })
                for (int i = 1; Form.ByKey.ContainsKey(key + "." + i); i++)
                    foreach (string c in new[] { "id", "name", "role" })
                        n.Set(key + "." + i + "." + c, Get(key + "." + i + "." + c), "Last year's filing");
            foreach (Row r in Form.Rows.Where(x => x.IsYear && !x.IsTotal))
                n.Set(r.Key + ".py", Get(r.Key + ".cy"), "Last year's filing");
            foreach (string kind in new[] { "eq", "pr" })
                foreach (Col c in Form.ByKey[kind + ".open"].Cols)
                    n.Set(kind + ".open." + c.Suffix, Output(kind + ".close." + c.Suffix), "Last year's filing");
            DateTime? to = Dates.Parse(Get("fy.to"));
            if (to.HasValue)
            {
                n.Set("fy.from", Dates.Show(to.Value.AddDays(1)), "");
                n.Set("fy.to", Dates.Show(to.Value.AddDays(1).AddYears(1).AddDays(-1)), "");
            }
            foreach (string k in new[] { "dec.role", "dec.id", "dec.pro", "dec.pro_type", "dec.pro_mem", "dec.pro_cop" }) n.Set(k, Get(k), "Last year's filing");
            return n;
        }
    }

    public class Store
    {
        public readonly string Root;
        public readonly List<string> Unreadable = new List<string>();
        readonly JavaScriptSerializer json = new JavaScriptSerializer { MaxJsonLength = int.MaxValue };

        public Store(string root)
        {
            Root = root;
            foreach (string d in new[] { "filings", "ledgers", "templates" }) Directory.CreateDirectory(Path.Combine(root, d));
        }

        /// <summary>A folder named AOC4-Data beside the program wins, so it can run from a USB drive.</summary>
        public static string DefaultRoot()
        {
            string env = Environment.GetEnvironmentVariable("AOC4_DATA");
            if (!string.IsNullOrEmpty(env)) return env;
            string beside = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "AOC4-Data");
            if (Directory.Exists(beside)) return beside;
            return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "AOC4-Filler");
        }

        string FilingPath(string id) { return Path.Combine(Root, "filings", id + ".json"); }

        public List<Filing> All()
        {
            Unreadable.Clear();
            var list = new List<Filing>();
            foreach (string f in Directory.GetFiles(Path.Combine(Root, "filings"), "*.json"))
            {
                try
                {
                    var filing = json.Deserialize<Filing>(File.ReadAllText(f, Encoding.UTF8));
                    if (filing == null || filing.Values == null || !Regex.IsMatch(filing.Id ?? "", "^[0-9a-f]{32}$")) throw new InvalidDataException();
                    list.Add(filing);
                }
                catch (Exception) { Unreadable.Add(Path.GetFileName(f)); }
            }
            return list.OrderBy(x => x.Company, StringComparer.CurrentCultureIgnoreCase).ThenByDescending(x => x.Year).ToList();
        }

        public void Save(Filing f)
        {
            f.Updated = DateTime.UtcNow;
            Write(FilingPath(f.Id), json.Serialize(f));
        }

        /// <summary>Deleted filings go to a folder and are not destroyed.</summary>
        public void Remove(Filing f)
        {
            string bin = Path.Combine(Root, "deleted");
            Directory.CreateDirectory(bin);
            string target = Path.Combine(bin, f.Id + ".json");
            if (File.Exists(target)) File.Delete(target);
            if (File.Exists(FilingPath(f.Id))) File.Move(FilingPath(f.Id), target);
        }

        static void Write(string path, string text)
        {
            string tmp = path + ".tmp";
            File.WriteAllText(tmp, text, new UTF8Encoding(false));
            if (File.Exists(path)) File.Replace(tmp, path, null); else File.Move(tmp, path);
        }

        static string Safe(string name) { return Regex.Replace(name.Length == 0 ? "unnamed" : name, "[^A-Za-z0-9]", "_"); }

        Dictionary<string, string> LoadMap(string folder, string name)
        {
            string path = Path.Combine(Root, folder, Safe(name) + ".json");
            if (!File.Exists(path)) return new Dictionary<string, string>();
            try { return json.Deserialize<Dictionary<string, string>>(File.ReadAllText(path, Encoding.UTF8)) ?? new Dictionary<string, string>(); }
            catch (Exception) { return new Dictionary<string, string>(); }
        }

        void SaveMap(string folder, string name, Dictionary<string, string> map)
        {
            Write(Path.Combine(Root, folder, Safe(name) + ".json"), json.Serialize(map));
        }

        static string Who(Filing f) { string cin = f.Get("co.cin"); return cin.Length > 0 ? cin : f.Id; }
        public Dictionary<string, string> Ledgers(Filing f) { return LoadMap("ledgers", Who(f)); }
        public void SaveLedgers(Filing f, Dictionary<string, string> map) { SaveMap("ledgers", Who(f), map); }
        public Dictionary<string, string> Template(string id) { return LoadMap("templates", id); }
        public void SaveTemplate(string id, Dictionary<string, string> map) { SaveMap("templates", id, map); }

        /// <summary>Whether the user chose the dark look.</summary>
        public bool Dark
        {
            get { return File.Exists(Path.Combine(Root, "dark.txt")); }
            set
            {
                string mark = Path.Combine(Root, "dark.txt");
                if (value) File.WriteAllText(mark, "The dark look is on."); else File.Delete(mark);
            }
        }

        public void Backup(string zipPath)
        {
            string tmp = zipPath + ".tmp";
            if (File.Exists(tmp)) File.Delete(tmp);
            using (var zip = ZipFile.Open(tmp, ZipArchiveMode.Create))
                foreach (string dir in new[] { "filings", "ledgers", "templates" })
                    foreach (string f in Directory.GetFiles(Path.Combine(Root, dir), "*.json"))
                        zip.CreateEntryFromFile(f, dir + "/" + Path.GetFileName(f));
            if (File.Exists(zipPath)) File.Delete(zipPath);
            File.Move(tmp, zipPath);
        }

        /// <summary>Adds what is in a backup. A filing already here is kept when it is newer.</summary>
        public int Restore(string zipPath)
        {
            int count = 0;
            var here = All().ToDictionary(f => f.Id);
            using (var zip = ZipFile.OpenRead(zipPath))
                foreach (var e in zip.Entries)
                {
                    if (!Regex.IsMatch(e.FullName, @"^(filings|ledgers|templates)/[A-Za-z0-9_]+\.json$")) continue;
                    string text;
                    using (var r = new StreamReader(e.Open(), Encoding.UTF8)) text = r.ReadToEnd();
                    if (e.FullName.StartsWith("filings/"))
                    {
                        Filing f;
                        try { f = json.Deserialize<Filing>(text); } catch (Exception) { continue; }
                        if (f == null || f.Values == null || f.Id + ".json" != e.Name) continue;
                        Filing old;
                        if (here.TryGetValue(f.Id, out old) && old.Updated >= f.Updated) continue;
                        count++;
                    }
                    else if (File.Exists(Path.Combine(Root, e.FullName))) continue;
                    Write(Path.Combine(Root, e.FullName.Replace('/', Path.DirectorySeparatorChar)), text);
                }
            return count;
        }
    }
}
