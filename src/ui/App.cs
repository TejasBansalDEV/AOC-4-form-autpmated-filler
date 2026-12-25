using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Threading;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Markup;
using System.Windows.Media;

[assembly: AssemblyTitle("AOC-4 Filler")]
[assembly: AssemblyProduct("AOC-4 Filler")]
[assembly: AssemblyVersion("1.0.0.0")]

namespace Aoc4
{
    public static class App
    {
        static readonly Dictionary<string, Assembly> loaded = new Dictionary<string, Assembly>();

        /// <summary>The PDF library is packed inside the program, so it ships as one file.</summary>
        public static Assembly Unpack(object sender, ResolveEventArgs e)
        {
            string name = new AssemblyName(e.Name).Name + ".dll.gz";
            lock (loaded)
            {
                Assembly a;
                if (loaded.TryGetValue(name, out a)) return a;
                using (Stream s = Res.Open(name))
                {
                    if (s == null) return null;
                    using (var zip = new GZipStream(s, CompressionMode.Decompress))
                    using (var m = new MemoryStream()) { zip.CopyTo(m); return loaded[name] = Assembly.Load(m.ToArray()); }
                }
            }
        }

        [STAThread]
        public static void Main()
        {
            AppDomain.CurrentDomain.AssemblyResolve += Unpack;
            bool first;
            using (var only = new Mutex(true, "Local\\AOC4-Filler", out first))
            {
                if (!first) { MessageBox.Show("AOC-4 Filler is already open.", "AOC-4 Filler"); return; }
                var app = new Application();
                Theme(app);
                app.DispatcherUnhandledException += (s, e) => { Ui.Problem(e.Exception); e.Handled = true; };
                app.Run(new Shell(new Store(Store.DefaultRoot())));
            }
        }

        public static void Theme(Application app)
        {
            app.Resources = (ResourceDictionary)XamlReader.Parse(Res.Text("theme.xaml"));
        }
    }

    public static class Ui
    {
        public static Brush Brush(string key) { return (Brush)Application.Current.Resources[key]; }

        public static TextBlock Text(string text, double size = 13, string brush = "Ink", bool bold = false)
        {
            return new TextBlock { Text = text, FontSize = size, Foreground = Brush(brush), FontWeight = bold ? FontWeights.SemiBold : FontWeights.Normal, TextWrapping = TextWrapping.Wrap, VerticalAlignment = VerticalAlignment.Center };
        }

        public static Button Button(string text, Action click, string style = null)
        {
            var b = new Button { Content = text };
            if (style != null) b.Style = (Style)Application.Current.Resources[style];
            b.Click += (s, e) => click();
            return b;
        }

        public static T At<T>(this T e, double left, double top, double right, double bottom) where T : FrameworkElement
        {
            e.Margin = new Thickness(left, top, right, bottom);
            return e;
        }

        public static StackPanel Line(params UIElement[] items)
        {
            var p = new StackPanel { Orientation = Orientation.Horizontal };
            foreach (UIElement i in items)
            {
                var f = i as FrameworkElement;
                if (f != null && f.Margin == new Thickness(0)) f.Margin = new Thickness(0, 0, 8, 0);
                p.Children.Add(i);
            }
            return p;
        }

        public static T Named<T>(this T e, string name) where T : DependencyObject { AutomationProperties.SetName(e, name); return e; }

        public static void Problem(Exception e)
        {
            var many = e as AggregateException;
            if (many != null) e = many.Flatten().InnerExceptions[0];
            MessageBox.Show(e.Message, "AOC-4 Filler", MessageBoxButton.OK, MessageBoxImage.Warning);
        }

        public static bool Ask(string question)
        {
            return MessageBox.Show(question, "AOC-4 Filler", MessageBoxButton.OKCancel, MessageBoxImage.Question) == MessageBoxResult.OK;
        }

        public static void Copy(string text)
        {
            for (int i = 0; ; i++)
            {
                try { Clipboard.SetDataObject(text, true); return; }
                catch (System.Runtime.InteropServices.COMException) { if (i == 5) throw; Thread.Sleep(60); }
            }
        }
    }

    public class Shell : Window
    {
        public readonly Store Store;
        FilingView open;

        public Shell(Store store)
        {
            Store = store;
            Title = "AOC-4 Filler";
            Width = 1120;
            Height = 740;
            MinWidth = 860;
            MinHeight = 520;
            WindowStartupLocation = WindowStartupLocation.CenterScreen;
            Background = Brushes.White;
            FontFamily = new FontFamily("Segoe UI");
            FontSize = 13;
            Foreground = Ui.Brush("Ink");
            UseLayoutRounding = true;
            TextOptions.SetTextFormattingMode(this, TextFormattingMode.Display);
            Closing += (s, e) => { if (open != null) open.Save(); };
            Home();
        }

        public void Home()
        {
            if (open != null) open.Save();
            open = null;
            Title = "AOC-4 Filler";
            Content = new HomeView(this);
        }

        /// <summary>Goes home without saving the open filing again, because it was removed.</summary>
        public void Removed() { open = null; Home(); }

        public FilingView Open(Filing f)
        {
            if (open != null && open.Filing != f) open.Save();
            open = new FilingView(this, f);
            Title = f.Company + " - AOC-4 Filler";
            Content = open;
            return open;
        }
    }

