using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Text.RegularExpressions;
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
                var store = new Store(Store.DefaultRoot());
                Theme(app, store.Dark);
                app.DispatcherUnhandledException += (s, e) => { Ui.Problem(e.Exception); e.Handled = true; };
                app.Run(new Shell(store));
            }
        }

        static readonly Dictionary<string, string> night = new Dictionary<string, string>
        {
            { "Ink", "#F2EFF8" }, { "Muted", "#ABA4BF" }, { "Hair", "#383249" }, { "Edge", "#554D6B" }, { "Side", "#17131F" }, { "Paper", "#231E2F" }, { "Field", "#2B2539" }, { "Hover", "#342D45" },
            { "Bar", "#4C3045" }, { "BarHover", "#65425C" }, { "Accent", "#56D3D0" }, { "AccentDark", "#8AE5E2" }, { "Tint", "#17403F" },
            { "Bad", "#FF8D9C" }, { "BadTint", "#4B202B" }, { "Warn", "#FFD07A" }, { "WarnTint", "#463617" }
        };

        public static bool Dark { get; private set; }

        public static void Theme(Application app, bool dark = false)
        {
            string xaml = Res.Text("theme.xaml");
            if (dark) xaml = Regex.Replace(xaml, "x:Key=\"(\\w+)\" Color=\"[^\"]+\"", m => night.ContainsKey(m.Groups[1].Value) ? "x:Key=\"" + m.Groups[1].Value + "\" Color=\"" + night[m.Groups[1].Value] + "\"" : m.Value);
            app.Resources = (ResourceDictionary)XamlReader.Parse(xaml);
            Dark = dark;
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

        public static TextBlock Icon(string glyph, double size, Brush brush)
        {
            return new TextBlock { Text = glyph, FontFamily = new FontFamily("Segoe MDL2 Assets"), FontSize = size, Foreground = brush, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center };
        }

        static readonly string[] Paints = { "#D9480F", "#1C7ED6", "#8E44AD", "#00857F", "#B7791F", "#D6336C", "#2F8F46", "#4C5FC7" };

        /// <summary>A rounded, coloured square with an icon or letters in it.</summary>
        public static Border Chip(UIElement inside, int paint, double size)
        {
            return new Border { Width = size, Height = size, CornerRadius = new CornerRadius(size * 0.28), Background = (Brush)new BrushConverter().ConvertFromString(Paints[paint % Paints.Length]), Child = inside, VerticalAlignment = VerticalAlignment.Center };
        }

        public static Border Chip(string glyph, int paint, double size) { return Chip(Icon(glyph, size * 0.52, Brushes.White), paint, size); }

        public static Border Initials(string name, double size)
        {
            string letters = string.Concat(name.Split(' ').Where(w => w.Length > 0 && char.IsLetterOrDigit(w[0])).Take(2).Select(w => char.ToUpperInvariant(w[0])));
            var t = new TextBlock { Text = letters, FontSize = size * 0.38, FontWeight = FontWeights.Bold, Foreground = Brushes.White, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center };
            return Chip(t, name.Sum(c => (int)c), size);
        }

        public static Border Pill(string text, string ink, string back)
        {
            var t = Text(text, 12, ink, true);
            t.TextWrapping = TextWrapping.NoWrap;
            return new Border { Background = Brush(back), CornerRadius = new CornerRadius(9), Padding = new Thickness(8, 2, 8, 2), Child = t, HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Center };
        }

        public static Border Banner(string text, string ink, string back)
        {
            return new Border { Background = Brush(back), CornerRadius = new CornerRadius(10), Padding = new Thickness(14, 10, 14, 10), Child = Text(text, 13, ink) };
        }

        public static FrameworkElement Bar(int done, int all)
        {
            var g = new Grid { Height = 6 };
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(done, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(all - done, GridUnitType.Star) });
            var back = new Border { Background = Brush("Hair"), CornerRadius = new CornerRadius(3) };
            Grid.SetColumnSpan(back, 2);
            g.Children.Add(back);
            g.Children.Add(new Border { Background = Brush("Action"), CornerRadius = new CornerRadius(3) });
            return g;
        }

        public static Button Tile(string glyph, int paint, string title, string about, Action click)
        {
            var p = new StackPanel();
            var chip = Chip(glyph, paint, 44);
            chip.HorizontalAlignment = HorizontalAlignment.Left;
            p.Children.Add(chip);
            p.Children.Add(Text(title, 15, "Ink", true).At(0, 12, 0, 2));
            p.Children.Add(Text(about, 12, "Muted"));
            var b = Button("", click, "Card");
            b.Content = p;
            b.VerticalContentAlignment = VerticalAlignment.Top;
            return b.Named(title);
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
            FontFamily = new FontFamily("Segoe UI");
            FontSize = 13;
            UseLayoutRounding = true;
            TextOptions.SetTextFormattingMode(this, TextFormattingMode.Display);
            Closing += (s, e) => { if (open != null) open.Save(); };
            Home();
        }

        void Frame(UIElement view, string where)
        {
            Background = Ui.Brush("Side");
            Foreground = Ui.Brush("Ink");
            var bar = new DockPanel { Margin = new Thickness(10, 7, 10, 7) };
            var look = Ui.Button("", () => Look(!App.Dark), "OnBar");
            look.Content = Ui.Line(Ui.Icon(App.Dark ? "\uE706" : "\uE708", 14, Brushes.White), OnBar(App.Dark ? "Light" : "Dark", false));
            DockPanel.SetDock(look, Dock.Right);
            bar.Children.Add(look.Named(App.Dark ? "Light mode" : "Dark mode"));
            var home = Ui.Button("", Home, "OnBar");
            home.Content = Ui.Line(Ui.Icon("\uF0E2", 16, Brushes.White), OnBar("AOC-4 Filler", true));
            DockPanel.SetDock(home, Dock.Left);
            bar.Children.Add(home.Named("All companies"));
            TextBlock place = OnBar(where, false);
            place.TextTrimming = TextTrimming.CharacterEllipsis;
            bar.Children.Add(place.At(8, 0, 8, 0));
            crumb = place;
            var all = new DockPanel { Background = Ui.Brush("Side") };
            var top = new Border { Background = Ui.Brush("Bar"), Child = bar };
            DockPanel.SetDock(top, Dock.Top);
            all.Children.Add(top);
            all.Children.Add(view);
            Content = all;
        }

        static TextBlock OnBar(string text, bool bold)
        {
            return new TextBlock { Text = text, FontSize = bold ? 15 : 13, FontWeight = bold ? FontWeights.Bold : FontWeights.Normal, Foreground = Brushes.White, VerticalAlignment = VerticalAlignment.Center };
        }

        TextBlock crumb;

        public void Heading(string company)
        {
            Title = company + " - AOC-4 Filler";
            if (crumb != null) crumb.Text = "/   " + company;
        }

        /// <summary>Changes between light and dark, and stays on the same page.</summary>
        public void Look(bool dark)
        {
            Store.Dark = dark;
            App.Theme(Application.Current, dark);
            if (open == null) { Home(); return; }
            FilingView old = open;
            old.Save();
            Open(old.Filing).TakeOver(old);
        }

        public void Home()
        {
            if (open != null) open.Save();
            open = null;
            Title = "AOC-4 Filler";
            Frame(new HomeView(this), "");
        }

        /// <summary>Goes home without saving the open filing again, because it was removed.</summary>
        public void Removed() { open = null; Home(); }

        public FilingView Open(Filing f)
        {
            if (open != null && open.Filing != f) open.Save();
            open = new FilingView(this, f);
            Frame(open, "");
            Heading(f.Company);
            return open;
        }
    }

    public class HomeView : DockPanel
    {
        readonly Shell shell;
        readonly List<Filing> all;
        readonly Dictionary<string, int> errors = new Dictionary<string, int>(), ready = new Dictionary<string, int>();
        readonly Grid board = new Grid();
        readonly TextBox search = new TextBox { Width = 240, VerticalAlignment = VerticalAlignment.Center };

        public HomeView(Shell shell)
        {
            this.shell = shell;
            all = shell.Store.All();
            foreach (Filing f in all)
            {
                var bad = Check.Run(f).Where(i => i.Error).ToList();
                errors[f.Id] = f.Status == "Filed" ? 0 : bad.Count;
                ready[f.Id] = f.Status == "Filed" ? Form.Sections.Count : Form.Sections.Count(s => bad.All(i => i.Section != s));
            }
            var page = new StackPanel { MaxWidth = 1280, Margin = new Thickness(24, 20, 24, 24) };
            if (shell.Store.Unreadable.Count > 0)
                page.Children.Add(Ui.Banner("These saved files are damaged and were left alone: " + string.Join(", ", shell.Store.Unreadable), "Bad", "BadTint").At(0, 0, 0, 14));
            if (all.Count == 0) Welcome(page);
            else
            {
                var top = new DockPanel();
                var add = Ui.Button("Add company", Add, "Primary");
                DockPanel.SetDock(add, Dock.Right);
                top.Children.Add(add);
                var find = Ui.Line(Ui.Icon("\uE721", 14, Ui.Brush("Muted")), search.Named("Find a company"));
                DockPanel.SetDock(find, Dock.Right);
                top.Children.Add(find.At(0, 0, 8, 0));
                top.Children.Add(Ui.Text("Companies", 24, "Ink", true));
                page.Children.Add(top.At(0, 0, 0, 16));
                search.TextChanged += (s, e) => Show();
                page.Children.Add(board);
                Show();
            }
            var foot = Ui.Line(Ui.Button("Back up", Backup, "Plain"), Ui.Button("Restore a backup", Restore, "Plain"));
            page.Children.Add(foot.At(-8, 20, 0, 0));
            Children.Add(new ScrollViewer { Content = page, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Focusable = false });
        }

        void Welcome(Panel page)
        {
            page.MaxWidth = 860;
            page.Children.Add(Ui.Text("Fill AOC-4 without the retyping", 28, "Ink", true).At(0, 36, 0, 6));
            page.Children.Add(Ui.Text("Bring in a company's accounts, fix what gets flagged, then let F8 type it into the MCA website.", 14, "Muted").At(0, 0, 0, 22));
            page.Children.Add(Ui.Line(Ui.Button("Add your first company", Add, "Primary")));
            var steps = new System.Windows.Controls.Primitives.UniformGrid { Columns = 3, Margin = new Thickness(-6, 26, -6, 0) };
            string[][] all3 = { new[] { "\uE896", "1. Import", "Excel, PDF, a scan or TallyPrime" }, new[] { "\uE73E", "2. Check", "Wrong totals and empty boxes are flagged" }, new[] { "\uE765", "3. Fill", "Press F8 on the website, box by box" } };
            for (int i = 0; i < 3; i++)
            {
                var p = new StackPanel();
                var chip = Ui.Chip(all3[i][0], new[] { 0, 6, 3 }[i], 44);
                chip.HorizontalAlignment = HorizontalAlignment.Left;
                p.Children.Add(chip);
                p.Children.Add(Ui.Text(all3[i][1], 15, "Ink", true).At(0, 12, 0, 2));
                p.Children.Add(Ui.Text(all3[i][2], 13, "Muted"));
                steps.Children.Add(new Border { Background = Ui.Brush("Paper"), CornerRadius = new CornerRadius(12), Padding = new Thickness(18), Margin = new Thickness(6), Child = p });
            }
            page.Children.Add(steps);
        }

        void Show()
        {
            board.Children.Clear();
            board.ColumnDefinitions.Clear();
            string q = search.Text.Trim();
            var hits = all.Where(x => (x.Company + " " + x.Get("co.cin") + " " + x.Year + " " + x.Status + " " + x.Srn).IndexOf(q, StringComparison.CurrentCultureIgnoreCase) >= 0).ToList();
            int column = 0;
            foreach (string status in Filing.Statuses)
            {
                board.ColumnDefinitions.Add(new ColumnDefinition());
                var here = hits.Where(f => f.Status == status).ToList();
                var p = new StackPanel();
                p.Children.Add(Ui.Line(Ui.Text(status, 14, "Ink", true), Ui.Text(here.Count.ToString(), 13, "Muted")).At(4, 0, 0, 8));
                foreach (Filing f in here) p.Children.Add(Card(f));
                if (here.Count == 0) p.Children.Add(Ui.Text(q.Length > 0 ? "No match" : "Nothing here yet", 12, "Muted").At(4, 6, 0, 0));
                p.Margin = new Thickness(column == 0 ? 0 : 7, 0, column == 3 ? 0 : 7, 0);
                Grid.SetColumn(p, column++);
                board.Children.Add(p);
            }
        }

        Button Card(Filing f)
        {
            int bad = errors[f.Id];
            var p = new StackPanel();
            var top = new DockPanel();
            top.Children.Add(Ui.Initials(f.Company, 36).At(0, 0, 10, 0));
            var name = Ui.Text(f.Company, 14, "Ink", true);
            name.MaxHeight = 40;
            name.TextTrimming = TextTrimming.CharacterEllipsis;
            top.Children.Add(name);
            p.Children.Add(top);
            p.Children.Add(Ui.Text(f.Year, 12, "Muted").At(0, 10, 0, 0));
            p.Children.Add(Ui.Text(f.Srn.Length > 0 ? "SRN " + f.Srn : f.Get("co.cin").Length > 0 ? f.Get("co.cin") : "No CIN yet", 12, "Muted").At(0, 1, 0, 10));
            p.Children.Add(Ui.Bar(ready[f.Id], Form.Sections.Count).At(0, 0, 0, 10));
            p.Children.Add(bad > 0 ? Ui.Pill(bad + " to fix", "Bad", "BadTint") : Ui.Pill(f.Status == "Filed" ? "Done" : "No errors", "Accent", "Tint"));
            var b = Ui.Button("", () => shell.Open(f), "Card");
            b.Content = p;
            b.ToolTip = f.Company;
            return b.Named(f.Company + ", " + f.Year).At(0, 0, 0, 10);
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
