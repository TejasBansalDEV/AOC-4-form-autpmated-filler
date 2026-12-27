using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Threading;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using UglyToad.PdfPig;
using Windows.Data.Pdf;
using Windows.Foundation;
using Windows.Graphics.Imaging;
using Windows.Media.Ocr;
using Windows.Storage;
using Windows.Storage.Streams;
using BitmapFrame = System.Windows.Media.Imaging.BitmapFrame;

namespace Aoc4
{
    public class Word
    {
        public string Text;
        public double Left, Right, Mid, Height;
    }

    public static class PdfSource
    {
        public static FoundSet Read(string path)
        {
            var lines = new List<Line>();
            var blank = new List<int>();
            using (var doc = UglyToad.PdfPig.PdfDocument.Open(path))
                foreach (var page in doc.GetPages())
                {
                    var words = page.GetWords().Select(w => new Word { Text = w.Text, Left = w.BoundingBox.Left, Right = w.BoundingBox.Right, Mid = -(w.BoundingBox.Top + w.BoundingBox.Bottom) / 2, Height = Math.Max(4, w.BoundingBox.Height) }).ToList();
                    if (words.Count(w => w.Text.Any(char.IsLetterOrDigit)) < 8) { blank.Add(page.Number); continue; }
                    lines.AddRange(Lines(words, "Page " + page.Number));
                }
            FoundSet set = Extract.FromLines(lines, Path.GetFileName(path), false);
            if (blank.Count > 0) Merge(set, Scan(path, blank));
            return set;
        }

        static void Merge(FoundSet set, FoundSet scan)
        {
            foreach (Found f in scan.Rows)
            {
                if (f.Target.Length > 0 && set.Rows.Any(r => r.Target == f.Target)) { f.Hint = "Already found above"; f.Target = ""; }
                set.Rows.Add(f);
            }
            if (set.Unit == 1) set.Unit = scan.Unit;
            set.Notes.AddRange(scan.Notes.Except(set.Notes));
        }

        static FoundSet Scan(string path, List<int> pages)
        {
            if (Environment.OSVersion.Version.Major < 6 || (Environment.OSVersion.Version.Major == 6 && Environment.OSVersion.Version.Minor < 2)) return NoOcr();
            try { return ScanPages(path, pages); }
            catch (TypeLoadException) { return NoOcr(); }
            catch (FileNotFoundException e) { if (e.FileName != null && e.FileName.StartsWith("Windows")) return NoOcr(); throw; }
        }

        static FoundSet NoOcr()
        {
            var set = new FoundSet();
            set.Notes.Add("Some pages are scans, and this version of Windows cannot read them. Type those figures in, or use Windows 10 or 11.");
            return set;
        }

        [MethodImpl(MethodImplOptions.NoInlining)]
        static FoundSet ScanPages(string path, List<int> pages)
        {
            OcrEngine engine = OcrEngine.TryCreateFromUserProfileLanguages();
            if (engine == null)
            {
                var en = OcrEngine.AvailableRecognizerLanguages.FirstOrDefault(l => l.LanguageTag.StartsWith("en"));
                if (en != null) engine = OcrEngine.TryCreateFromLanguage(en);
            }
            if (engine == null) return NoOcr();
            var lines = new List<Line>();
            var file = Wait(StorageFile.GetFileFromPathAsync(Path.GetFullPath(path)));
            var doc = Wait(Windows.Data.Pdf.PdfDocument.LoadFromFileAsync(file));
            foreach (int number in pages)
                using (PdfPage page = doc.GetPage((uint)number - 1))
                using (var stream = new InMemoryRandomAccessStream())
                {
                    double scale = Math.Min(2400 / page.Size.Width, OcrEngine.MaxImageDimension / Math.Max(page.Size.Width, page.Size.Height));
                    var render = page.RenderToStreamAsync(stream, new PdfPageRenderOptions { DestinationWidth = (uint)(page.Size.Width * scale) });
                    while (render.Status == AsyncStatus.Started) Thread.Sleep(5);
                    render.GetResults();
                    using (var clean = WithoutCommas(stream))
                    {
                    var decoder = Wait(Windows.Graphics.Imaging.BitmapDecoder.CreateAsync(clean));
                    using (var bitmap = Wait(decoder.GetSoftwareBitmapAsync(BitmapPixelFormat.Bgra8, BitmapAlphaMode.Premultiplied)))
                    {
                        var words = new List<Word>();
                        foreach (var l in Wait(engine.RecognizeAsync(bitmap)).Lines)
                            foreach (var w in l.Words)
                                words.Add(new Word { Text = Digits(w.Text), Left = w.BoundingRect.Left, Right = w.BoundingRect.Right, Mid = (w.BoundingRect.Top + w.BoundingRect.Bottom) / 2, Height = w.BoundingRect.Height });
                        lines.AddRange(DropUnsure(Lines(words, "Page " + number)));
                    }
                    }
                }
            return Extract.FromLines(lines, Path.GetFileName(path), true);
        }

