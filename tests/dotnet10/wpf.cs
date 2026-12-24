// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A window of WPF on .NET 10, from XAML: a click, and the picture that it makes of itself.
using System; using System.IO; using System.Windows; using System.Windows.Controls; using System.Windows.Markup; using System.Windows.Media; using System.Windows.Media.Imaging; using System.Windows.Threading;
static class Wpf {
    [STAThread] static int Main() {
        var x = "<Window xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation' xmlns:x='http://schemas.microsoft.com/winfx/2006/xaml' Title='Mast WPF' Width='420' Height='300'><StackPanel Margin='12'><TextBlock FontSize='24' Text='Grüße, 世界'/><Button x:Name='b' Margin='4' Content='Press'/><Slider Value='4'/><ListBox x:Name='l' Height='80'/><Ellipse Width='60' Height='40' Fill='SteelBlue'/></StackPanel></Window>";
        var w = (Window)XamlReader.Parse(x); int clicks = 0; var b = (Button)w.FindName("b"); b.Click += (s, e) => clicks++; ((ListBox)w.FindName("l")).ItemsSource = new[] { "one", "two", "three" };
        var a = new Application(); bool drawn = false;
        w.ContentRendered += (s, e) => { drawn = true; var t = new DispatcherTimer { Interval = TimeSpan.FromSeconds(1.5) }; t.Tick += (p, q) => { t.Stop(); b.RaiseEvent(new RoutedEventArgs(Button.ClickEvent)); var r = new RenderTargetBitmap(420, 300, 96, 96, PixelFormats.Pbgra32); r.Render((Visual)w.Content); var c = new PngBitmapEncoder(); c.Frames.Add(BitmapFrame.Create(r)); using (var f = File.Create("E:\\wpf.png")) c.Save(f); w.Close(); }; t.Start(); };
        a.Run(w); Console.WriteLine("wpf: " + (drawn && clicks == 1 ? "passed" : "failed") + ", tier " + (RenderCapability.Tier >> 16)); return drawn && clicks == 1 ? 0 : 1;
    }
}
