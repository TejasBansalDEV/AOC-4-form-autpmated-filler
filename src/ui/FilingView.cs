using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Data;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Threading;

namespace Aoc4
{
    public class FilingView : DockPanel
    {
        readonly Shell shell;
        public readonly Filing Filing;
        readonly ScrollViewer body = new ScrollViewer { VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Focusable = false };
        readonly StackPanel nav = new StackPanel { Margin = new Thickness(8, 14, 8, 14) };
        readonly TextBlock company, year;
        readonly Dictionary<string, TextBlock> totals = new Dictionary<string, TextBlock>();
        readonly Dictionary<string, Control> inputs = new Dictionary<string, Control>();
        List<Issue> issues = new List<Issue>();
        string page = "";
        public FoundSet Pending;

        public FilingView(Shell shell, Filing f)
        {
            this.shell = shell;
            Filing = f;
            company = Ui.Text("", 14, "Ink", true);
            year = Ui.Text("", 12, "Muted");
            var side = new Border { Width = 236, Background = Ui.Brush("Side"), BorderBrush = Ui.Brush("Hair"), BorderThickness = new Thickness(0, 0, 1, 0), Child = new ScrollViewer { Content = nav, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Focusable = false } };
            SetDock(side, Dock.Left);
            Children.Add(side);
            Children.Add(body);
            Go("import");
        }

        public void Save() { shell.Store.Save(Filing); }

        public void Go(string id)
        {
            page = id;
            totals.Clear();
            inputs.Clear();
            Panel content = id == "import" ? ImportPage() : id == "check" ? CheckPage() : id == "fill" ? FillPage() : SectionPage(Form.Sections.First(s => s.Id == id));
            content.Margin = new Thickness(28, 24, 28, 32);
            body.Content = content;
            body.ScrollToTop();
            Refresh();
        }

        void Refresh()
        {
            issues = Check.Run(Filing);
            company.Text = Filing.Company;
            year.Text = Filing.Year + "  \u00b7  " + Filing.Status;
            shell.Title = Filing.Company + " - AOC-4 Filler";
            foreach (var t in totals) { decimal? v = Filing.Amount(t.Key); t.Value.Text = v.HasValue ? Num.Show(v.Value) : "0"; }
            foreach (var i in inputs)
            {
                bool bad = Filing.Get(i.Key).Length > 0 && issues.Any(x => x.Error && x.Key == i.Key);
                i.Value.BorderBrush = Ui.Brush(bad ? "Bad" : "Edge");
            }
            Navigation();
        }

        void Navigation()
        {
            nav.Children.Clear();
            nav.Children.Add(Ui.Button("\u2190 Companies", shell.Home, "Plain"));
            nav.Children.Add(company.At(9, 10, 8, 0));
            nav.Children.Add(year.At(9, 2, 8, 12));
            NavItem("import", "Import figures", 0);
            nav.Children.Add(Ui.Text("Form", 12, "Muted").At(9, 12, 0, 4));
            foreach (Section s in Form.Sections) NavItem(s.Id, s.Title, issues.Count(i => i.Error && i.Section == s));
            nav.Children.Add(Ui.Text("Finish", 12, "Muted").At(9, 12, 0, 4));
            NavItem("check", "Check", 0);
            NavItem("fill", "Fill the form", 0);
        }

        void NavItem(string id, string title, int errors)
        {
            var g = new DockPanel();
            if (errors > 0)
            {
                var n = Ui.Text(errors.ToString(), 12, "Bad");
                SetDock(n, Dock.Right);
                g.Children.Add(n);
            }
            g.Children.Add(Ui.Text(title, 13, "Ink", id == page));
            var b = Ui.Button("", () => { Save(); Go(id); }, "Plain");
            b.Content = g;
            b.HorizontalContentAlignment = HorizontalAlignment.Stretch;
            if (id == page) b.Background = Ui.Brush("Tint");
            nav.Children.Add(b.Named(errors > 0 ? title + ", " + errors + " to fix" : title));
        }

        // Form sections

        Panel SectionPage(Section s)
        {
            var p = new StackPanel { MaxWidth = 900 };
            p.Children.Add(Ui.Text(s.Title, 20, "Ink", true).At(0, 0, 0, 10));
            string columns = null;
            foreach (Item item in s.Items)
            {
                if (item.Note != null) { p.Children.Add(Ui.Text(item.Note, 13, "Muted").At(0, 0, 0, 8)); continue; }
                if (item.Heading != null) { p.Children.Add(Ui.Text(item.Heading, 14, "Ink", true).At(0, 18, 0, 6)); columns = null; continue; }
                Row r = item.Row;
                string sig = string.Join("|", r.Cols.Select(c => c.Label));
                if (r.Cols.Count > 1 && sig != columns) p.Children.Add(Line(r, true));
                columns = sig;
                p.Children.Add(Line(r, false));
            }
            return p;
        }

