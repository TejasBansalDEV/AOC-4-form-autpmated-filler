// Checks everything except the windows. All company data here is invented.
#include "sample.h"
#include "../core/check.h"
#include "../core/layout.h"
#include "../core/zip.h"
#include "../read/extract.h"
#include "../read/ocr.h"
#include "../write/draw.h"
#include "../write/excel.h"
#include "ocr_test.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace aoc;

static int passed, failed;
static string work;

static void report(bool ok, const string& what, const string& want, const string& got) {
    if (ok) { passed++; return; }
    failed++;
    printf("  FAIL %s\n    expected: %s\n    actual:   %s\n", what.c_str(), want.c_str(), got.c_str());
}
static string str(const string& s) { return s; }
static string str(const char* s) { return s; }
static string str(int64_t n) { return std::to_string(n); }
static string str(int n) { return std::to_string(n); }
static string str(size_t n) { return std::to_string(n); }
static string str(const optional<Dec>& d) { return d ? num::raw(*d) : "nothing"; }
static string str(const optional<Date>& d) { return d ? dates::show(*d) : "nothing"; }
template <class A, class B> static void is(const A& got, const B& want, const string& what) { string a = str(got), b = str(want); report(a == b, what, b, a); }
static void yes(bool ok, const string& what) { report(ok, what, "true", "false"); }
template <class F> static string error(F f) { try { f(); } catch (const Fail& e) { return e.what(); } return ""; }
static optional<Dec> rs(double v) { return num::fromDouble(v); }

static string file(const string& name, const string& bytes) { string p = joinPath(work, name); writeFile(p, bytes); return p; }

static const vector<string> Expect = { "bs.share_capital", "bs.reserves", "bs.lt_borrow", "bs.lt_prov", "bs.tp_msme", "bs.tp_other", "bs.other_cl", "bs.st_prov", "bs.ppe", "bs.inventory", "bs.receivables", "bs.cash" };

static void compare(const Filing& f, const string& what) {
    Filing s = sample();
    for (const string& k : Expect) for (const char* y : { ".cy", ".py" }) is(num::parse(f.get(k + y)), num::parse(s.get(k + y)), what + " " + k + y);
    auto a = f.stated.find("bs.total_a.cy"), b = f.stated.find("bs.total_el.py");
    yes(a != f.stated.end() && a->second == "1030776" && b != f.stated.end() && b->second == "862330", what + " keeps the totals to compare");
}
static Filing imported(const string& path) { Filing f; apply(readAccounts(path), f); return f; }

// ---- The form

static void definition() {
    const Form& form = Form::get();
    for (auto& r : form.rows) {
        for (auto& p : r->sum) yes(form.row(p.second) || form.find(p.second), r->key + " adds " + p.second);
        if (!r->ifKey.empty()) {
            const Row* other = form.row(r->ifKey);
            yes(other != nullptr, r->key + " depends on " + r->ifKey);
            if (other && other->type == "opt") yes(std::count(other->options.begin(), other->options.end(), r->ifValue) == 1, r->key + " depends on a real option");
        }
        if (r->type == "opt") yes(r->options.size() > 1, r->key + " has options");
    }
    is(form.row("bd.nature")->options[2], "Revised Financial statements u/s 130", "option text");
    // Everything that can be typed is on the printed form.
    std::set<string> drawn;
    for (const Piece& p : formLayout()) { for (const string& k : { p.key, p.key2 }) if (!k.empty()) { drawn.insert(k); yes(form.row(k) || form.row(k + ".1"), "the layout knows " + k); } }
    for (auto& r : form.rows) { if (starts(r->key, "old.") || starts(r->key, "fy.p")) continue; string grid = r->key.substr(0, r->key.find('.')); if (!drawn.count(r->key) && !drawn.count(grid)) yes(r->isTotal(), "the layout shows " + r->key); }
}

static void numbers() {
    is(num::parse("1,23,456.50"), rs(123456.5), "indian grouping");
    is(num::parse("(5,000)"), rs(-5000), "brackets are negative");
    is(num::parse("\xE2\x82\xB9 12,000"), rs(12000), "rupee sign");
    is(num::parse("-"), rs(0), "dash is zero");
    is(num::parse("12 lakhs"), optional<Dec>(), "words are not numbers");
    is(num::parse("31/03/2026"), optional<Dec>(), "dates are not numbers");
    is(num::show(*rs(12345678)), "1,23,45,678", "show crores");
    is(num::show(*rs(-123456.5)), "-1,23,456.5", "show negative");
    is(num::show(*rs(999)), "999", "show small");
    is(num::raw(*num::parse("92,23,37,20,36,854.75")), "922337203685" "4.75", "large amounts keep every digit");
    is(num::parse("99999999999999999999999"), optional<Dec>(), "amounts that do not fit are refused");
    is(dates::parse("31/02/2026"), optional<Date>(), "impossible date");
    is(dates::parse("1-4-2025"), "01/04/2025" , "date format");
    is(dates::find("for the year ended 31st March, 2026 and March 31, 2025").size(), (size_t)2, "dates in a sentence");
    bool said = false;
    is(unitIn("(Rs. in lakhs)", &said), (int64_t)100000, "lakhs");
    is(unitIn("(All amounts in Indian Rupees thousands, unless otherwise stated)"), (int64_t)1000, "thousands");
    is(unitIn("(Amount in Rs.)", &said), (int64_t)1, "rupees");
    yes(said, "a heading can say that amounts are in rupees");
    is(unitIn("Investment in land"), (int64_t)1, "words with in");
}

static void valid() {
    Filing f = sample();
    is(f.amount("bs.total_el.cy"), rs(1030776), "liabilities total");
    is(f.amount("bs.total_a.cy"), rs(1030776), "assets total");
    is(f.amount("pl.income.cy"), rs(2505211), "income");
    is(f.amount("pl.expenses.cy"), rs(2220000), "expenses");
    is(f.amount("pl.profit.cy"), rs(215211), "profit");
    is(f.amount("eq.close.paid"), rs(100000), "closing capital");
    string errors, warnings;
    for (const Issue& i : check::run(f)) (i.error ? errors : warnings) += i.text + "; ";
    is(errors, "", "sample has no errors");
    is(warnings, "", "sample has no warnings");
    auto empty = check::run(Filing());
    yes(std::count_if(empty.begin(), empty.end(), [](const Issue& i) { return i.error; }) > 20, "an empty filing has errors");
    yes(std::all_of(empty.begin(), empty.end(), [](const Issue& i) { return i.section(); }), "every issue leads to a section");
}

