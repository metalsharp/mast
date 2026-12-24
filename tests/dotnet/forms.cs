// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Windows Forms: a window with the usual controls, painting, a timer; it closes itself.

using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;

class Window : Form
{
    readonly TextBox text = new TextBox { Location = new Point(10, 40), Width = 200, Text = "typed" };
    readonly Button button = new Button { Location = new Point(220, 38), Text = "&Press" };
    readonly ListView list = new ListView { Location = new Point(10, 70), Size = new Size(300, 120), View = View.Details };
    readonly TreeView tree = new TreeView { Location = new Point(320, 70), Size = new Size(140, 120) };
    readonly ComboBox combo = new ComboBox { Location = new Point(320, 38), Width = 140, DropDownStyle = ComboBoxStyle.DropDownList };
    readonly ProgressBar bar = new ProgressBar { Location = new Point(10, 200), Width = 300 };
    readonly CheckBox box = new CheckBox { Location = new Point(320, 200), Text = "Checked" };
    readonly Panel canvas = new Panel { Location = new Point(10, 230), Size = new Size(450, 90) };
    readonly Timer timer = new Timer { Interval = 100 };
    int ticks, clicks, paints;

    public Window()
    {
        Text = "Mast: Windows Forms"; ClientSize = new Size(480, 340); StartPosition = FormStartPosition.CenterScreen;
        var menu = new MenuStrip(); var file = new ToolStripMenuItem("&File"); file.DropDownItems.Add("E&xit", null, (s, e) => Close());
        menu.Items.Add(file); MainMenuStrip = menu;
        list.Columns.Add("Name", 150); list.Columns.Add("Size", 100);
        for (int i = 0; i < 5; i++) list.Items.Add(new ListViewItem(new[] { "Item " + i, (i * 10).ToString() }));
        tree.Nodes.Add("Root").Nodes.Add("Child"); tree.ExpandAll();
        combo.Items.AddRange(new object[] { "one", "two", "three" }); combo.SelectedIndex = 1;
        button.Click += (s, e) => clicks++;
        canvas.Paint += (s, e) =>
        {
            paints++;
            e.Graphics.SmoothingMode = SmoothingMode.AntiAlias;
            using (var brush = new LinearGradientBrush(canvas.ClientRectangle, Color.Navy, Color.Orange, 0f)) e.Graphics.FillRectangle(brush, canvas.ClientRectangle);
            using (var font = new Font("Arial", 20)) e.Graphics.DrawString("Drawn", font, Brushes.White, 10, 10);
            e.Graphics.DrawEllipse(Pens.White, 200, 10, 100, 60);
        };
        Controls.AddRange(new Control[] { text, button, combo, list, tree, bar, box, canvas, menu });
        timer.Tick += Tick;
        Shown += (s, e) => { Console.WriteLine("ok shown"); timer.Start(); };
    }

    void Tick(object sender, EventArgs e)
    {
        bar.Value = Math.Min(100, ++ticks * 10);
        if (ticks == 3) Check.Step("button", () => { button.PerformClick(); Check.That(clicks == 1, "one click"); });
        if (ticks == 4) Check.Step("controls", () =>
        {
            box.Checked = true; text.AppendText(" more");
            Check.That(text.Text == "typed more", "the text, not " + text.Text);
            Check.That(list.Items.Count == 5 && combo.Text == "two" && tree.GetNodeCount(true) == 2, "the items");
        });
        if (ticks == 5) Check.Step("picture", () =>
        {
            using (var picture = new Bitmap(canvas.Width, canvas.Height))
            {
                canvas.DrawToBitmap(picture, canvas.ClientRectangle);
                var left = picture.GetPixel(2, 80); var right = picture.GetPixel(canvas.Width - 3, 80);
                Check.That(left.B > left.R && right.R > right.B, "blue on the left, orange on the right, not " + left + " and " + right);
            }
        });
        if (ticks == 12)
        {
            timer.Stop();
            Check.Step("painted", () => Check.That(paints > 0, "a paint"));
            Close();
        }
    }
}

static class Program
{
    [STAThread]
    static int Main()
    {
        Check.Limit(18);
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        Application.ThreadException += (s, e) => { Check.Fail("message loop", e.Exception.ToString()); Application.Exit(); };
        Check.Step("closed", () => Application.Run(new Window()));
        return Check.Done("forms");
    }
}