        FrameworkElement Line(Row r, bool header)
        {
            bool grid = r.Type == "grid", numbered = grid && r.Label.StartsWith("Entry ");
            var g = new Grid { Margin = new Thickness(0, 2, 0, 2) };
            Action<double, bool> col = (w, star) => g.ColumnDefinitions.Add(new ColumnDefinition { Width = star ? new GridLength(w, GridUnitType.Star) : new GridLength(w) });
            Action<UIElement, int> put = (e, i) => { Grid.SetColumn(e, i); g.Children.Add(e); };
            col(56, false);
            if (numbered) col(24, false); else if (grid) col(210, false); else col(r.Cols.Count == 1 ? 340 : 1, r.Cols.Count > 1);
            foreach (Col c in r.Cols) if (numbered) col(c.Type == "date" ? 0.8 : c.Label.StartsWith("Name") || c.Label == "Description" || c.Type == "text" && r.Cols.Count == 2 ? 1.5 : 1, true); else col(r.Cols.Count == 1 ? 1 : grid ? 1 : 170, r.Cols.Count == 1 || grid);
            col(64, false);
            if (header)
            {
                for (int i = 0; i < r.Cols.Count; i++) { var t = Ui.Text(r.Cols[i].Label, 12, "Muted"); if (!numbered) t.HorizontalAlignment = HorizontalAlignment.Right; put(t.At(4, 0, 8, 0), i + 2); }
                return g;
            }
            put(Ui.Text(r.No, 12, "Muted"), 0);
            put(Ui.Text(numbered ? r.Label.Substring(6) : r.Label, 13, "Ink", r.IsTotal).At(0, 0, 12, 0), 1);
            for (int i = 0; i < r.Cols.Count; i++)
            {
                string key = r.CellKey(r.Cols[i]);
                if (r.IsTotal)
                {
                    var t = Ui.Text("", 13, "Ink", true).At(3, 5, 10, 5);
                    t.HorizontalAlignment = HorizontalAlignment.Right;
                    totals[key] = t;
                    put(t, i + 2);
                }
                else put(Input(r, r.Cols[i], key), i + 2);
            }
            var mark = Mark(r);
            if (mark != null) put(mark, r.Cols.Count + 2);
            return r.IsTotal ? (FrameworkElement)new Border { BorderBrush = Ui.Brush("Hair"), BorderThickness = new Thickness(0, 1, 0, 1), Child = g } : g;
        }

        FrameworkElement Mark(Row r)
        {
            var scan = r.Cols.Select(r.CellKey).Where(k => Filing.Unconfirmed.Contains(k)).ToList();
            if (scan.Count > 0)
            {
                Button b = null;
                b = Ui.Button("Correct", () => { foreach (string k in scan) Filing.Unconfirmed.Remove(k); b.Visibility = Visibility.Collapsed; Save(); Refresh(); }, "Plain");
                b.Foreground = Ui.Brush("Warn");
                b.Padding = new Thickness(4, 3, 4, 3);
                b.ToolTip = "Read from a scan. Click when you have compared it with the document.";
                return b.Named("Mark " + r.FullLabel + " as correct");
            }
            var src = r.Cols.Select(c => { string s; return Filing.Sources.TryGetValue(r.CellKey(c), out s) ? s : null; }).Where(s => s != null).Distinct().ToList();
            if (src.Count == 0) return null;
            var t = Ui.Text("source", 12, "Muted");
            t.ToolTip = string.Join("\n", src);
            return t.At(6, 0, 0, 0);
        }