    public class HomeView : DockPanel
    {
        readonly Shell shell;
        readonly List<Filing> all;
        readonly StackPanel list = new StackPanel();
        readonly TextBox search = new TextBox { Width = 260 };

        public HomeView(Shell shell)
        {
            this.shell = shell;
            all = shell.Store.All();
            var page = new StackPanel { MaxWidth = 960, Margin = new Thickness(32, 28, 32, 28) };

            var top = new DockPanel();
            var add = Ui.Button("Add company", Add, "Primary");
            DockPanel.SetDock(add, Dock.Right);
            top.Children.Add(add);
            top.Children.Add(Ui.Text("Companies", 22, "Ink", true));
            page.Children.Add(top);

            if (shell.Store.Unreadable.Count > 0)
                page.Children.Add(Ui.Text("These saved files are damaged and were left alone: " + string.Join(", ", shell.Store.Unreadable), 13, "Bad").At(0, 12, 0, 0));

            if (all.Count > 0)
            {
                var find = Ui.Line(Ui.Text("Find", 13, "Muted"), search.Named("Find a company"));
                page.Children.Add(find.At(0, 18, 0, 10));
                search.TextChanged += (s, e) => Show();
            }
            page.Children.Add(list);
            var foot = Ui.Line(Ui.Button("Back up", Backup, "Plain"), Ui.Button("Restore a backup", Restore, "Plain"));
            page.Children.Add(foot.At(-8, 24, 0, 0));
            Children.Add(new ScrollViewer { Content = page, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Focusable = false });
            Show();
        }

        void Show()
        {
            list.Children.Clear();
            if (all.Count == 0)
            {
                list.Children.Add(Ui.Text("No companies yet. Add one, bring in its figures, check them, and fill the form.", 14, "Muted").At(0, 28, 0, 0));
                return;
            }
            string q = search.Text.Trim();
            foreach (Filing f in all.Where(x => (x.Company + " " + x.Get("co.cin") + " " + x.Year + " " + x.Status + " " + x.Srn).IndexOf(q, StringComparison.CurrentCultureIgnoreCase) >= 0))
            {
                Filing filing = f;
                var g = new Grid();
                foreach (double w in new double[] { 0, 110, 150, 150 }) g.ColumnDefinitions.Add(new ColumnDefinition { Width = w == 0 ? new GridLength(1, GridUnitType.Star) : new GridLength(w) });
                int errors = f.Status == "Filed" ? 0 : Check.Run(f).Count(i => i.Error);
                var name = new StackPanel();
                name.Children.Add(Ui.Text(f.Company, 14, "Ink", true));
                name.Children.Add(Ui.Text(f.Get("co.cin").Length > 0 ? f.Get("co.cin") : "No CIN yet", 12, "Muted"));
                UIElement[] cells =
                {
                    name, Ui.Text(f.Year),
                    Ui.Text(f.Status + (f.Srn.Length > 0 ? "\n" + f.Srn : ""), 13, f.Status == "Filed" ? "Accent" : "Ink"),
                    Ui.Text(f.Status == "Filed" ? "" : errors == 0 ? "No errors" : errors + (errors == 1 ? " thing to fix" : " things to fix"), 13, errors > 0 ? "Bad" : "Accent")
                };
                for (int i = 0; i < cells.Length; i++) { Grid.SetColumn(cells[i], i); g.Children.Add(cells[i]); }
                var b = new Button { Content = g, Style = (Style)Application.Current.Resources["Plain"], HorizontalContentAlignment = HorizontalAlignment.Stretch, Padding = new Thickness(10, 10, 10, 10) };
                b.Named(f.Company + ", " + f.Year);
                b.Click += (s, e) => shell.Open(filing);
                list.Children.Add(new Border { BorderBrush = Ui.Brush("Hair"), BorderThickness = new Thickness(0, 0, 0, 1), Child = b });
            }
            if (list.Children.Count == 0) list.Children.Add(Ui.Text("Nothing matches.", 13, "Muted"));
        }

        void Add()
        {
            var f = new Filing();
            DateTime now = DateTime.Today;
            int end = now.Month >= 4 ? now.Year : now.Year - 1;
            f.Set("fy.from", "01/04/" + (end - 1), "");
            f.Set("fy.to", "31/03/" + end, "");
            shell.Store.Save(f);
            shell.Open(f).Go("company");
        }

        void Backup()
        {
            var d = new Microsoft.Win32.SaveFileDialog { Filter = "Backup (*.zip)|*.zip", FileName = "AOC-4 backup " + DateTime.Today.ToString("yyyy-MM-dd") + ".zip" };
            if (d.ShowDialog(shell) != true) return;
            try { shell.Store.Backup(d.FileName); MessageBox.Show("Backup saved. It holds client data, so keep it somewhere safe.", "AOC-4 Filler"); }
            catch (Exception e) { Ui.Problem(e); }
        }

        void Restore()
        {
            var d = new Microsoft.Win32.OpenFileDialog { Filter = "Backup (*.zip)|*.zip" };
            if (d.ShowDialog(shell) != true) return;
            try { int n = shell.Store.Restore(d.FileName); MessageBox.Show(n + (n == 1 ? " filing was" : " filings were") + " restored. Newer work on this computer was kept.", "AOC-4 Filler"); shell.Home(); }
            catch (Exception e) { Ui.Problem(e); }
        }
    }
}