static void expect(const Filing& f, const string& part, const string& what) {
    string all;
    for (const Issue& i : check::run(f)) all += i.text + "; ";
    report(has(all, part), what, part, all.substr(0, 300));
}

static void mistakes() {
    const char* bad[][3] = {
        { "bs.cash.cy", "250001", "does not balance for the current year" }, { "bs.cash.py", "1", "does not balance for the previous year" }, { "co.cin", "U62010DL2018PTC12345", "CIN is not in the right format" }, { "bd.date", "30/03/2026", "before the year ended" },
        { "au.date", "31/08/2026", "auditors cannot sign before" }, { "agm.date", "01/01/2099", "cannot be in the future" }, { "agm.held", "No", "need an AGM that was held" }, { "agm.due", "31/01/2027", "within 9 months" }, { "be.unsecured.cy", "1", "Net trade receivables" },
        { "ba.tl_bank.cy", "300001", "Unsecured long-term borrowings are more" }, { "prod.1.turn", "99999999", "more than revenue" }, { "gen.sch3", "No", "Schedule III must be Yes" }, { "pl.finance.cy", "", "1 amount box is empty" }, { "bs.ppe.cy", "-5", "cannot be negative" },
        { "bs.reserves.cy", "465320", "Reserves moved by" }, { "eq.open.paid", "90000", "in the share table" }, { "eq.public.premium", "10", "premium needs a number of shares" }, { "bd.nature", "Revised Financial statements u/s 130", "is needed for revised statements" },
        { "dec.pro", "Company secretary (in whole-time practice)", "certificate of practice" }, { "sign.1.id", "123", "a DIN has 8 digits" }, { "co.cin", "L62010DL2018PLC123456", "may need AOC-4 XBRL" }
    };
    for (auto& b : bad) { Filing f = sample(); f.set(b[0], b[1]); expect(f, b[2], string(b[0]) + "=" + b[1]); }
    Filing f = sample();
    f.unconfirmed.insert("bs.cash.cy");
    expect(f, "read from a scan", "scanned figures must be confirmed");
    f = sample();
    f.stated["pl.revenue.cy"] = "2600000";
    expect(f, "the document shows 26,00,000", "document totals are compared");
}

static void dueDates() {
    string why;
    Filing f = sample();
    is(check::dueDate(f, why), "30/10/2026", "30 days after the AGM");
    f.set("agm.date", "15/09/2026");
    is(check::dueDate(f, why), "15/10/2026", "the earlier of AGM and due date counts");
    f.set("co.cin", "U62010DL2018OPC123456");
    is(check::dueDate(f, why), "27/09/2026", "one person company");
    is(check::alsoNeeded(sample()).size(), (size_t)3, "linked forms for a simple company");
}

static void nextYear() {
    Filing n = sample().nextYear();
    is(n.year(), "FY 2026-27", "year moves on");
    is(n.get("fy.from"), "01/04/2026", "start date");
    is(n.get("bs.cash.py"), "250000", "this year becomes last year");
    is(n.get("bs.cash.cy"), "", "current year is empty");
    is(n.get("eq.open.paid"), "100000", "closing shares become opening shares");
    is(n.get("sign.1.date") + n.get("bd.date") + n.get("dec.res_no"), "", "dates are not carried over");
    is(n.get("sign.1.name"), "Asha Example", "signatories are kept");
    Filing leap;
    leap.set("fy.to", "31/03/2027");
    is(leap.nextYear().get("fy.to"), "31/03/2028", "leap year");
}

static void storage() {
    Store a(joinPath(work, "a"));
    Filing f = sample();
    f.set("co.address", "1 \"Quoted\" Road\n\xE0\xA4\xA8\xE0\xA4\x88 \xE0\xA4\xA6\xE0\xA4\xBF\xE0\xA4\xB2\xE0\xA5\x8D\xE0\xA4\xB2\xE0\xA5\x80", "typed");
    a.save(f);
    a.save(f);
    a.saveLedgers(f, { { "Rent", "pl.other_exp" } });
    is(a.all().size(), (size_t)1, "saving twice makes one filing");
    Filing back = a.all().at(0);
    is(back.get("co.address"), f.get("co.address"), "text survives saving");
    is(back.values.size(), f.values.size(), "all values survive saving");
    writeFile(joinPath(joinPath(a.root, "filings"), "broken.json"), "{");
    is(a.all().size(), (size_t)1, "a damaged file does not hide the others");
    is(a.unreadable.size() == 1 ? a.unreadable[0] : "", "broken.json", "a damaged file is reported");
    string zip = joinPath(work, "b.zip");
    a.backup(zip);
    Store b(joinPath(work, "b"));
    is(b.restore(zip), 1, "restore");
    is(b.ledgers(f)["Rent"], "pl.other_exp", "ledger choices are restored");
    Filing newer = b.all().at(0);
    newer.set("co.members", "3");
    b.save(newer);
    is(b.restore(zip), 0, "restore keeps newer work");
    is(b.all().at(0).get("co.members"), "3", "newer work is still there");
    b.remove(newer);
    is(std::to_string(b.all().size()) + "/" + std::to_string(filesIn(joinPath(b.root, "deleted"), ".json").size()), "0/1", "removed filings are kept aside");
    // A filing saved by version 1
    Filing old = Filing::fromJson("{\"Id\":\"0123456789abcdef0123456789abcdef\",\"Status\":\"Filed\",\"Srn\":\"AA1\",\"Values\":{\"co.name\":\"Old Example Limited\",\"bs.cash.cy\":\"12\"},\"Sources\":{\"bs.cash.cy\":\"x.xlsx: Cash\"},\"Unconfirmed\":[\"bs.cash.cy\"]}");
    is(old.company() + "/" + old.status + "/" + old.srn + "/" + old.get("bs.cash.cy") + "/" + std::to_string(old.unconfirmed.size()), "Old Example Limited/Filed/AA1/12/1", "filings of version 1 open");
}