        Control Input(Row r, Col c, string key)
        {
            bool number = c.Type == "amt" || c.Type == "num" || c.Type == "pct" || c.Type == "dec";
            string[] options = c.Type == "yn" ? new[] { "Yes", "No" } : c.Type == "yna" ? new[] { "Yes", "No", "Not applicable" } : c.Type == "opt" ? r.Options : null;
            Control control;
            if (options != null)
            {
                var box = new ComboBox { MinWidth = 150, HorizontalAlignment = c.Type == "opt" ? HorizontalAlignment.Stretch : HorizontalAlignment.Left };
                box.Items.Add("");
                foreach (string o in options) box.Items.Add(o);
                box.SelectedItem = Filing.Get(key);
                box.SelectionChanged += (s, e) => { Filing.Set(key, (string)box.SelectedItem, ""); Save(); Refresh(); };
                control = box;
            }
            else
            {
                string value = Filing.Get(key);
                decimal? n = number ? Num.Parse(value) : null;
                var box = new TextBox { Text = n.HasValue ? Num.Show(n.Value) : value, TextAlignment = number && r.Cols.Count > 1 ? TextAlignment.Right : TextAlignment.Left };
                if (c.Type == "long") { box.AcceptsReturn = true; box.TextWrapping = TextWrapping.Wrap; box.MinHeight = 56; box.VerticalContentAlignment = VerticalAlignment.Top; }
                if ((number || c.Type == "date") && r.Cols.Count == 1) { box.Width = 190; box.HorizontalAlignment = HorizontalAlignment.Left; }
                if (c.Type == "date") box.ToolTip = "Day/month/year, for example 31/03/2026";
                bool changed = false;
                box.TextChanged += (s, e) =>
                {
                    changed = true;
                    decimal? v = number ? Num.Parse(box.Text) : null;
                    Filing.Set(key, v.HasValue ? Num.Raw(v.Value) : box.Text, "");
                    Filing.Unconfirmed.Remove(key);
                };
                box.LostKeyboardFocus += (s, e) =>
                {
                    if (!changed) return;
                    if (key == "co.cin" || key.EndsWith(".pan") || key == "sub.hold_cin") Filing.Set(key, box.Text.ToUpperInvariant(), "");
                    DateTime? d = c.Type == "date" ? Dates.Parse(box.Text) : null;
                    if (d.HasValue) Filing.Set(key, Dates.Show(d.Value), "");
                    decimal? v = number ? Num.Parse(Filing.Get(key)) : null;
                    string text = v.HasValue ? Num.Show(v.Value) : Filing.Get(key);
                    if (box.Text != text) box.Text = text;
                    changed = false;
                    Save();
                    Refresh();
                };
                box.GotKeyboardFocus += (s, e) => { if (number) box.SelectAll(); };
                if (c.Type != "long") box.PreviewKeyDown += (s, e) => { if (e.Key == Key.Enter) { box.MoveFocus(new TraversalRequest(FocusNavigationDirection.Next)); e.Handled = true; } };
                control = box;
            }
            inputs[key] = control;
            return control.At(3, 0, 5, 0).Named(Form.LabelOf(key));
        }

        // Import

        public class Choice { public string Key { get; set; } public string Label { get; set; } public override string ToString() { return Label; } }
        static readonly List<Choice> Choices = new[] { new Choice { Key = "", Label = "Skip" } }
            .Concat(Form.Rows.Where(r => r.IsYear || (r.Cols.Count == 1 && r.Type == "amt")).Select(r => new Choice { Key = r.Key, Label = r.FullLabel + (r.IsTotal ? " (compare only)" : "") })).ToList();

        static readonly string[] UnitNames = { "Rupees", "Hundreds", "Thousands", "Lakhs", "Millions", "Crores" };
        static readonly decimal[] UnitValues = { 1, 100, 1000, 100000, 1000000, 10000000 };

        Panel ImportPage()
        {
            var p = new StackPanel();
            p.Children.Add(Ui.Text("Import figures", 20, "Ink", true).At(0, 0, 0, 6));
            p.Children.Add(Ui.Text("Bring in the balance sheet and profit and loss. You check every match before anything is used.", 13, "Muted").At(0, 0, 0, 14));
            p.Children.Add(Ui.Line(Ui.Button("Excel, CSV or PDF file", PickFile, Pending == null ? "Primary" : null), Ui.Button("TallyPrime", AskTally), Ui.Button("Type it in", () => Go("company"))));
            if (Pending != null) Results(p, Pending);
            return p;
        }

        void PickFile()
        {
            var d = new Microsoft.Win32.OpenFileDialog { Filter = "Accounts (*.xlsx;*.xlsm;*.csv;*.pdf)|*.xlsx;*.xlsm;*.csv;*.pdf" };
            if (d.ShowDialog(shell) == true) Load(() => Extract.File(d.FileName), "Reading " + Path.GetFileName(d.FileName) + "\u2026");
        }

        async void Load(Func<FoundSet> work, string message)
        {
            var wait = new StackPanel();
            wait.Children.Add(Ui.Text(message, 16));
            wait.Margin = new Thickness(28);
            body.Content = wait;
            nav.IsEnabled = false;
            try
            {
                FoundSet set = await Task.Run(work);
                if (set.Rows.Count == 0) throw new InvalidDataException(set.Notes.Count > 0 ? string.Join(" ", set.Notes) : "No figures were found in this file.");
                if (set.Ledgers && set.Source != "TallyPrime")
                {
                    var known = shell.Store.Ledgers(Filing);
                    foreach (Found f in set.Rows) if (known.ContainsKey(f.Label)) { f.Target = known[f.Label]; f.Hint = "As you chose before"; }
                }
                Pending = set;
            }
            catch (Exception e) { Ui.Problem(e); }
            nav.IsEnabled = true;
            Go("import");
        }

