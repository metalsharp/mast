// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A window of Windows Forms or, with `wpf`, one of WPF, for what VoiceOver hears of them: both give providers of UI Automation.
using System; using System.Windows; using System.Windows.Controls;
using F = System.Windows.Forms;
static class Net {
    static void Say(string s) { Console.WriteLine(s); Console.Out.Flush(); }
    [STAThread] static int Main(string[] a) { if (a.Length > 0 && a[0] == "wpf") Wpf(); else Forms(); return 0; }
    static void Forms() {
        F.Application.EnableVisualStyles(); F.Application.SetUnhandledExceptionMode(F.UnhandledExceptionMode.ThrowException);
        var f = new F.Form { Text = "Voice forms", ClientSize = new System.Drawing.Size(420, 300) };
        var b = new F.Button { Text = "&Press", Left = 12, Top = 12, Width = 100 }; b.Click += (s, e) => Say("press");
        var c = new F.CheckBox { Text = "&Quiet", Left = 120, Top = 12, Width = 100, Checked = true }; c.CheckedChanged += (s, e) => Say("quiet " + c.Checked);
        var l = new F.Label { Text = "Street", Left = 12, Top = 50, Width = 60 };
        var t = new F.TextBox { Left = 80, Top = 48, Width = 120, Text = "Unter den Linden", AccessibleName = "Street name" }; t.TextChanged += (s, e) => Say("text " + t.Text);
        var g = new F.DataGridView { Left = 12, Top = 80, Width = 300, Height = 90, AllowUserToAddRows = false, AccessibleName = "Table" };
        g.Columns.Add("a", "Name"); g.Columns.Add("b", "Size"); g.Rows.Add("one", 1); g.Rows.Add("two", 2);
        var i = new F.ListBox { Left = 12, Top = 180, Width = 100, Height = 60, AccessibleName = "Cities" }; i.Items.AddRange(new object[] { "Bonn", "Kiel" }); i.SelectedIndex = 0; i.SelectedIndexChanged += (s, e) => Say("list " + i.SelectedItem);
        var r = new F.TrackBar { Left = 130, Top = 180, Width = 120, Maximum = 5, Value = 2, AccessibleName = "Speed" }; r.ValueChanged += (s, e) => Say("speed " + r.Value);
        f.Controls.AddRange(new F.Control[] { b, c, l, t, g, i, r });
        var timer = new F.Timer { Interval = 60000 }; timer.Tick += (s, e) => f.Close(); timer.Start();
        F.Application.Run(f);
    }
    static void Wpf() {
        var p = new StackPanel { Margin = new Thickness(8) };
        var b = new Button { Content = "Press", Width = 100 }; b.Click += (s, e) => Say("press");
        var c = new CheckBox { Content = "Quiet", IsChecked = true }; c.Click += (s, e) => Say("quiet " + c.IsChecked);
        var t = new TextBox { Text = "Unter den Linden", Width = 160 }; System.Windows.Automation.AutomationProperties.SetName(t, "Street name"); t.TextChanged += (s, e) => Say("text " + t.Text); t.SelectionChanged += (s, e) => Say("selected " + t.SelectionStart + " " + t.SelectionLength);
        var w = new PasswordBox { Password = "secret", Width = 160 }; System.Windows.Automation.AutomationProperties.SetName(w, "Key");
        var r = new Slider { Minimum = 0, Maximum = 5, Value = 2, SmallChange = 0.5, Width = 160 }; System.Windows.Automation.AutomationProperties.SetName(r, "Speed"); r.ValueChanged += (s, e) => Say("speed " + r.Value.ToString(System.Globalization.CultureInfo.InvariantCulture));
        var i = new ListBox { Width = 160 }; i.Items.Add("Bonn"); i.Items.Add("Kiel"); i.SelectedIndex = 0; System.Windows.Automation.AutomationProperties.SetName(i, "Cities"); i.SelectionChanged += (s, e) => Say("list " + i.SelectedItem);
        var tree = new TreeView { Width = 160, Height = 60 }; var top = new TreeViewItem { Header = "Europe" }; top.Items.Add(new TreeViewItem { Header = "Spain" }); tree.Items.Add(top); System.Windows.Automation.AutomationProperties.SetName(tree, "Places"); top.Expanded += (s, e) => Say("expanded");
        foreach (var x in new UIElement[] { new TextBlock { Text = "A street in Berlin" }, b, c, t, w, r, i, tree }) p.Children.Add(x);
        var win = new Window { Title = "Voice WPF", Width = 320, Height = 380, Content = p };
        var timer = new System.Windows.Threading.DispatcherTimer { Interval = TimeSpan.FromSeconds(60) }; timer.Tick += (s, e) => win.Close(); timer.Start();
        win.Show(); b.Focus();
        new Application().Run(win);
    }
}