// ---- Import

static void excelImport() {
    string path = file("accounts.xlsx", workbook({ { "BS", Accounts } }));
    Filing f = imported(path);
    compare(f, "excel");
    yes(starts(f.sources["bs.cash.cy"], "accounts.xlsx"), "source is kept");
    is(f.unconfirmed.size(), (size_t)0, "excel figures need no scan check");
    is(f.get("co.name") + " " + f.get("fy.to"), "Sample Widgets Private Limited 31/03/2026", "name and year come along");
    Table lakhs = Accounts;
    lakhs[1][0] = "Balance Sheet (Rs. in lakhs)";
    for (auto& r : lakhs) for (size_t i = 3; i < r.size(); i++) if (auto v = num::parse(r[i])) { char b[40]; snprintf(b, sizeof b, "%.5f", num::toDouble(*v) / 100000); r[i] = b; }
    FoundSet set = readAccounts(file("lakhs.xlsx", workbook({ { "BS", lakhs } })));
    is(set.unit, (int64_t)100000, "lakhs are noticed");
    f = Filing();
    apply(set, f);
    is(f.get("bs.ppe.cy"), "410000", "lakhs become rupees");
    yes(!error([] { readAccounts(file("old.xls", "\xD0\xCF\x11\xE0\xA1\xB1\x1A\xE1 cut short")); }).empty(), "a damaged .xls file gets a message");
    yes(!error([] { readAccounts(file("cut.xlsx", "PK\x03\x04 cut short")); }).empty(), "a damaged .xlsx file gets a message");

    // The same table in other kinds of file
    string csv, html = "<html><table>", xml = "<?xml version=\"1.0\"?><?mso-application progid=\"Excel.Sheet\"?><Workbook xmlns=\"urn:schemas-microsoft-com:office:spreadsheet\" xmlns:ss=\"urn:schemas-microsoft-com:office:spreadsheet\"><Worksheet ss:Name=\"BS\"><Table>";
    string word = "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:body><w:tbl>";
    for (auto& r : Accounts) {
        html += "<tr>"; xml += "<Row>"; word += "<w:tr>";
        for (size_t c = 0; c < r.size(); c++) {
            auto v = c > 2 ? num::parse(r[c]) : optional<Dec>();
            string shown = v ? num::show(*v) + ".00" : r[c];
            csv += (c ? "," : "") + string("\"") + shown + "\"";
            html += "<td>" + escapeXml(shown) + "</td>";
            xml += v ? "<Cell><Data ss:Type=\"Number\">" + num::raw(*v) + "</Data></Cell>" : "<Cell><Data ss:Type=\"String\">" + escapeXml(r[c]) + "</Data></Cell>";
            word += "<w:tc><w:p><w:r><w:t>" + escapeXml(shown) + "</w:t></w:r></w:p></w:tc>";
        }
        csv += "\r\n"; html += "</tr>"; xml += "</Row>"; word += "</w:tr>";
    }
    compare(imported(file("accounts.csv", csv)), "csv");
    compare(imported(file("accounts.html", html + "</table></html>")), "html");
    compare(imported(file("named.xls", html + "</table></html>")), "html that is called .xls");
    compare(imported(file("accounts.xml", xml + "</Table></Worksheet></Workbook>")), "xml spreadsheet");
    compare(imported(file("accounts.docx", Zip::make({ { "word/document.xml", word + "</w:tbl></w:body></w:document>" } }))), "word");
}

static void notesImport() {
    Table pl = {
        { "Statement of Profit and Loss for the year ended 31st March, 2026" }, { "Particulars", "Note", "31-Mar-2026", "31-Mar-2025" },
        { "Revenue from operations", "12", "2500000", "1900000" }, { "Other Income", "13", "5211", "3110" }, { "Total Income", "", "2505211", "1903110" },
        { "Expenses:" }, { "Purchases of Stock-in-Trade", "", "1400000", "1100000" }, { "Changes in inventories of Stock-in-Trade", "", "-30446", "-10330" }, { "Employee benefits expense", "16", "500000", "420000" }, { "Finance costs", "", "35000", "42000" },
        { "Depreciation and amortisation expense", "", "40000", "45000" }, { "Other expenses", "18", "275446", "236440" }, { "Total Expenses", "", "2220000", "1833110" }, { "Profit before tax", "", "285211", "70000" }, { "Current tax", "", "70000", "20000" }, { "Profit for the period", "", "215211", "50000" }
    };
    Table notes = {
        { "Notes to the financial statements" }, { "Particulars", "31-Mar-2026", "31-Mar-2025" },
        { "Note 12 Revenue from operations" }, { "Sale of traded goods", "2000000", "1500000" }, { "Sale of services", "500000", "400000" }, { "Total", "2500000", "1900000" },
        { "Note 13 Other income" }, { "Interest on fixed deposits", "5211", "3110" }, { "Total", "5211", "3110" },
        { "Note 18 Other expenses" }, { "Rent", "120000", "120000" }, { "Electricity expenses", "45446", "40440" }, { "Insurance", "10000", "8000" }, { "Payment to auditors" }, { "Statutory audit fee", "15000", "15000" }, { "Tax audit fee", "5000", "5000" }, { "Miscellaneous expenses", "80000", "48000" }, { "Total", "275446", "236440" }
    };
    FoundSet set = readAccounts(file("notes.xlsx", workbook({ { "BS", Accounts }, { "PL", pl }, { "Notes", notes } })));
    yes(set.agrees, "statement totals agree");
    Filing f;
    apply(set, f);
    compare(f, "with notes");
    const char* want[][2] = { { "pl.d_traded.cy", "2000000" }, { "pl.d_service.py", "400000" }, { "pl.oi_int.cy", "5211" }, { "pl.audit_fee.cy", "20000" }, { "pl.power.cy", "45446" }, { "pl.insurance.py", "8000" }, { "pl.other_exp.cy", "200000" }, { "pl.other_exp.py", "168000" }, { "q.rent", "120000" }, { "pl.cur_tax.cy", "70000" }, { "pl.chg_sit.cy", "-30446" } };
    for (auto& w : want) is(f.get(w[0]), w[1], string("notes: ") + w[0]);
    is(f.amount("pl.profit.cy"), rs(215211), "profit from the statement");
    // The next filing: this year's accounts are last year there.
    Filing next;
    next.set("fy.from", "01/04/2026");
    next.set("fy.to", "31/03/2027");
    yes(apply(set, next).lastYear, "accounts of last year are noticed");
    is(next.get("bs.cash.py") + "/" + next.get("bs.cash.cy"), "250000/", "accounts of last year fill the previous year");
}