        void AskTally()
        {
            DateTime? from = Dates.Parse(Filing.Get("fy.from")), to = Dates.Parse(Filing.Get("fy.to"));
            if (!from.HasValue || !to.HasValue) { Ui.Problem(new InvalidOperationException("Enter the financial year on the Company page first.")); return; }
            var address = new TextBox { Text = "http://localhost:9000", Width = 300 }.Named("Tally address");
            var name = new TextBox { Text = "", Width = 300 }.Named("Company name in Tally");
            var p = new StackPanel { Margin = new Thickness(20) };
            p.Children.Add(Ui.Text("Open the company in TallyPrime first. Leave the name empty to use the company that is open.", 13, "Muted").At(0, 0, 0, 12));
            p.Children.Add(Ui.Text("Company name in Tally"));
            p.Children.Add(name.At(0, 4, 0, 12));
            p.Children.Add(Ui.Text("Address"));
            p.Children.Add(address.At(0, 4, 0, 16));
            var w = new Window { Title = "TallyPrime", Owner = shell, Content = p, Width = 360, SizeToContent = SizeToContent.Height, ResizeMode = ResizeMode.NoResize, WindowStartupLocation = WindowStartupLocation.CenterOwner, FontFamily = shell.FontFamily, FontSize = 13, Background = Brushes.White };
            var ok = Ui.Button("Read balances", () => w.DialogResult = true, "Primary");
            ok.IsDefault = true;
            p.Children.Add(ok);
            if (w.ShowDialog() != true) return;
            string url = address.Text.Trim(), co = name.Text.Trim();
            var known = shell.Store.Ledgers(Filing);
            Load(() => Tally.Import(url, co, from.Value, to.Value, known), "Reading balances from TallyPrime\u2026");
        }

        void Results(Panel p, FoundSet set)
        {
            foreach (string n in set.Notes)
                p.Children.Add(new Border { Background = Ui.Brush("WarnTint"), CornerRadius = new CornerRadius(5), Padding = new Thickness(12, 8, 12, 8), Margin = new Thickness(0, 14, 0, 0), Child = Ui.Text(n, 13, "Warn") });
            var unit = new ComboBox { Width = 120 }.Named("Figures are in");
            foreach (string u in UnitNames) unit.Items.Add(u);
            unit.SelectedIndex = Math.Max(0, Array.IndexOf(UnitValues, set.Unit));
            unit.SelectionChanged += (s, e) => set.Unit = UnitValues[unit.SelectedIndex];
            p.Children.Add(Ui.Line(Ui.Text(set.Source, 14, "Ink", true), Ui.Text("Figures are in", 13, "Muted").At(12, 0, 8, 0), unit, Ui.Button("Use these figures", Use, "Primary")).At(0, 18, 0, 10));

            var tip = new Style(typeof(TextBlock));
            tip.Setters.Add(new Setter(TextBlock.TextTrimmingProperty, TextTrimming.CharacterEllipsis));
            tip.Setters.Add(new Setter(FrameworkElement.ToolTipProperty, new Binding("Label")));
            var grid = new DataGrid { ItemsSource = set.Rows, Tag = Choices, MaxHeight = Math.Max(300, shell.Height - 300) };
            grid.Columns.Add(new DataGridTextColumn { Header = "Found", Binding = new Binding("Label"), IsReadOnly = true, ElementStyle = tip, Width = new DataGridLength(2.6, DataGridLengthUnitType.Star) });
            var right = new Style(typeof(TextBlock));
            right.Setters.Add(new Setter(TextBlock.TextAlignmentProperty, TextAlignment.Right));
            grid.Columns.Add(new DataGridTextColumn { Header = "Current year", Binding = new Binding("Cy"), Width = 120, ElementStyle = right });
            grid.Columns.Add(new DataGridTextColumn { Header = "Previous year", Binding = new Binding("Py"), Width = 120, ElementStyle = right });
            grid.Columns.Add(new DataGridTemplateColumn { Header = "Goes to", CellTemplate = (DataTemplate)Application.Current.Resources["TargetPicker"], Width = new DataGridLength(2.4, DataGridLengthUnitType.Star) });
            grid.Columns.Add(new DataGridTextColumn { Header = set.Ledgers ? "Group" : "Where", Binding = new Binding("Where"), IsReadOnly = true, Width = new DataGridLength(0.8, DataGridLengthUnitType.Star) });
            grid.Columns.Add(new DataGridTextColumn { Header = "", Binding = new Binding("Hint"), IsReadOnly = true, Width = new DataGridLength(1.1, DataGridLengthUnitType.Star) });
            p.Children.Add(grid);
        }

