# AOC-4 Filler

A small Windows program that takes a company's figures from the files you already have, checks them against MCA's rules, and fills Form AOC-4.

**Download:** [dist/AOC4-Filler.exe](dist/AOC4-Filler.exe). It is one file of about 2 MB with no installer. It opens in its own window: there is no browser page, no local server and no internet connection. It runs on Windows 10 and 11, 32-bit and 64-bit.

Windows may show "Windows protected your PC" the first time, because the file has no paid signing certificate. Choose **More info**, then **Run anyway**.

## Use

1. **Drop your files on the window.** Several at once are fine. Look over where each figure goes and choose **Use these figures**.
2. **Check** lists what is missing or wrong. Click a line to go to the box. Two buttons there fill what follows from other boxes and put 0 in empty amount boxes.
3. **Create the form** makes:
   - **Form AOC-4 as PDF**, in the layout of MCA's present form.
   - **The 8-page form of 2015**, with your figures on it.
   - **The MCA website, typed for you.** Click a field on the website and press **F8**. F7 goes back. The first F8 in a window only asks you to confirm that window.
   - **MCA's Excel file, filled.** You see every cell before anything is written.
   - **All values as an Excel file.**

MCA accepts AOC-4 only through its website. The PDFs are for checking and for your records, and MCA no longer accepts the form of 2015 for new filings. Compare everything on the website, then sign, pay and submit it yourself.

## What it reads

| From | How |
| --- | --- |
| TallyPrime | Open Trial Balance, or Balance Sheet and Profit & Loss. Press Alt+E, export as Excel, PDF, HTML, XML or JSON, and drop the file on the window. No server or port has to be switched on. |
| Accounts in Excel | .xlsx, .xlsm, .xls, .ods, .csv, with notes on other sheets |
| Accounts in PDF or Word | Balance sheet, profit and loss, notes, CIN, directors, auditor and dates |
| Scans and photos | PDF, JPG, PNG, TIFF and BMP, read with the text recognition of Windows 10 and 11 |
| A filed AOC-4 (PDF) | Starts the next year from it, or opens the same year |
| A copied table | Ctrl+C in Excel, then **Paste a copied table** |

Lakhs, thousands and crores are noticed and turned into rupees. When the document prints totals, they are compared with the figures. A trial balance does not contain the closing stock, so the program asks for it. Choices for ledgers are remembered for the next year.

Figures read from a scan have to be marked as compared before the form counts as complete. A figure that could not be read for certain is left empty.

If TallyPrime happens to be open with its own connection switched on, a button to read it directly appears. This is never needed.

## What it does not do

- It never logs in, signs, pays or submits, and never asks for a password, OTP or DSC PIN.
- It does not fill the linked forms: Extract of Board's Report, Extract of Auditor's Report, AOC-1, AOC-2, AOC-4 CFS and CSR-2.
- It is not for companies that must file AOC-4 XBRL. It warns when that looks likely.
- It holds one auditor, five signatories and five product categories for each filing.

## Data

Everything stays on the computer, in `%LOCALAPPDATA%\AOC4-Filler`. Files are not encrypted. Filings made with version 1 open as before. To run from a USB drive, make a folder named `AOC4-Data` beside the program. **Back up** saves all companies in one zip file.

## Build

The program is written in C++ with the Windows API and has no other parts to install. It is built on Linux:

```
sudo apt-get install g++ zlib1g-dev g++-mingw-w64-i686-posix libz-mingw-w64-dev
make            # dist/AOC4-Filler.exe
make test       # tests on Linux, with checks for memory errors
make wintest    # obj/tests.exe and obj/uitests.exe, to run on Windows
```

- `app/core` holds the form, the filing, the checks and small helpers.
- `app/read` reads files, `app/write` makes the PDFs and Excel files.
- `app/ui` is the window.
- `app/res/aoc4.txt` defines the form, from the form notified for use from 14 July 2025 and MCA's instruction kit. `v3.txt` is its layout on paper, `old.txt` the places on the form of 2015.
- `old` is version 1, written in C#. Nothing uses it any more.

Never commit client files. `.gitignore` blocks them and a test checks for them.