static void trialBalance() {
    FoundSet set = readAccounts(file("tb.csv", "Particulars,Debit,Credit\r\nEquity Share Capital,,\"1,00,000.00\"\r\nSalary to staff,\"5,00,000.00\",\r\nWages,1000,\r\nGrand Total,\"5,01,000\",\"1,00,000\"\r\n"));
    yes(set.ledgers, "debit and credit columns mean ledgers");
    is(set.rows.size(), (size_t)3, "grand total is left out");
    Filing f;
    apply(set, f);
    is(f.get("pl.employee.cy"), "501000", "ledgers with one target are added, debit is positive for expenses");
    is(f.get("bs.share_capital.cy"), "100000", "credit is positive for capital");
    // Closing stock is not in a trial balance.
    set = readAccounts(file("tb2.csv", "Example Traders Private Limited\r\nTrial Balance 1-Apr-25 to 31-Mar-26\r\nParticulars,Debit,Credit\r\nShare Capital,,100000\r\nReserves & Surplus,,50000\r\nOpening Stock,20000,\r\nPurchase,300000,\r\nSales,,400000\r\nHDFC Bank,130000,\r\nOffice Rent,60000,\r\nSundry Debtors,40000,\r\nGrand Total,550000,550000\r\n"));
    yes(set.asksStock, "closing stock is asked for");
    is(set.to, "31/03/2026", "the period is read");
    set.stock = rs(35000);
    f = Filing();
    apply(set, f);
    is(f.amount("pl.profit.cy"), rs(55000), "profit with the closing stock");
    is(f.get("bs.reserves.cy"), "105000", "the profit goes to reserves");
    is(f.amount("bs.total_el.cy"), f.amount("bs.total_a.cy"), "a trial balance gives a balance sheet that balances");
    // Groups of Tally with their ledgers must not count twice.
    set = readAccounts(file("groups.csv", "Trial Balance as at 31-Mar-2026\r\nParticulars,Debit,Credit\r\nCurrent Liabilities,,115455\r\nSundry Creditors,,100455\r\nGST Payable,,15000\r\nCurrent Assets,500000,\r\nSundry Debtors,250000,\r\nBank Accounts,250000,\r\nIndirect Expenses,355565,\r\nSalary,355565,\r\nCapital Account,,740110\r\nGrand Total,855565,855565\r\n"));
    f = Filing();
    apply(set, f);
    is(f.get("bs.tp_other.cy") + "/" + f.get("bs.other_cl.cy") + "/" + f.get("bs.receivables.cy") + "/" + f.get("bs.cash.cy") + "/" + f.get("pl.employee.cy"), "100455/15000/250000/250000/355565", "groups are not counted twice");
}

