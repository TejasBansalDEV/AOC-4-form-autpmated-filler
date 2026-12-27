// Invented accounts for the tests, in several kinds of file
#pragma once
#include "../core/filing.h"
#include "../core/zip.h"
#include "../read/book.h"
#include "../write/draw.h"

#include <cstdlib>

using namespace aoc;

using Table = vector<vector<string>>;

/// A small Excel file. Text that reads as a number is stored as one, unless it starts with an apostrophe.
inline string workbook(const vector<std::pair<string, Table>>& sheets, const string& styles = "", const std::function<int(int, int)>& style = nullptr) {
    const string head = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>", ns = "http://schemas.openxmlformats.org/spreadsheetml/2006/main", rel = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
    vector<std::pair<string, string>> parts;
    string list, rels;
    for (size_t i = 0; i < sheets.size(); i++) {
        string id = std::to_string(i + 1), s = head + "<worksheet xmlns=\"" + ns + "\"><sheetData>";
        for (size_t r = 0; r < sheets[i].second.size(); r++) {
            s += "<row r=\"" + std::to_string(r + 1) + "\">";
            for (size_t c = 0; c < sheets[i].second[r].size(); c++) {
                const string& v = sheets[i].second[r][c];
                if (v.empty()) continue;
                string at = colName((int)c + 1) + std::to_string(r + 1), st = style ? " s=\"" + std::to_string(style((int)r, (int)c)) + "\"" : "";
                char* end = nullptr;
                strtod(v.c_str(), &end);
                if (*end == 0) s += "<c r=\"" + at + "\"" + st + "><v>" + v + "</v></c>";
                else s += "<c r=\"" + at + "\"" + st + " t=\"inlineStr\"><is><t>" + escapeXml(v[0] == '\'' ? v.substr(1) : v) + "</t></is></c>";
            }
            s += "</row>";
        }
        parts.push_back({ "xl/worksheets/sheet" + id + ".xml", s + "</sheetData></worksheet>" });
        list += "<sheet name=\"" + escapeXml(sheets[i].first) + "\" sheetId=\"" + id + "\" r:id=\"rId" + id + "\"/>";
        rels += "<Relationship Id=\"rId" + id + "\" Type=\"" + rel + "/worksheet\" Target=\"worksheets/sheet" + id + ".xml\"/>";
    }
    parts.push_back({ "xl/workbook.xml", head + "<workbook xmlns=\"" + ns + "\" xmlns:r=\"" + rel + "\"><sheets>" + list + "</sheets><calcPr calcId=\"1\"/></workbook>" });
    parts.push_back({ "xl/_rels/workbook.xml.rels", head + "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">" + rels + "</Relationships>" });
    if (!styles.empty()) parts.push_back({ "xl/styles.xml", head + "<styleSheet xmlns=\"" + ns + "\">" + styles + "</styleSheet>" });
    return Zip::make(parts);
}
inline Filing sample() {
    Filing f;
    f.id = "0123456789abcdef0123456789abcdef";
    const char* v = "co.cin=U62010DL2018PTC123456|co.name=Sample Widgets Private Limited|co.auth_capital=1000000|co.members=2|fy.from=01/04/2025|fy.to=31/03/2026|bd.date=01/09/2026|bd.nature=Adopted Financial statements|bd.prov_filed=No|bd.adjourned=No|"
        "sign.1.id=01234567|sign.1.name=Asha Example|sign.1.role=Director|sign.1.date=01/09/2026|sign.2.id=07654321|sign.2.name=Ravi Example|sign.2.role=Director|sign.2.date=01/09/2026|"
        "br.date=01/09/2026|brsign.1.id=01234567|brsign.1.name=Asha Example|brsign.1.role=Director|brsign.1.date=01/09/2026|au.date=02/09/2026|agm.held=Yes|agm.date=30/09/2026|agm.due=30/09/2026|agm.ext=No|"
        "sub.is=No|sub.has=No|aud.adt1=X12345678|gen.industry=Commercial & Industrial|gen.sch3=Yes|gen.cfs=No|bk.elec=No|"
        "bs.share_capital.cy=100000|bs.share_capital.py=100000|bs.reserves.cy=465321|bs.reserves.py=250110|bs.lt_borrow.cy=300000|bs.lt_borrow.py=400000|bs.tp_msme.cy=20000|bs.tp_msme.py=10000|bs.tp_other.cy=80455|bs.tp_other.py=60220|bs.other_cl.cy=15000|bs.other_cl.py=12000|bs.st_prov.cy=50000|bs.st_prov.py=30000|"
        "bs.ppe.cy=410000|bs.ppe.py=450000|bs.inventory.cy=120776|bs.inventory.py=90330|bs.receivables.cy=250000|bs.receivables.py=182000|bs.cash.cy=250000|bs.cash.py=140000|"
        "ba.tl_bank.cy=100000|ba.tl_bank.py=150000|be.unsecured.cy=250000|be.unsecured.py=182000|p.networth=565321|p.depr=40000|p.gross_ppe=600000|p.lease_conv=No|"
        "eq.open.shares=10000|eq.open.nominal=100000|eq.open.paid=100000|"
        "pl.d_traded.cy=2000000|pl.d_traded.py=1500000|pl.d_service.cy=500000|pl.d_service.py=400000|pl.oi_int.cy=5211|pl.oi_int.py=3110|pl.purchases.cy=1400000|pl.purchases.py=1100000|pl.chg_sit.cy=-30446|pl.chg_sit.py=-10330|pl.employee.cy=500000|pl.employee.py=420000|pl.audit_fee.cy=20000|pl.audit_fee.py=20000|pl.finance.cy=35000|pl.finance.py=42000|pl.depr.cy=40000|pl.depr.py=45000|pl.other_exp.cy=255446|pl.other_exp.py=216440|pl.cur_tax.cy=70000|pl.cur_tax.py=20000|"
        "pl.eps_b1.cy=21.52|pl.eps_b1.py=5|pl.eps_d1.cy=21.52|pl.eps_d1.py=5|pl.eps_b2.cy=21.52|pl.eps_b2.py=5|pl.eps_d2.cy=21.52|pl.eps_d2.py=5|q.eps_b=21.52|q.eps_d=21.52|"
        "prod.count=1|prod.1.code=4659|prod.1.desc=Widgets|prod.1.turn=2000000|rp.any=No|csr.app=Not applicable|sa.app=No|cag.comment=Not applicable|"
        "dec.res_no=5|dec.res_date=01/09/2026|dec.role=Director|dec.id=01234567|dec.pro=Chartered accountant (in whole-time practice)|dec.pro_type=Associate|dec.pro_mem=123456|att.fs=accounts.pdf";
    for (const string& p : split(v, '|')) {
        size_t eq = p.find('=');
        if (!Form::get().find(p.substr(0, eq))) throw Fail("The sample uses an unknown field: " + p);
        f.set(p.substr(0, eq), p.substr(eq + 1));
    }
    for (auto& r : Form::get().rows) for (const Col& c : r->cols) if (r->zeroIfNone(c) && f.get(r->cellKey(c)).empty()) f.set(r->cellKey(c), "0");
    return f;
}

/// A value in every box
inline Filing full() {
    Filing f;
    int n = 1000;
    for (int pass = 0; pass < 3; pass++) for (auto& r : Form::get().rows) {
        if (starts(r->key, "old.")) continue;
        if (!r->ifKey.empty()) f.set(r->ifKey, r->ifValue);
        if (r->isTotal()) continue;
        for (const Col& c : r->cols) {
            string k = r->cellKey(c), s = std::to_string(n += 7);
            if (!f.get(k).empty()) continue;
            f.set(k, c.type == "pct" ? "12.5" : c.type == "num" ? s : c.number() ? s + ".25" : c.type == "date" ? dates::show(dates::addDays({ 2025, 1, 1 }, n % 700)) : c.type == "opt" ? r->options[(size_t)n % r->options.size()] : c.type == "yn" ? "Yes" : c.type == "yna" ? "Not applicable" : "Text " + s);
        }
    }
    f.set("fy.from", "01/04/2025"); f.set("fy.to", "31/03/2026"); f.set("fy.pfrom", "15/06/2024"); f.set("fy.pto", "31/03/2025");
    f.set("co.name", "SAMPLE WIDGETS & (EXAMPLES) PRIVATE LIMITED");
    f.set("co.address", "1 Example Road, First Floor, Block B, Behind the Example Library, Example City, Example State, India 110001");
    f.set("co.email", "averylongname.accounts.department@samplewidgets.example");
    f.srn = "AB1234567";
    return f;
}

inline const Table Accounts = {
    { "Sample Widgets Private Limited" }, { "Balance Sheet as at 31st March, 2026" }, { "", "Particulars", "Note No.", "As at 31 March 2026", "As at 31 March 2025" },
    { "I.", "EQUITY AND LIABILITIES" }, { "(1)", "Shareholder's Funds" }, { "(a)", "Share Capital", "2", "100000", "100000" }, { "(b)", "Reserves and Surplus", "3", "465321", "250110" },
    { "(2)", "Non-Current Liabilities" }, { "(a)", "Long-term borrowings", "4", "300000", "400000" }, { "(b)", "Provisions", "5", "0", "0" },
    { "(3)", "Current Liabilities" }, { "(a)", "Trade Payables" }, { "", "(A) total outstanding dues of micro enterprises and small enterprises", "6", "20000", "10000" },
    { "", "(B) total outstanding dues of creditors other than micro enterprises and small enterprises", "6", "80455", "60220" }, { "(b)", "Other Current Liabilities", "7", "15000", "12000" }, { "(c)", "Provisions", "8", "50000", "30000" },
    { "", "TOTAL", "", "1030776", "862330" },
    { "II.", "ASSETS" }, { "(1)", "Non-current assets" }, { "(a)", "Property, Plant and Equipment", "9", "410000", "450000" },
    { "(2)", "Current assets" }, { "(a)", "Inventories", "10", "120776", "90330" }, { "(b)", "Trade receivables", "11", "250000", "182000" }, { "(c)", "Cash and cash equivalents", "12", "250000", "140000" }, { "", "TOTAL", "", "1030776", "862330" }
};
/// The accounts as pages of a PDF, as a word processor would print them
inline vector<Page> printed(const Table& t) {
    vector<Page> pages(1);
    double y = 60, x[] = { 40, 70, 330, 460, 560 };
    for (auto& r : t) {
        for (size_t c = 0; c < r.size(); c++) {
            auto v = c > 2 ? num::parse(r[c]) : optional<Dec>();
            string s = v ? num::show(*v) + ".00" : r[c];
            double wide = c == 1 ? 250 : 400, line = 0;
            for (const string& part : wrapText(s, wide, 9, false)) { pages[0].ops.push_back({ Op::Text, c > 2 ? x[c] - textWidth(part, 9, false) : x[c], y + line, 0, 0, 9, 0, 0, part }); line += 11; }
        }
        y += r.size() > 1 && r[1].size() > 60 ? 34 : 18;
    }
    return pages;
}