        public void Use()
        {
            FoundSet set = Pending;
            var wrong = set.Rows.FirstOrDefault(r => r.Target.Length > 0 && ((r.Cy.Length > 0 && !Num.Parse(r.Cy).HasValue) || (r.Py.Length > 0 && !Num.Parse(r.Py).HasValue)));
            if (wrong != null) { Ui.Problem(new InvalidDataException("\"" + wrong.Label + "\" has something that is not a number.")); return; }
            int replaced = set.Rows.Where(r => r.Target.Length > 0).Select(r => Form.ByKey[r.Target]).Distinct().Where(r => !r.IsTotal).SelectMany(r => r.Cols.Select(r.CellKey)).Count(k => Filing.Get(k).Length > 0);
            if (replaced > 0 && !Ui.Ask("Up to " + replaced + " figures already in the form will be replaced.")) return;
            if (set.Ledgers)
            {
                var known = shell.Store.Ledgers(Filing);
                foreach (Found f in set.Rows) known[f.Label] = f.Target;
                shell.Store.SaveLedgers(Filing, known);
            }
            Extract.Apply(set, Filing);
            Pending = null;
            Save();
            Go("bs");
        }

        // Check

        Panel CheckPage()
        {
            var p = new StackPanel { MaxWidth = 900, HorizontalAlignment = HorizontalAlignment.Left };
            p.Children.Add(Ui.Text("Check", 20, "Ink", true).At(0, 0, 0, 6));
            issues = Check.Run(Filing);
            int errors = issues.Count(i => i.Error), notes = issues.Count - errors;
            p.Children.Add(Ui.Text(errors == 0 ? "Nothing has to be fixed." : errors + (errors == 1 ? " thing has" : " things have") + " to be fixed before the form is ready.", 14, errors == 0 ? "Accent" : "Bad").At(0, 0, 0, 10));
            int blanks = Blanks().Count;
            if (blanks > 0)
                p.Children.Add(Ui.Line(Ui.Button("Put 0 in " + blanks + " empty amount boxes", Zeroes)).At(0, 0, 0, 8));
            foreach (bool error in new[] { true, false })
            {
                if (issues.Any(i => i.Error == error)) p.Children.Add(Ui.Text(error ? "Fix these" : "Look at these", 14, "Ink", true).At(0, 14, 0, 4));
                foreach (Issue i in issues.Where(x => x.Error == error))
                {
                    Issue issue = i;
                    var row = new StackPanel();
                    row.Children.Add(Ui.Text(i.Text));
                    row.Children.Add(Ui.Text(i.Section.Title, 12, "Muted"));
                    var b = Ui.Button("", () => Show(issue), "Plain");
                    b.Content = row;
                    b.HorizontalContentAlignment = HorizontalAlignment.Stretch;
                    p.Children.Add(new Border { BorderBrush = Ui.Brush("Hair"), BorderThickness = new Thickness(0, 0, 0, 1), Child = b.Named(i.Text) });
                }
            }
            return p;
        }

        void Show(Issue i)
        {
            Go(i.Section.Id);
            FrameworkElement target = inputs.ContainsKey(i.Key) ? inputs[i.Key] : totals.ContainsKey(i.Key) ? (FrameworkElement)totals[i.Key] : null;
            if (target == null) return;
            Dispatcher.BeginInvoke(DispatcherPriority.Loaded, new Action(() => { target.BringIntoView(); target.Focus(); }));
        }

        List<string> Blanks()
        {
            return Form.Rows.SelectMany(r => r.Cols.Where(r.ZeroIfNone).Select(r.CellKey)).Where(k => Filing.Get(k).Length == 0).ToList();
        }

        void Zeroes()
        {
            if (!Ui.Ask("Only do this when everything that has a figure is entered. Put 0 in every other amount box?")) return;
            foreach (string k in Blanks()) Filing.Set(k, "0", "Set to 0 on the Check page");
            Save();
            Go("check");
        }

        // Fill

        string templatePath;
        XBook template;
        List<Place> places;