static void tallyImport() {
    auto ledger = [](const string& n, const string& g, const string& v) { return "<LEDGER NAME=\"" + n + "\"><PARENT TYPE=\"String\">" + g + "</PARENT><CLOSINGBALANCE TYPE=\"Amount\">" + v + "</CLOSINGBALANCE><AOC4GROUP>" + g + "</AOC4GROUP></LEDGER>"; };
    string answer = "<ENVELOPE><BODY><DATA><COLLECTION>" + ledger("Share Capital", "Capital Account", "100000.00") + ledger("HDFC &amp; Co", "Bank Accounts", "-250000.00") + ledger("Office Salary", "Indirect Expenses", "-500000.00") + ledger("Sales 18%", "Sales Accounts", "2000000.00") + ledger("Unused", "&#4; Primary", "0.00") + "</COLLECTION></DATA></BODY></ENVELOPE>";
    FoundSet set;
    addLedgers(set, onlyLedgers(tallyAnswer(answer), true), { { "Sales 18%", "pl.e_traded" } });
    is(set.rows.size(), (size_t)4, "empty ledgers are left out");
    Filing f;
    apply(set, f);
    is(f.get("bs.cash.cy") + "/" + f.get("pl.employee.cy") + "/" + f.get("pl.e_traded.cy"), "250000/500000/2000000", "ledgers of an open Tally, with an earlier choice");
    string ask = tallyRequest("A & B", { 2025, 4, 1 }, { 2026, 3, 31 });
    yes(has(ask, "<TALLYREQUEST>Export</TALLYREQUEST>") && !has(ask, "Import") && has(ask, "A &amp; B") && has(ask, "20250401") && has(ask, "20260331"), "tally is only read");

    auto row = [](const string& n, const string& dr, const string& cr) { return "<DSPACCNAME><DSPDISPNAME>" + n + "</DSPDISPNAME></DSPACCNAME><DSPACCINFO><DSPCLDRAMT><DSPCLDRAMTA>" + dr + "</DSPCLDRAMTA></DSPCLDRAMT><DSPCLCRAMT><DSPCLCRAMTA>" + cr + "</DSPCLCRAMTA></DSPCLCRAMT></DSPACCINFO>\r\n"; };
    string tb = "<ENVELOPE>" + row("Capital Account", "", "100000.00") + row("Sundry Creditors", "", "50000.00") + row("Fixed Assets", "-90000.00", "") + row("Bank Accounts", "-60000.00", "") + "</ENVELOPE>";
    f = imported(file("TrialBal.xml", tb));
    is(f.get("bs.share_capital.cy") + "/" + f.get("bs.tp_other.cy") + "/" + f.get("bs.ppe.cy") + "/" + f.get("bs.cash.cy"), "100000/50000/90000/60000", "trial balance saved by Tally as xml");
    string wide = "\xFF\xFE";
    for (char c : tb) { wide += c; wide += '\0'; }
    f = imported(file("TrialBal16.xml", wide));
    is(f.get("bs.ppe.cy"), "90000", "the same in UTF-16, as Tally writes it");

    string masters = "<ENVELOPE><BODY><IMPORTDATA><REQUESTDATA><TALLYMESSAGE><GROUP NAME=\"Local Creditors\"><PARENT>Sundry Creditors</PARENT></GROUP></TALLYMESSAGE>"
        "<TALLYMESSAGE><LEDGER NAME=\"A &amp; Co\"><PARENT>Local Creditors</PARENT><CLOSINGBALANCE>60000.00</CLOSINGBALANCE></LEDGER></TALLYMESSAGE><TALLYMESSAGE><LEDGER NAME=\"B Ltd\"><PARENT>Local Creditors</PARENT><CLOSINGBALANCE>-5000.00</CLOSINGBALANCE></LEDGER></TALLYMESSAGE>"
        "<TALLYMESSAGE><LEDGER NAME=\"Computer\"><PARENT>Fixed Assets</PARENT><CLOSINGBALANCE>-30000.00</CLOSINGBALANCE></LEDGER></TALLYMESSAGE></REQUESTDATA></IMPORTDATA></BODY></ENVELOPE>";
    f = imported(file("Master.xml", masters));
    is(f.get("bs.tp_other.cy") + "/" + f.get("bs.st_loans.cy") + "/" + f.get("bs.ppe.cy"), "60000/5000/30000", "masters: own groups are followed and debit balances of creditors are advances");
    f = imported(file("Master.json", "{\"tallymessage\":[{\"metadata\":{\"type\":\"Ledger\",\"name\":\"Salary\"},\"parent\":\"Indirect Expenses\",\"closingbalance\":\"-100000.00\"},{\"metadata\":{\"type\":\"Ledger\",\"name\":\"Sales\"},\"parent\":\"Sales Accounts\",\"closingbalance\":\"150000.00\"}]}"));
    is(f.get("pl.employee.cy") + "/" + f.get("pl.d_service.cy"), "100000/150000", "json of a newer Tally");

    // Tally's Excel files show Dr and Cr only through the number format, and groups through the indent.
    string styles = "<numFmts count=\"2\"><numFmt numFmtId=\"164\" formatCode=\"&quot;&quot;0.00&quot; Dr&quot;\"/><numFmt numFmtId=\"165\" formatCode=\"&quot;&quot;0.00&quot; Cr&quot;\"/></numFmts><cellXfs count=\"5\"><xf/><xf numFmtId=\"164\"/><xf numFmtId=\"165\"/><xf><alignment indent=\"1\"/></xf><xf><alignment indent=\"2\"/></xf></cellXfs>";
    Table x = { { "Example Traders Private Limited" }, { "Trial Balance" }, { "1-Apr-25 to 31-Mar-26" }, { "Particulars", "Closing Balance" }, { "Current Liabilities", "75000" }, { "Sundry Creditors", "60000" }, { "A & Co", "65000" }, { "B Traders", "5000" }, { "GST Payable", "15000" }, { "Current Assets", "30000" }, { "Bank Accounts", "30000" }, { "SBI", "30000" }, { "Fixed Assets", "45000" }, { "Computers", "45000" } };
    int depth[] = { 0, 0, 0, 0, 0, 3, 4, 4, 3, 0, 3, 4, 0, 3 };
    f = imported(file("tally.xlsx", workbook({ { "Trial Balance", x } }, styles, [&](int r, int c) { return c == 0 ? depth[r] : r < 4 ? 0 : r == 7 || r >= 9 ? 1 : 2; })));
    is(f.get("bs.tp_other.cy") + "/" + f.get("bs.st_loans.cy") + "/" + f.get("bs.other_cl.cy") + "/" + f.get("bs.cash.cy") + "/" + f.get("bs.ppe.cy"), "65000/5000/15000/30000/45000", "excel file saved by Tally");

    // Tally's balance sheet has two sides.
    f = imported(file("BSheet.html", "<table><tr><td colspan=4>Balance Sheet as at 31-Mar-2026</td></tr><tr><td>Liabilities</td><td>Amount</td><td>Assets</td><td>Amount</td></tr><tr><td>Capital Account</td><td>100000</td><td>Fixed Assets</td><td>410000</td></tr><tr><td>Reserves &amp; Surplus</td><td>250110</td><td>Closing Stock</td><td>120776</td></tr><tr><td>Loans (Liability)</td><td>300000</td><td>Sundry Debtors</td><td>250000</td></tr><tr><td>Sundry Creditors</td><td>100455</td><td>Cash-in-hand</td><td>20000</td></tr><tr><td>Provisions</td><td>65000</td><td>Bank Accounts</td><td>230000</td></tr><tr><td>Profit &amp; Loss A/c</td><td>215211</td></tr><tr><td>Total</td><td>1030776</td><td>Total</td><td>1030776</td></tr></table>"));
    is(f.amount("bs.total_el.cy"), rs(1030776), "two sides: liabilities");
    is(f.amount("bs.total_a.cy"), rs(1030776), "two sides: assets");
    is(f.get("bs.reserves.cy") + "/" + f.get("bs.inventory.cy"), "465321/120776", "two sides: reserves with the profit, and stock");
}

// ---- PDF

static void pdfImport() {
    Filing f = imported(file("accounts.pdf", makePdf(printed(Accounts), "Accounts")));
    compare(f, "pdf");
    is(f.unconfirmed.size(), (size_t)0, "digital pdf needs no scan check");
    yes(!error([] { readAccounts(file("cut.pdf", "%PDF-1.4\n1 0 obj\n<<")); }).empty(), "a damaged pdf gets a message");
    // Two headings that stand close together, over two lines
    Page p;
    auto put = [&](double x, double y, const string& s) { p.ops.push_back({ Op::Text, x, y, 0, 0, 9, 0, 0, s }); };
    put(60, 40, "Balance Sheet as at 31st March, 2026"); put(60, 60, "Particulars"); put(418, 60, "As at 31st"); put(496, 60, "As at 31st"); put(406, 71, "March, 2026"); put(478, 71, "March, 2025");
    const char* rows[][3] = { { "Share Capital", "1,00,000.00", "1,00,000.00" }, { "Reserves and Surplus", "4,65,321.00", "2,50,110.00" }, { "Trade receivables", "2,50,000.00", "1,82,000.00" } };
    double y = 90;
    for (auto& r : rows) { put(60, y, r[0]); put(472 - textWidth(r[1], 9, false), y, r[1]); put(550 - textWidth(r[2], 9, false), y, r[2]); y += 14; }
    f = imported(file("narrow.pdf", makePdf({ p }, "x")));
    is(f.get("bs.reserves.cy") + "/" + f.get("bs.reserves.py"), "465321/250110", "column headings that touch");
}

