using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using UglyToad.PdfPig.Content;
using UglyToad.PdfPig.Core;
using UglyToad.PdfPig.Fonts.Standard14Fonts;
using UglyToad.PdfPig.Writer;

namespace Aoc4
{
    /// <summary>Makes an accounts PDF, once with real text and once as a picture like a scan.</summary>
    static class SamplePdf
    {
        static string Show(object v) { return v is decimal ? ((decimal)v == 0 ? "-" : Num.Show((decimal)v)) : (string)v; }

        public static byte[] Digital(object[][] rows)
        {
            var b = new PdfDocumentBuilder();
            var page = b.AddPage(PageSize.A4);
            var font = b.AddStandard14Font(Standard14Font.Helvetica);
            double[] left = { 30, 55 }, right = { 400, 480, 565 };
            double y = 800;
            foreach (object[] row in rows)
            {
                y -= 20;
                for (int c = 0; c < row.Length; c++)
                {
                    string text = row[c] == null ? "" : Show(row[c]);
                    if (text.Length == 0) continue;
                    decimal size = text.Length > 60 ? 7 : 8;
                    double width = c < 2 ? 0 : page.MeasureText(text, size, new PdfPoint(0, 0), font)[page.MeasureText(text, size, new PdfPoint(0, 0), font).Count - 1].GlyphRectangle.Right;
                    page.AddText(text, size, new PdfPoint(c < 2 ? left[c] : right[c - 2] - width, y), font);
                }
            }
            return b.Build();
        }

        public static byte[] Scan(object[][] rows, bool rough)
        {
            using (var image = new Bitmap(1654, 2339))
            using (var g = Graphics.FromImage(image))
            using (var jpg = new MemoryStream())
            {
                g.Clear(rough ? Color.FromArgb(244, 242, 236) : Color.White);
                if (rough) g.RotateTransform(0.4f);
                g.TextRenderingHint = System.Drawing.Text.TextRenderingHint.AntiAlias;
                float y = 120;
                var end = new StringFormat { Alignment = StringAlignment.Far };
                foreach (object[] row in rows)
                {
                    y += 62;
                    for (int c = 0; c < row.Length; c++)
                    {
                        string text = row[c] == null ? "" : Show(row[c]);
                        if (rough && c > 2 && row[c] is decimal && (decimal)row[c] != 0) text += ".00";
                        using (var f = new Font("Arial", text.Length > 60 ? 19 : 25, GraphicsUnit.Pixel))
                            if (c < 2) g.DrawString(text, f, Brushes.Black, c == 0 ? 70 : 130, y);
                            else g.DrawString(text, f, Brushes.Black, c == 2 ? 1130 : c == 3 ? 1370 : 1600, y, end);
                    }
                }
                if (rough)
                {
                    var random = new Random(7);
                    for (int i = 0; i < 25000; i++)
                    {
                        int tone = random.Next(120, 225);
                        image.SetPixel(random.Next(image.Width), random.Next(image.Height), Color.FromArgb(tone, tone, tone));
                    }
                }
                image.Save(jpg, ImageFormat.Jpeg);
                var b = new PdfDocumentBuilder();
                var page = b.AddPage(PageSize.A4);
                page.AddJpeg(jpg.ToArray(), new PdfRectangle(0, 0, page.PageSize.Width, page.PageSize.Height));
                return b.Build();
            }
        }
    }
}