        Panel FillPage()
        {
            var p = new StackPanel();
            int errors = Check.Run(Filing).Count(i => i.Error);
            p.Children.Add(Ui.Text("Fill the form", 20, "Ink", true).At(0, 0, 0, 6));
            if (errors > 0) p.Children.Add(Ui.Line(Ui.Text(errors + (errors == 1 ? " thing still has" : " things still have") + " to be fixed. Files saved now are marked DRAFT.", 13, "Bad"), Ui.Button("See them", () => Go("check"), "Plain")).At(0, 0, 0, 4));

            p.Children.Add(Ui.Text("Type into the MCA website", 15, "Ink", true).At(0, 16, 0, 4));
            p.Children.Add(Ui.Text("A small helper stays on top of your browser. Click a field, press F8, and it types the value and moves to the next one. It leaves out what the website fills by itself.", 13, "Muted").At(0, 0, 0, 10));
            p.Children.Add(Ui.Line(Ui.Button("Open website helper", () => new CopyHelper(shell, Filing).Show(), "Primary"), Ui.Button("Save all values as Excel", SaveSheet)));

            p.Children.Add(Ui.Text("Fill an MCA Excel file", 15, "Ink", true).At(0, 26, 0, 4));
            p.Children.Add(Ui.Text("For the Excel files that the MCA website gives you to fill offline. The blank file is never changed.", 13, "Muted").At(0, 0, 0, 10));
            p.Children.Add(Ui.Line(Ui.Button("Choose MCA Excel file", PickTemplate)));
            if (template != null) Mapping(p);

            p.Children.Add(Ui.Text("Also needed on the website", 15, "Ink", true).At(0, 26, 0, 4));
            foreach (string item in Check.AlsoNeeded(Filing)) p.Children.Add(Ui.Text("\u2022  " + item).At(0, 2, 0, 2));
            p.Children.Add(Ui.Text("This program does not fill the linked forms. Attachments must be PDF or JPG, 10 MB in total. After you submit, upload the signed PDF within 15 days and pay within 7 days of that, or the SRN is cancelled.", 13, "Muted").At(0, 6, 0, 0));
            string why;
            DateTime? due = Check.DueDate(Filing, out why);
            if (due.HasValue) p.Children.Add(Ui.Text("Normal last date: " + Dates.Show(due.Value) + " (" + why + "). After that the late fee is Rs 100 a day, unless MCA has announced relief.", 13, due < DateTime.Today && Filing.Status != "Filed" ? "Bad" : "Ink").At(0, 6, 0, 0));

            p.Children.Add(Ui.Text("Progress", 15, "Ink", true).At(0, 26, 0, 8));
            var status = new ComboBox { Width = 130, ItemsSource = Filing.Statuses, SelectedItem = Filing.Status }.Named("Status");
            var srn = new TextBox { Width = 180, Text = Filing.Srn }.Named("SRN");
            srn.TextChanged += (s, e) => Filing.Srn = srn.Text.Trim();
            srn.LostKeyboardFocus += (s, e) => Save();
            status.SelectionChanged += (s, e) =>
            {
                string next = (string)status.SelectedItem;
                if (next == Filing.Status) return;
                if (next != "Draft" && Check.Run(Filing).Any(i => i.Error) && !Ui.Ask("Some things still have to be fixed. Mark it " + next + " anyway?")) { status.SelectedItem = Filing.Status; return; }
                Filing.Status = next;
                Save();
                Refresh();
            };
            p.Children.Add(Ui.Line(Ui.Text("Status", 13, "Muted"), status, Ui.Text("SRN", 13, "Muted").At(12, 0, 8, 0), srn));
            p.Children.Add(Ui.Line(Ui.Button("Start next year", NextYear), Ui.Button("Remove this filing", Remove, "Plain")).At(0, 26, 0, 0));
            return p;
        }

        void PickTemplate()
        {
            var d = new Microsoft.Win32.OpenFileDialog { Filter = "MCA Excel file (*.xlsx;*.xlsm)|*.xlsx;*.xlsm" };
            if (d.ShowDialog(shell) != true) return;
            try { UseTemplate(d.FileName); } catch (Exception e) { Ui.Problem(e); }
        }

        public void UseTemplate(string path)
        {
            XBook book = XBook.Read(path);
            places = Template.Suggest(book, Filing, shell.Store.Template(Template.IdOf(book)));
            template = book;
            templatePath = path;
            Go("fill");
        }