static void figures() {
    vector<Seen> words;
    const char* f[] = { "100000.00", "250110.00", "9033000", "7.50" };
    for (int i = 0; i < 4; i++) words.push_back({ f[i], 10, 90, i * 40.0, 10 });
    auto lines = linesOf(words, 1);
    is(dropUnsure(lines), 1, "one figure is not sure");
    yes(lines.size() == 4 && !lines[2].toks[0].number, "a figure that lost its decimal point is not used");
    is(lines[1].toks[0].number, rs(250110), "figures with paise are used");
}

static void signatures() {
    vector<Page> pages = printed(Accounts);
    auto put = [&](double x, double y, const string& s) { pages[0].ops.push_back({ Op::Text, x, y, 0, 0, 9, 0, 0, s }); };
    put(40, 620, "CIN: U62010DL2018PTC123456  E-mail: accounts@samplewidgets.example");
    put(40, 640, "For Example & Associates"); put(40, 652, "Chartered Accountants"); put(40, 664, "FRN: 012345N"); put(40, 690, "Meera Sample"); put(40, 702, "Partner"); put(40, 714, "Membership No. 123456");
    put(300, 690, "Asha Example"); put(300, 702, "Director"); put(300, 714, "DIN: 01234567"); put(450, 690, "Ravi Example"); put(450, 702, "Managing Director"); put(450, 714, "DIN: 07654321"); put(40, 740, "Date: 01/09/2026");
    Filing f = imported(file("signed.pdf", makePdf(pages, "x")));
    const char* want[][2] = { { "co.cin", "U62010DL2018PTC123456" }, { "co.email", "accounts@samplewidgets.example" }, { "sign.1.id", "01234567" }, { "sign.1.name", "Asha Example" }, { "sign.2.id", "07654321" }, { "sign.2.name", "Ravi Example" }, { "sign.2.role", "Managing Director" }, { "aud.reg", "012345N" }, { "aud.name", "Example & Associates" }, { "aud.mem_no", "123456" }, { "aud.mem_name", "Meera Sample" }, { "bd.date", "01/09/2026" }, { "sign.1.date", "01/09/2026" }, { "fy.from", "01/04/2025" } };
    for (auto& w : want) is(f.get(w[0]), w[1], string("signed accounts: ") + w[0]);
}

// ---- What comes out

static void formPdf() {
    Filing f = full();
    string path = file("form.pdf", makePdf(drawForm(f), "AOC-4"));
    FoundSet set = readAccounts(path);
    yes(set.filed, "the drawn form is recognised");
    yes(set.agrees, "its totals agree");
    Filing back;
    apply(set, back);
    int same = 0;
    for (auto& v : f.values) {
        const Row* r = Form::get().find(v.first);
        if (!r || !f.applies(*r) || v.second.empty()) continue;
        if (back.get(v.first) == v.second) same++; else is(back.get(v.first), v.second, "drawn and read again: " + v.first);
    }
    yes(same > 600, "every box is drawn, got " + std::to_string(same));
    for (auto& v : back.values) if (!v.second.empty() && f.get(v.first).empty()) is(v.second, "", "nothing is made up: " + v.first);

    // Nothing leaves the frame of the page, however long it is.
    f = sample();
    f.set("co.address", "12 \xE0\xA4\x95 Road, Rs \xE2\x82\xB9" "5, " + string(200, 'x'));
    vector<Page> pages = drawForm(f);
    bool inside = true;
    for (const Page& p : pages) for (const Op& o : p.ops) if (o.kind == Op::Text && o.y > 20 && o.y < 780 && (o.x < 18 || o.x + textWidth(o.text, o.size, o.style == 1) > 596)) { inside = false; printf("    outside: %s\n", o.text.c_str()); }
    yes(inside, "nothing runs off the page");
    auto words = [](const string& pdf) { PdfFile file(pdf); string s; for (int i = 0; i < file.pageCount(); i++) for (auto& w : file.page(i).words) s += w.text + " "; return s; };
    string text = words(makePdf(pages, "x"));
    for (const string& want : { string("U62010DL2018PTC123456"), string("1030776"), "Page 1 of " + std::to_string(pages.size()) }) yes(has(text, want), "the form shows " + want);
    yes(!has(text, "DRAFT"), "a complete form is no draft");
    f.set("bs.cash.cy", "1");
    yes(has(words(makePdf(drawForm(f), "x")), "DRAFT"), "a form with mistakes is a draft");

    string old = oldFormPdf(sample());
    PdfFile pdf(old);
    is(pdf.pageCount(), 8, "the form of 2015 has eight pages");
    text = words(old);
    for (const char* want : { "U62010DL2018PTC123456", "FORM", "565321", "21.52", "01234567", "accounts.pdf", "4659" }) yes(has(text, want), string("the form of 2015 shows ") + want);
    yes(starts(old, resource("aoc4-2015.pdf")), "the printed part of the form of 2015 is not touched");
}

