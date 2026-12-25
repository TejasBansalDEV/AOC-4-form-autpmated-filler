# AOC-4 Filler

A small Windows program that collects a company's figures, checks them against MCA's rules, and fills Form AOC-4.

**Download:** [dist/AOC4-Filler.exe](dist/AOC4-Filler.exe). It is one file with no installer. The same file runs on 32-bit and 64-bit Windows 10 and 11.

Windows may show "Windows protected your PC" the first time, because the file has no paid signing certificate. Choose **More info**, then **Run anyway**.

## Use

1. **Add company** and enter its details.
2. **Import figures** from Excel, CSV, PDF, a scanned PDF or TallyPrime, or type them in. Check where each figure goes, then choose **Use these figures**.
3. **Check** lists what is missing or wrong. Select a line to go to the field.
4. **Fill the form** has two ways:
   - **Website helper.** Click a field on the MCA website and press **F8**. The helper types the value and moves to the next. The first F8 in a window only asks you to confirm that window. F7 goes back.
   - **MCA Excel file.** For Excel files that the website gives you to fill offline. Look over the cells once. They are remembered for the next company.
5. Compare everything on the website, then sign, pay and submit it yourself.

For TallyPrime, open the company and turn on its HTTP server on port 9000 (F1 > Settings > Connectivity).

## What it does not do

- It never logs in, signs, pays or submits, and never asks for a password, OTP or DSC PIN.
- It does not fill the linked forms: Extract of Board's Report, Extract of Auditor's Report, AOC-1, AOC-2, AOC-4 CFS and CSR-2.
- It is not for companies that must file AOC-4 XBRL. It warns when that looks likely.
- It holds one auditor, five signatories and five product categories for each filing.

## Data

Everything stays on the computer, in `%LOCALAPPDATA%\AOC4-Filler`. Files are not encrypted. To run from a USB drive, make a folder named `AOC4-Data` beside the program. **Back up** saves all companies in one zip file.

Figures read from a scan have to be ticked as correct before the form counts as ready. A figure that could not be read is left empty.

## Build

`npm run build` makes the program and `npm test` also runs the tests, once as 32-bit and once as 64-bit. Both use the C# compiler that is part of Windows, so there is nothing to install apart from Node for the `npm` command. Without Node, run `build.ps1` or `build.ps1 -Test`.

The form is defined in `src/schema/aoc4.txt`, from the form notified for use from 14 July 2025 and MCA's instruction kit.

Never commit client files. `.gitignore` blocks them and a test checks for them.

PDF text is read with [PdfPig](https://github.com/UglyToad/PdfPig) 0.1.8, under the [Apache License 2.0](https://www.apache.org/licenses/LICENSE-2.0).