        void Mapping(Panel p)
        {
            foreach (Place x in places) x.Value = Filing.Output(x.Key);
            bool known = places.Any(x => x.Saved);
            int missing = places.Count(x => x.Value.Length > 0 && x.Cell.Length == 0);
            string say = known ? "You have used this layout before, so your cells were remembered." : "This layout is new. Look at every cell below before you fill it. Your corrections are remembered.";
            if (missing > 0) say += " " + missing + (missing == 1 ? " value has" : " values have") + " no cell yet.";
            p.Children.Add(new Border { Background = Ui.Brush(known && missing == 0 ? "Tint" : "WarnTint"), CornerRadius = new CornerRadius(5), Padding = new Thickness(12, 8, 12, 8), Margin = new Thickness(0, 12, 0, 10), Child = Ui.Text(say, 13, known && missing == 0 ? "Ink" : "Warn") });
            var view = new DataGrid { ItemsSource = places.Where(x => x.Value.Length > 0).ToList(), MaxHeight = 330 };
            view.Columns.Add(new DataGridTextColumn { Header = "Form field", Binding = new Binding("Label"), IsReadOnly = true, Width = new DataGridLength(3, DataGridLengthUnitType.Star) });
            view.Columns.Add(new DataGridTextColumn { Header = "Value", Binding = new Binding("Value"), IsReadOnly = true, Width = new DataGridLength(1.5, DataGridLengthUnitType.Star) });
            view.Columns.Add(new DataGridComboBoxColumn { Header = "Sheet", ItemsSource = template.Sheets.Select(s => s.Name).ToList(), SelectedItemBinding = new Binding("Sheet"), Width = new DataGridLength(1.3, DataGridLengthUnitType.Star) });
            view.Columns.Add(new DataGridTextColumn { Header = "Cell", Binding = new Binding("Cell"), Width = 80 });
            view.Columns.Add(new DataGridTextColumn { Header = "In the cell now", Binding = new Binding("Now"), IsReadOnly = true, Width = new DataGridLength(1.3, DataGridLengthUnitType.Star) });
            p.Children.Add(view);
            p.Children.Add(Ui.Line(Ui.Button("Fill and save", () => { view.CommitEdit(DataGridEditingUnit.Row, true); SaveFilled(); }, "Primary")).At(0, 12, 0, 0));
        }

        string Mark() { return Check.Run(Filing).Any(i => i.Error) ? "DRAFT " : ""; }

        void SaveFilled()
        {
            string ext = Path.GetExtension(templatePath);
            var d = new Microsoft.Win32.SaveFileDialog { Filter = "Excel (*" + ext + ")|*" + ext, FileName = Mark() + Template.FileName(Filing, ext) };
            if (d.ShowDialog(shell) != true) return;
            try
            {
                FillResult r = Template.Fill(templatePath, d.FileName, places);
                shell.Store.SaveTemplate(Template.IdOf(template), places.Where(x => x.Saved || x.Value.Length > 0).ToDictionary(x => x.Key, x => x.Cell.Trim().Length > 0 ? x.Sheet + "!" + x.Cell.Trim().ToUpperInvariant() : ""));
                string text = r.Written + " values were written and read back.\n\nOpen the file in Excel, check it and save it once before you upload it, so its totals update.";
                if (r.Skipped.Count > 0) text += "\n\nNot written (" + r.Skipped.Count + "):\n" + string.Join("\n", r.Skipped.Take(12)) + (r.Skipped.Count > 12 ? "\n\u2026" : "");
                MessageBox.Show(text, "AOC-4 Filler");
            }
            catch (Exception e) { Ui.Problem(e); }
        }

        void SaveSheet()
        {
            var d = new Microsoft.Win32.SaveFileDialog { Filter = "Excel (*.xlsx)|*.xlsx", FileName = Mark() + Template.FileName(Filing, " values.xlsx") };
            if (d.ShowDialog(shell) != true) return;
            try { Template.CopySheet(d.FileName, Filing); } catch (Exception e) { Ui.Problem(e); }
        }

        void NextYear()
        {
            Save();
            Filing n = Filing.NextYear();
            if (shell.Store.All().Any(f => f.Get("co.cin").Length > 0 && f.Get("co.cin") == n.Get("co.cin") && f.Year == n.Year)) { Ui.Problem(new InvalidOperationException(n.Year + " already exists for this company.")); return; }
            shell.Store.Save(n);
            shell.Open(n);
        }

        void Remove()
        {
            if (!Ui.Ask("Remove " + Filing.Company + ", " + Filing.Year + "? A copy stays in the \"deleted\" folder of the program's data.")) return;
            shell.Store.Remove(Filing);
            shell.Removed();
        }
    }

    /// <summary>A small window over the browser. F8 types the shown value into the field that has the cursor.</summary>
    public class CopyHelper : Window
    {
        readonly List<KeyValuePair<string, string>> all, items = new List<KeyValuePair<string, string>>();
        readonly TextBlock label = Ui.Text("", 13, "Muted"), value = Ui.Text("", 17, "Ink", true), count = Ui.Text("", 12, "Muted"), last = Ui.Text("", 12, "Accent");
        readonly CheckBox tab = new CheckBox { Content = "Press Tab after typing", VerticalAlignment = VerticalAlignment.Center };
        readonly CheckBox zeros = new CheckBox { Content = "Leave out zeros", VerticalAlignment = VerticalAlignment.Center };
        HwndSource source;
        IntPtr typingInto;
        int at;