static void fillExcel() {
    Table rows = { { "Form AOC-4" }, { "Corporate Identity Number (CIN)" }, { "Date of AGM" }, { "Whether any transactions entered with related party?" }, { "Particulars", "Current reporting period", "Previous reporting period", "Reason for change" } };
    const Form& form = Form::get();
    vector<const Row*> order;
    for (const char* id : { "bs", "breakup", "pl" }) for (const Row* r : form.section(id)->rows) { size_t c = r->label.find(": "); rows.push_back({ c == string::npos ? r->label : r->label.substr(c + 2) }); order.push_back(r); }
    string blank = file("blank.xlsx", workbook({ { "AOC-4", rows } })), done = joinPath(work, "done.xlsx"), before = readFile(blank);
    Filing f = sample();
    Book book = Book::read(before, "blank.xlsx");
    auto places = suggestPlaces(book, f, {});
    FillResult r = fillBook(blank, done, places);
    yes(readFile(blank) == before, "the blank file is not changed");
    yes(r.written > 200, "values are written, got " + std::to_string(r.written));
    Book filled = Book::read(readFile(done), "done.xlsx");
    const Sheet& sheet = filled.sheets[0];
    for (size_t i = 0; i < order.size(); i++) for (int c = 0; c < 2; c++) {
        const Cell* cell = sheet.at((int)i + 6, c + 2);
        string key = order[i]->cellKey(order[i]->cols[(size_t)c]);
        is(cell && cell->number ? num::raw(*cell->number) : "", f.output(key), "filled " + key);
    }
    is(cellNow(filled, "AOC-4", "B3") + "/" + cellNow(filled, "AOC-4", "B4"), "30/09/2026/No", "AGM date and a question that is out of order");
    is(layoutId(filled), layoutId(book), "a filled file has the same layout id");
    for (const Place& p : suggestPlaces(book, f, { { "bs.cash.cy", "AOC-4!D30" } })) if (p.key == "bs.cash.cy") is(p.cell, "D30", "remembered cells are used");
    yes(has(error([&] { fillBook(blank, blank, places); }), "new name"), "the blank file cannot be overwritten");
    Book values = Book::read(valuesBook(f), "values.xlsx");
    bool total = false;
    for (auto& c : values.sheets[0].cells) total |= c.second.number == rs(1030776);
    yes(total, "the list of values has the totals");
}

static void website() {
    auto list = forWebsite(sample());
    bool auto_ = false, cash = false;
    for (const WebItem& i : list) { auto_ |= has(i.label, "Name of the company") || has(i.label, "Entry 1 (name)"); cash |= has(i.label, "Cash and cash equivalents (current year)") && i.value == "250000"; }
    yes(!auto_, "fields the website fills are left out");
    is(list.at(0).value, "U62010DL2018PTC123456", "starts with the CIN");
    yes(cash, "amounts have no commas");
}

/// Damaged files must give a message, never a crash.
static void damage() {
    vector<std::pair<string, string>> files = { { "a.pdf", makePdf(printed(Accounts), "x") }, { "a.xlsx", workbook({ { "BS", Accounts } }) }, { "a.xml", "<ENVELOPE><DSPACCNAME><DSPDISPNAME>Capital</DSPDISPNAME></DSPACCNAME><DSPACCINFO><DSPCLCRAMT><DSPCLCRAMTA>5</DSPCLCRAMTA></DSPCLCRAMT></DSPACCINFO></ENVELOPE>" }, { "a.json", sample().toJson() } };
    unsigned seed = 7;
    auto next = [&] { seed = seed * 1103515245u + 12345u; return seed >> 8; };
    int tried = 0;
    for (auto& f : files) for (int i = 0; i < 150; i++) {
        string s = f.second;
        for (unsigned k = 0; k < 1 + next() % 12; k++) { size_t at = next() % s.size(); if (next() % 4 == 0) s.erase(at, next() % 40); else s[at] = (char)next(); if (s.empty()) s = "x"; }
        if (next() % 10 == 0) s.resize(s.size() / 2);
        string path = file("damaged" + extension(f.first), s);
        try { readAccounts(path); } catch (const Fail&) {}
        try { Filing::fromJson(s); } catch (const Fail&) {}
        tried++;
    }
    is(tried, 600, "damaged files");
}

