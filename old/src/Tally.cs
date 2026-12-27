using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Net;
using System.Text;
using System.Text.RegularExpressions;
using System.Xml;

namespace Aoc4
{
    /// <summary>Reads ledger balances from TallyPrime on this computer. It only sends export requests.</summary>
    public static class Tally
    {
        public class Balance { public string Name, Group; public decimal Closing; }

        static string Request(string company, DateTime from, DateTime to)
        {
            string co = company.Length == 0 ? "" : "<SVCURRENTCOMPANY>" + System.Security.SecurityElement.Escape(company) + "</SVCURRENTCOMPANY>";
            return "<ENVELOPE><HEADER><VERSION>1</VERSION><TALLYREQUEST>Export</TALLYREQUEST><TYPE>Collection</TYPE><ID>Aoc4Ledgers</ID></HEADER><BODY><DESC><STATICVARIABLES><SVEXPORTFORMAT>$$SysName:XML</SVEXPORTFORMAT>" + co +
                "<SVFROMDATE TYPE=\"Date\">" + from.ToString("yyyyMMdd") + "</SVFROMDATE><SVTODATE TYPE=\"Date\">" + to.ToString("yyyyMMdd") + "</SVTODATE></STATICVARIABLES><TDL><TDLMESSAGE>" +
                "<COLLECTION NAME=\"Aoc4Ledgers\" ISMODIFY=\"No\"><TYPE>Ledger</TYPE><NATIVEMETHOD>Name</NATIVEMETHOD><NATIVEMETHOD>Parent</NATIVEMETHOD><NATIVEMETHOD>ClosingBalance</NATIVEMETHOD><COMPUTE>Aoc4Group:$_PrimaryGroup</COMPUTE></COLLECTION>" +
                "</TDLMESSAGE></TDL></DESC></BODY></ENVELOPE>";
        }

        public static List<Balance> Fetch(string address, string company, DateTime from, DateTime to)
        {
            byte[] body = Encoding.UTF8.GetBytes(Request(company, from, to));
            var web = (HttpWebRequest)WebRequest.Create(address);
            web.Method = "POST";
            web.ContentType = "text/xml; charset=utf-8";
            web.Timeout = web.ReadWriteTimeout = 120000;
            web.Proxy = null;
            try
            {
                using (Stream s = web.GetRequestStream()) s.Write(body, 0, body.Length);
                using (var res = web.GetResponse())
                using (var r = new StreamReader(res.GetResponseStream(), Encoding.UTF8, true)) return Parse(r.ReadToEnd());
            }
            catch (WebException e)
            {
                throw new InvalidOperationException("TallyPrime did not answer at " + address + ". Open TallyPrime with the company loaded, then turn on F1 > Settings > Connectivity > Client/Server configuration > TallyPrime acts as Both, port 9000. (" + e.Message + ")");
            }
        }

        public static List<Balance> Parse(string xml)
        {
            xml = Regex.Replace(xml, "&#(x[0-9a-fA-F]+|[0-9]+);", m =>
            {
                string n = m.Groups[1].Value;
                int code = n[0] == 'x' ? Convert.ToInt32(n.Substring(1), 16) : int.Parse(n);
                return code >= 32 || code == 9 || code == 10 || code == 13 ? m.Value : "";
            });
            xml = XBook.CleanXml(xml);
            var doc = new XmlDocument { XmlResolver = null };
            using (var r = XmlReader.Create(new StringReader(xml), new XmlReaderSettings { DtdProcessing = DtdProcessing.Prohibit, XmlResolver = null })) doc.Load(r);
            XmlNode err = doc.SelectSingleNode("//LINEERROR");
            if (err != null) throw new InvalidOperationException("TallyPrime said: " + err.InnerText.Trim());
            var list = new List<Balance>();
            foreach (XmlElement l in doc.GetElementsByTagName("LEDGER"))
            {
                Func<string, string> get = n => { var e = l.GetElementsByTagName(n); return e.Count > 0 ? e[0].InnerText.Trim() : ""; };
                string name = l.GetAttribute("NAME");
                if (name.Length == 0) name = get("NAME");
                decimal closing;
                string text = Regex.Replace(get("CLOSINGBALANCE"), "[^0-9.-]", "");
                decimal.TryParse(text, NumberStyles.AllowDecimalPoint | NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture, out closing);
                string parent = get("PARENT"), primary = get("AOC4GROUP");
                list.Add(new Balance { Name = name, Group = Ledger.Knows(parent) || primary.Length == 0 ? parent : primary, Closing = closing });
            }
            return list;
        }

        /// <summary>Tally shows credit balances as positive and debit balances as negative.</summary>
        public static FoundSet Import(string address, string company, DateTime from, DateTime to, Dictionary<string, string> remembered)
        {
            var now = Fetch(address, company, from, to);
            var before = new Dictionary<string, decimal>();
            foreach (Balance b in Fetch(address, company, from.AddYears(-1), from.AddDays(-1))) before[b.Name] = b.Closing;
            var set = new FoundSet { Source = "TallyPrime", Ledgers = true };
            foreach (Balance b in now)
            {
                decimal py;
                before.TryGetValue(b.Name, out py);
                if (b.Closing == 0 && py == 0) continue;
                string target;
                bool known = remembered.TryGetValue(b.Name, out target) && (target.Length == 0 || Form.ByKey.ContainsKey(target));
                set.Rows.Add(new Found
                {
                    Label = b.Name, Where = b.Group, CreditPositive = true, Cy = Num.Show(b.Closing), Py = Num.Show(py),
                    Hint = known ? "As you chose before" : b.Group == "Sales Accounts" ? "Choose goods made, goods traded or services" : "", Target = known ? target : Ledger.Guess(b.Name, b.Group)
                });
            }
            set.Notes.Add("Minus means a debit balance. Loans due within a year, closing stock and this year's profit in reserves usually need a change by hand.");
            return set;
        }
    }
}