        [MethodImpl(MethodImplOptions.NoInlining)]
        static InMemoryRandomAccessStream WithoutCommas(InMemoryRandomAccessStream page)
        {
            var bytes = new byte[(int)page.Size];
            using (var reader = new DataReader(page.GetInputStreamAt(0)))
            {
                var load = reader.LoadAsync((uint)bytes.Length);
                while (load.Status == AsyncStatus.Started) Thread.Sleep(5);
                load.GetResults();
                reader.ReadBytes(bytes);
            }
            BitmapSource source = new FormatConvertedBitmap(BitmapFrame.Create(new MemoryStream(bytes), BitmapCreateOptions.None, BitmapCacheOption.OnLoad), PixelFormats.Gray8, null, 0);
            int width = source.PixelWidth, height = source.PixelHeight;
            var gray = new byte[width * height];
            source.CopyPixels(gray, width, 0);
            Commas.Erase(gray, width, height);
            var encoder = new BmpBitmapEncoder();
            encoder.Frames.Add(BitmapFrame.Create(BitmapSource.Create(width, height, 96, 96, PixelFormats.Gray8, null, gray, width)));
            var result = new InMemoryRandomAccessStream();
            using (var bmp = new MemoryStream())
            using (var writer = new DataWriter(result.GetOutputStreamAt(0)))
            {
                encoder.Save(bmp);
                writer.WriteBytes(bmp.ToArray());
                var store = writer.StoreAsync();
                while (store.Status == AsyncStatus.Started) Thread.Sleep(5);
                store.GetResults();
                writer.DetachStream();
            }
            return result;
        }

        /// <summary>
        /// When the page prints paise, a figure without them has probably lost its decimal point and would be 100 times too big.
        /// Such figures are left out, so the person types them in.
        /// </summary>
        public static List<Line> DropUnsure(List<Line> lines)
        {
            var long3 = lines.SelectMany(l => l.Toks).Where(t => t.Number.HasValue && t.Text.Count(char.IsDigit) >= 3 && !(t.Number > 1990 && t.Number < 2100)).ToList();
            var paise = long3.Where(t => System.Text.RegularExpressions.Regex.IsMatch(t.Text, @"\.\d\d\)?$")).ToList();
            if (paise.Count * 2 <= long3.Count) return lines;
            foreach (Tok t in long3.Except(paise)) { t.Number = null; t.Text = "?"; }
            return lines;
        }

        /// <summary>Zeros are often read as the letter o.</summary>
        static string Digits(string s)
        {
            return System.Text.RegularExpressions.Regex.IsMatch(s, @"^[\(\-]?[\doO,.]*(\d|[oO]{2})[\doO,.]*\)?$") ? s.Replace('o', '0').Replace('O', '0') : s;
        }

        static T Wait<T>(IAsyncOperation<T> op)
        {
            while (op.Status == AsyncStatus.Started) Thread.Sleep(5);
            return op.GetResults();
        }

        /// <summary>Groups words into lines by height on the page, then joins words that sit close together.</summary>
        public static List<Line> Lines(List<Word> words, string where)
        {
            var result = new List<Line>();
            var rows = new List<List<Word>>();
            foreach (Word w in words.Where(w => w.Text.Trim().Length > 0).OrderBy(w => w.Mid))
            {
                List<Word> row = rows.LastOrDefault();
                if (row != null && Math.Abs(row.Average(r => r.Mid) - w.Mid) < Math.Max(row.Max(r => r.Height), w.Height) * 0.6) row.Add(w);
                else rows.Add(new List<Word> { w });
            }
            foreach (var row in rows)
            {
                var line = new Line { Where = where };
                Tok last = null;
                double height = row.Average(w => w.Height);
                foreach (Word w in row.OrderBy(w => w.Left))
                {
                    double gap = last == null ? 0 : w.Left - last.X;
                    string joined = last == null ? "" : last.Text + (gap > height * 0.12 ? " " : "") + w.Text;
                    bool numeric = Num.Parse(w.Text).HasValue || Regex(w.Text);
                    bool lastNumeric = last != null && (last.Number.HasValue || Regex(last.Text));
                    bool join = last != null && (gap < height * 0.9 && !(numeric && !lastNumeric) && !(lastNumeric && !numeric) || (numeric && lastNumeric && gap < height * 0.45));
                    if (join && numeric && lastNumeric)
                    {
                        string tight = joined.Replace(" ", "");
                        if (!Num.Parse(tight).HasValue && !Regex(tight)) join = false; else joined = tight;
                    }
                    if (!join) { last = new Tok { Text = w.Text, Left = w.Left, X = w.Right }; line.Toks.Add(last); }
                    else { last.Text = joined; last.X = w.Right; }
                    last.Number = Num.Parse(last.Text);
                }
                result.Add(line);
            }
            return result;
        }

        static bool Regex(string s) { return System.Text.RegularExpressions.Regex.IsMatch(s, @"^[\(\-]?[\d,.]*[\d,.\)]$"); }
    }
}