/// Digits as boxes of 18 by 27 points, with commas that hang below the line and points that do not
static vector<uint8_t> boxes(const string& text, int& width, int& height) {
    width = (int)text.size() * 22 + 80; height = 80;
    vector<uint8_t> gray((size_t)width * (size_t)height, 242);
    auto fill = [&](int x0, int y0, int x1, int y1, uint8_t g) { for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) gray[(size_t)y * (size_t)width + (size_t)x] = g; };
    int x = 30;
    for (char c : text) {
        if (c == ',') { fill(x + 4, 46, x + 8, 50, 20); fill(x + 5, 50, x + 7, 55, 180); x += 11; }      // the tail is only a shade
        else if (c == '.') { fill(x + 4, 46, x + 8, 50, 20); x += 11; }
        else if (c == ' ') x += 11;
        else if (c == '1') { fill(x + 4, 23, x + 11, 50, 20); x += 21; }     // narrow, with much room on its right, as in Arial
        else if (c == '-') { fill(x + 1, 38, x + 11, 41, 20); x += 13; }
        else { fill(x, 23, x + 18, 50, 20); fill(x + 5, 28, x + 13, 45, 242); x += 21; }
    }
    return gray;
}
/// The widths of the gaps between the things on the line
static string gaps(const vector<uint8_t>& gray, int width, int height) {
    string r;
    int last = -1;
    for (int x = 0; x < width; x++) {
        bool ink = false;
        for (int y = 0; y < height; y++) if (gray[(size_t)y * (size_t)width + (size_t)x] < 150) ink = true;
        if (!ink) continue;
        if (last >= 0 && x - last > 1) r += (r.empty() ? "" : " ") + std::to_string(x - last - 1);
        last = x;
    }
    return r;
}
static void commas() {
    auto close = [](const string& text, size_t joints, const string& want) {
        int w, h;
        auto gray = boxes(text, w, h);
        auto found = closeCommas(gray, w, h);
        is(found.size(), joints, "commas in " + text);
        if (!want.empty()) is(gaps(gray, w, h), want, "gaps in " + text);
    };
    close("8,88,888", 2, "3 3 3 3 3");
    close("8,888.88", 1, "3 3 3 7 3 3");            // the decimal point stays where it is
    close("888.88", 0, "3 3 7 3 3");
    close("88,8888", 0, "3 14 3 3 3");              // a date: the comma goes, the gap stays
    close("88,88", 0, "3 7 3 3");                   // no amount has two digits at the end
    close("888888", 0, "3 3 3 3 3");
    close("18,888", 1, "10 3 3 3");                 // the 1 stays with its number
    close("8,18,888", 2, "3 10 3 3 3");
    close("1,11,111.11", 2, "3 14 3 14 14 14 7 14");
    close("-18,888", 1, "6 10 3 3 3");
    close("888 18,888", 1, "3 3 29 10 3 3 3");      // the number before it does not come along
    auto words = [](const vector<Seen>& list, const vector<Joint>& joints) { string r; for (const Seen& s : joinPieces(list, joints)) r += (r.empty() ? "" : "|") + s.text; return r; };
    const vector<Joint> two = { { 125, 20, 47 }, { 175, 20, 47 } };
    is(words({ { "Cash", 10, 60, 33, 27 }, { "4", 105, 123, 33, 27 }, { "IO", 127, 173, 33, 27 }, { "000", 177, 240, 33, 27 } }, two), "Cash|410000", "pieces become one number");
    is(words({ { "Cash", 10, 60, 33, 27 }, { "4", 105, 123, 33, 27 }, { "000", 177, 240, 33, 27 } }, two), "Cash|?", "a number with a piece missing is not guessed");
    is(words({ { "410000", 105, 240, 33, 27 } }, two), "410000", "a whole number stays");
    is(words({ { "1,", 100, 112, 33, 27 }, { "00000.00", 135, 260, 33, 27 }, { "5,00", 400, 450, 33, 27 } }, {}), "100000.00|5,00", "a comma that was left ends a piece");
    is(words({ { "7", 1620, 1639, 33, 27 }, { "1", 1879, 1890, 33, 27 }, { "5000", 1908, 1987, 33, 27 }, { "12000", 2222, 2321, 33, 27 } }, {}), "7|?|12000", "a digit that stands off its number is not dropped");
    is(words({ { "11", 100, 130, 33, 27 }, { "12", 100, 130, 90, 27 } }, {}), "11|12", "other numbers stay apart");

    // A photo of the accounts in which one piece of this year's stock was not seen
    string path = joinPath(work, "photo.bmp");
    writeFile(path, "BM");
    auto photo = [&](bool lost, double slope) {
        return readAccounts(path, [lost, slope](const string&, int) {
            vector<Seen> seen;
            vector<Joint> joints;
            double y = 200;
            const double right[] = { 0, 0, 1640, 1987, 2321 };
            for (auto& row : Accounts) {
                y += 90;
                for (size_t c = 0; c < row.size(); c++) {
                    if (row[c].empty()) continue;
                    if (c < 2) { double x = c ? 190 : 104; for (const string& w : split(row[c], ' ')) { seen.push_back({ w, x, x + (double)w.size() * 15, y, 27 }); x += (double)w.size() * 15 + 12; } continue; }
                    auto v = c > 2 ? num::parse(row[c]) : optional<Dec>();
                    auto pieces = v ? split(num::show(*v), ',') : vector<string>{ row[c] };
                    double x = right[c];
                    for (size_t i = pieces.size(); i-- > 0;) {
                        double from = x - (double)pieces[i].size() * 20;
                        if (!(lost && row[1] == "Inventories" && c == 3 && i == 1)) seen.push_back({ pieces[i], from, x, y, 27 });
                        x = from - 4;
                        if (i) joints.push_back({ x + 2, y - 13, y + 13 });
                    }
                }
            }
            for (Seen& w : seen) w.mid += slope * w.left;
            for (Joint& j : joints) { j.top += slope * j.x; j.bottom += slope * j.x; }
            auto whole = joinPieces(seen, joints);
            is(std::fabs(straighten(whole) - slope) < 0.002, true, "the slope of the page is found: " + std::to_string(slope));
            return whole;
        });
    };
    for (double slope : { 0.0, 0.007, 0.03, -0.03 }) for (bool lost : { false, true }) {
        FoundSet set = photo(lost, slope);
        Filing f;
        apply(set, f);
        string what = lost ? "photo with a lost piece: " : "photo: ";
        is(f.get("bs.inventory.cy"), lost ? "" : "120776", what + "stock this year");
        is(f.get("bs.inventory.py"), "90330", what + "stock last year");
        is(f.get("bs.reserves.cy"), "465321", what + "reserves this year");
        is(f.get("bs.cash.py"), "140000", what + "cash last year");
        is(f.get("bs.tp_other.py"), "60220", what + "creditors last year");
    }
}

int main(int argc, char** argv) {
    work = argc > 1 ? argv[1] : "work";
    for (const char* ext : { ".xlsx", ".csv", ".xml", ".json", ".pdf", ".html", ".xls", ".docx", ".zip" }) if (folderExists(work)) for (const string& f : filesIn(work, ext)) removeFile(joinPath(work, f));
    for (const char* sub : { "a", "b" }) for (const char* folder : { "filings", "deleted", "ledgers" }) { string p = joinPath(joinPath(work, sub), folder); if (folderExists(p)) for (const string& f : filesIn(p, ".json")) removeFile(joinPath(p, f)); }
    makeFolder(work);
    string only = argc > 2 ? argv[2] : "";
    const std::pair<const char*, void (*)()> all[] = {
        { "form definition", definition }, { "numbers and dates", numbers }, { "valid filing", valid }, { "checks catch mistakes", mistakes }, { "due dates", dueDates }, { "next year", nextYear }, { "storage and backup", storage },
        { "excel import", excelImport }, { "statements with notes", notesImport }, { "trial balance import", trialBalance }, { "tally import", tallyImport }, { "pdf import", pdfImport }, { "lost decimal point", figures }, { "signatures", signatures }, { "commas in scans", commas },
        { "scan import", [] { ocrTest(work, Accounts, [](bool ok, const string& what) { yes(ok, what); }); } },
        { "form as pdf", formPdf }, { "fill excel", fillExcel }, { "website list", website }, { "damaged files", damage }
    };
    for (auto& t : all) {
        if (!only.empty() && only != t.first) continue;
        auto start = std::chrono::steady_clock::now();
        int before = failed;
        try { t.second(); }
        catch (const std::exception& e) { failed++; printf("  FAIL %s: %s\n", t.first, e.what()); }
        printf("%s %s (%d ms)\n", failed == before ? "ok  " : "BAD ", t.first, (int)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count());
        fflush(stdout);
    }
    printf("%d checks passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
