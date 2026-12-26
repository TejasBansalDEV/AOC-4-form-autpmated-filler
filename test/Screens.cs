using System;
using System.IO;
using System.Linq;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;

namespace Aoc4
{
    /// <summary>Opens every screen off to the side and saves a picture of each.</summary>
    static class Screens
    {
        static string folder;

        public static void Run(string to, Filing sample, string work, Action<object, object, string> isTrue)
        {
            folder = to;
            Directory.CreateDirectory(folder);
            var app = new Application { ShutdownMode = ShutdownMode.OnExplicitShutdown };
            App.Theme(app);
            var store = new Store(Path.Combine(work, "ui"));
            var shell = new Shell(store) { WindowStartupLocation = WindowStartupLocation.Manual, Left = -4000, Top = 0, ShowInTaskbar = false, ShowActivated = false };
            shell.Show();
            Snap(shell, "00-empty");
            store.Save(sample);
            var second = sample.NextYear();
            second.Set("co.name", "Another Example Private Limited", "");
            store.Save(second);
            shell.Home();
            Snap(shell, "01-home");
            FilingView v = shell.Open(store.All().First(f => f.Id == sample.Id));
            Snap(shell, "02-import");
            string file = Path.Combine(work, "ui.xlsx");
            XBook.Write(file, "BS", new double[] { 6, 60, 10, 18, 18 }, Tests.Accounts.ToList(), new System.Collections.Generic.List<int>());
            v.Pending = Extract.File(file);
            v.Go("import");
            Snap(shell, "03-found");
            isTrue(Shown(Find<ComboBox>(shell, "Goes to")), "Share capital", "the import list shows form line names");
            v.Pending = null;
            int n = 10;
            foreach (Section s in Form.Sections)
            {
                v.Go(s.Id);
                Snap(shell, n++ + "-" + s.Id);
            }
            v.Go("bs");
            Pump();
            TextBox cash = Find<TextBox>(shell, "Cash and cash equivalents (current year)");
            isTrue(cash.Text, "2,50,000", "amounts are shown with commas");
            cash.Text = "2,50,100";
            isTrue(v.Filing.Get("bs.cash.cy"), "250100", "typing changes the filing");
            isTrue(Check.Run(v.Filing).Any(i => i.Error && i.Text.Contains("does not balance")), true, "the change is checked");
            v.Go("check");
            Snap(shell, "30-check");
            cash.Text = "250000";
            v.UseTemplate(Tests.BlankForm(Path.Combine(work, "ui-blank.xlsx")));
            Snap(shell, "31-fill");
            var helper = new CopyHelper(shell, v.Filing, false) { ShowActivated = false };
            helper.Show();
            helper.Left = -4000;
            Snap(helper, "32-helper");
            var one = new IntPtr(1);
            var two = new IntPtr(2);
            isTrue(helper.MayType(one), false, "F8 does not type into a new window the first time");
            isTrue(helper.MayType(one), true, "F8 types after the window is confirmed");
            isTrue(helper.MayType(two), false, "F8 stops when another window comes to the front");
            shell.Look(true);
            Snap(shell, "40-dark-fill");
            isTrue(store.Dark, true, "the dark look is remembered");
            v = shell.Open(v.Filing);
            v.Go("bs");
            Snap(shell, "41-dark-bs");
            shell.Home();
            Snap(shell, "42-dark-home");
            shell.Look(false);
            isTrue(store.Dark, false, "the light look is remembered");
            shell.Width = 870;
            v = shell.Open(v.Filing);
            v.Go("capital");
            Snap(shell, "43-narrow");
            v.SetStatus("Ready");
            isTrue(store.All().First(f => f.Id == v.Filing.Id).Status, "Ready", "the status arrows save the status");
            shell.Home();
            Snap(shell, "44-narrow-home");
            shell.Width = 1120;
            v = shell.Open(second);
            v.Go("check");
            Snap(shell, "33-check-many");
            shell.Close();
            app.Shutdown();
        }

        static void Pump() { Dispatcher.CurrentDispatcher.Invoke(DispatcherPriority.ApplicationIdle, new Action(() => { })); }

        static T Find<T>(DependencyObject at, string name) where T : FrameworkElement
        {
            for (int i = 0; i < VisualTreeHelper.GetChildrenCount(at); i++)
            {
                DependencyObject child = VisualTreeHelper.GetChild(at, i);
                var hit = child as T;
                if (hit != null && System.Windows.Automation.AutomationProperties.GetName(hit) == name) return hit;
                hit = Find<T>(child, name);
                if (hit != null) return hit;
            }
            return null;
        }

        static string Shown(DependencyObject at)
        {
            for (int i = 0; i < VisualTreeHelper.GetChildrenCount(at); i++)
            {
                DependencyObject child = VisualTreeHelper.GetChild(at, i);
                var t = child as TextBlock;
                string text = t != null ? t.Text : Shown(child);
                if (text.Length > 0) return text;
            }
            return "";
        }

        static void Snap(Window w, string name)
        {
            Pump();
            var body = (FrameworkElement)w.Content;
            var all = new RenderTargetBitmap((int)body.ActualWidth, (int)body.ActualHeight, 96, 96, PixelFormats.Pbgra32);
            var white = new DrawingVisual();
            using (DrawingContext d = white.RenderOpen()) d.DrawRectangle(Brushes.White, null, new Rect(0, 0, body.ActualWidth, body.ActualHeight));
            all.Render(white);
            all.Render(body);
            var png = new PngBitmapEncoder();
            png.Frames.Add(BitmapFrame.Create(all));
            using (var f = File.Create(Path.Combine(folder, name + ".png"))) png.Save(f);
        }
    }
}