        public CopyHelper(Window owner, Filing f, bool listen = true)
        {
            all = Aoc4.Template.ForWebsite(f);
            Title = "Website helper";
            Width = 430;
            Height = 310;
            MinWidth = 400;
            MinHeight = 250;
            Topmost = true;
            FontFamily = owner.FontFamily;
            FontSize = 13;
            Foreground = Ui.Brush("Ink");
            Background = Brushes.White;
            UseLayoutRounding = true;
            Left = SystemParameters.WorkArea.Right - 450;
            Top = SystemParameters.WorkArea.Bottom - 330;
            owner.Closed += (s, e) => Close();
            var p = new DockPanel { Margin = new Thickness(16) };
            var foot = new StackPanel();
            foot.Children.Add(last.At(0, 0, 0, 8));
            foot.Children.Add(Ui.Line(Ui.Button("Copy and next", CopyNext, "Primary"), Ui.Button("Back", () => Move(-1)), Ui.Button("Skip", () => Move(1)), count));
            foot.Children.Add(Ui.Line(tab, zeros).At(0, 12, 0, 0));
            zeros.Checked += (s, e) => Choose();
            zeros.Unchecked += (s, e) => Choose();
            DockPanel.SetDock(foot, Dock.Bottom);
            p.Children.Add(foot);
            var text = new StackPanel();
            text.Children.Add(Ui.Text("Click a field on the website, then press F8 to type this value. F7 goes back. The first F8 asks you to confirm the window.", 12, "Muted").At(0, 0, 0, 10));
            text.Children.Add(label);
            text.Children.Add(value.At(0, 4, 0, 0));
            p.Children.Add(new ScrollViewer { Content = text, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Focusable = false }.At(0, 0, 0, 8));
            Content = new Border { Child = p };
            Choose();
            if (listen) SourceInitialized += (s, e) => Listen();
            Closed += (s, e) =>
            {
                if (source == null) return;
                Keys.UnregisterHotKey(source.Handle, 1);
                Keys.UnregisterHotKey(source.Handle, 2);
            };
        }

        void Listen()
        {
            source = HwndSource.FromHwnd(new WindowInteropHelper(this).Handle);
            source.AddHook(Hook);
            if (!Keys.RegisterHotKey(source.Handle, 1, 0, Keys.F8) | !Keys.RegisterHotKey(source.Handle, 2, 0, Keys.F7))
                last.Text = "Another program uses F7 or F8. Use the buttons.";
        }

        IntPtr Hook(IntPtr window, int message, IntPtr w, IntPtr l, ref bool handled)
        {
            const int hotKey = 0x0312;
            if (message != hotKey) return IntPtr.Zero;
            handled = true;
            if (w.ToInt32() == 2) { Move(-1); return IntPtr.Zero; }
            if (IsActive) { last.Text = "Click a field on the website first."; return IntPtr.Zero; }
            IntPtr front = Keys.GetForegroundWindow();
            if (MayType(front)) TypeNext();
            else last.Text = "Press F8 again to type into: " + Keys.TitleOf(front);
            return IntPtr.Zero;
        }

        /// <summary>The first F8 in any other window only names that window, so a value cannot land in the wrong program by accident.</summary>
        public bool MayType(IntPtr front)
        {
            if (front == IntPtr.Zero) return false;
            bool same = front == typingInto;
            typingInto = front;
            return same;
        }

        void Choose()
        {
            string now = items.Count > 0 ? items[at].Key : null;
            items.Clear();
            items.AddRange(all.Where(i => zeros.IsChecked != true || i.Value != "0"));
            at = Math.Max(0, items.FindIndex(i => i.Key == now));
            Move(0);
        }

        void TypeNext()
        {
            if (items.Count == 0) return;
            try { Keys.Type(items[at].Value, tab.IsChecked == true); Done("Typed"); }
            catch (InvalidOperationException e) { last.Text = e.Message; }
        }

        void CopyNext()
        {
            if (items.Count == 0) return;
            Ui.Copy(items[at].Value);
            Done("Copied");
        }

        void Done(string what)
        {
            string was = items[at].Key;
            bool end = at == items.Count - 1;
            Move(1);
            last.Text = what + ": " + was.Substring(was.IndexOf('\n') + 1).Trim() + (end ? ". That was the last value." : "");
        }

        void Move(int step)
        {
            last.Text = "";
            if (items.Count == 0) { label.Text = "Nothing has been entered yet."; value.Text = count.Text = ""; return; }
            at = Math.Max(0, Math.Min(items.Count - 1, at + step));
            label.Text = items[at].Key;
            value.Text = items[at].Value;
            count.Text = (at + 1) + " of " + items.Count;
        }
    }
}
