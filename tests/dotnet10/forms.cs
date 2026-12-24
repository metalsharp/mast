// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A window of Windows Forms on .NET 10: its controls, a click, and what it draws into a picture.
using System; using System.Drawing; using System.Windows.Forms;
static class Forms {
    [STAThread] static int Main(string[] a) {
        Application.EnableVisualStyles(); Application.SetCompatibleTextRenderingDefault(false);
        var f = new Form { Text = "Mast forms", ClientSize = new Size(420, 260) }; int clicks = 0;
        var b = new Button { Text = "&Press", Left = 12, Top = 12, Width = 120 }; b.Click += (s, e) => clicks++;
        var g = new DataGridView { Left = 12, Top = 50, Width = 390, Height = 120 }; g.Columns.Add("a", "Name"); g.Columns.Add("b", "Size"); g.Rows.Add("one", 1); g.Rows.Add("two", 2);
        var t = new TextBox { Left = 150, Top = 14, Width = 200, Text = "Grüße 世界" }; var c = new ComboBox { Left = 12, Top = 185, Width = 160 }; c.Items.AddRange(new object[] { "x", "y" }); c.SelectedIndex = 1;
        f.Controls.AddRange(new Control[] { b, g, t, c });
        int paints = 0; bool ok = false; f.Paint += (s, e) => { paints++; e.Graphics.FillEllipse(Brushes.SteelBlue, 350, 180, 50, 50); };
        var timer = new Timer { Interval = 1500 }; timer.Tick += (s, e) => { timer.Stop(); b.PerformClick(); using var p = new Bitmap(f.Width, f.Height); f.DrawToBitmap(p, new Rectangle(0, 0, f.Width, f.Height)); p.Save("E:\\forms.png"); ok = clicks == 1 && paints > 0 && c.Text == "y" && g.Rows.Count == 3; f.Close(); };
        f.Shown += (s, e) => timer.Start(); Application.Run(f);
        Console.WriteLine("forms: " + (ok ? "passed" : "failed " + clicks + " " + paints)); return ok ? 0 : 1;
    }
}
