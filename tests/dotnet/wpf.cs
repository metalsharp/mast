// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// WPF: a window from XAML with a drawing and controls, an animation, a picture of it; it closes itself.

using System;
using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Interop;
using System.Windows.Markup;
using System.Windows.Media;
using System.Windows.Media.Animation;
using System.Windows.Media.Imaging;
using System.Windows.Threading;

static class Program
{
    const string Xaml = @"
<Window xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation' xmlns:x='http://schemas.microsoft.com/winfx/2006/xaml'
        Title='Mast: WPF' Width='480' Height='320' WindowStartupLocation='CenterScreen'>
  <DockPanel>
    <Menu DockPanel.Dock='Top'><MenuItem Header='_File'><MenuItem Header='E_xit'/></MenuItem></Menu>
    <StackPanel Margin='10'>
      <TextBlock x:Name='Title' FontSize='24' Text='{Binding}'/>
      <Button x:Name='Press' Content='Press' Width='100' HorizontalAlignment='Left'/>
      <TextBox x:Name='Typed' Text='typed'/>
      <ListBox Height='60'><ListBoxItem>one</ListBoxItem><ListBoxItem>two</ListBoxItem></ListBox>
      <Rectangle x:Name='Bar' Height='60' Width='200' HorizontalAlignment='Left'>
        <Rectangle.Fill><LinearGradientBrush EndPoint='1,0'><GradientStop Color='Navy'/><GradientStop Offset='1' Color='Orange'/></LinearGradientBrush></Rectangle.Fill>
      </Rectangle>
    </StackPanel>
  </DockPanel>
</Window>";

    struct NativePoint { public int X, Y; }
    [DllImport("user32.dll")] static extern IntPtr GetDC(IntPtr window);
    [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr window, IntPtr context);
    [DllImport("user32.dll")] static extern bool ScreenToClient(IntPtr window, ref NativePoint point);
    [DllImport("gdi32.dll")] static extern uint GetPixel(IntPtr context, int x, int y);

    [STAThread]
    static int Main()
    {
        Check.Limit(19);
        Window window = null; int clicks = 0; bool rendered = false;
        Check.Step("xaml", () =>
        {
            window = (Window)XamlReader.Parse(Xaml);
            window.DataContext = "Bound text";
        });
        if (window == null) return Check.Done("wpf");
        var press = (Button)window.FindName("Press"); var bar = (FrameworkElement)window.FindName("Bar");
        press.Click += (s, e) => clicks++;
        var app = new Application();
        app.DispatcherUnhandledException += (s, e) => { Check.Fail("dispatcher", e.Exception.ToString()); e.Handled = true; app.Shutdown(); };
        window.ContentRendered += (s, e) =>
        {
            rendered = true; Console.WriteLine("ok rendered"); Console.Out.Flush();
            bar.BeginAnimation(FrameworkElement.WidthProperty, new DoubleAnimation(200, 400, TimeSpan.FromSeconds(0.5)));
            var timer = new DispatcherTimer { Interval = TimeSpan.FromSeconds(1.5) };
            timer.Tick += (s2, e2) =>
            {
                timer.Stop();
                Check.Step("binding", () => Check.That(((TextBlock)window.FindName("Title")).Text == "Bound text", "the bound text"));
                Check.Step("click", () => { press.RaiseEvent(new RoutedEventArgs(ButtonBase.ClickEvent)); Check.That(clicks == 1, "one click"); });
                Check.Step("animation", () => Check.That(bar.ActualWidth > 390, "the bar at its new width, not " + bar.ActualWidth));
                Check.Step("tier", () => Console.WriteLine("   rendering tier " + (RenderCapability.Tier >> 16)));
                Check.Step("screen", () =>
                {
                    // The gradient as the window shows it, at both ends.
                    var place = bar.TransformToAncestor(window).Transform(new Point(0, 0));
                    IntPtr handle = new WindowInteropHelper(window).Handle, context = GetDC(handle);
                    var origin = window.PointToScreen(new Point(0, 0)); var at = new NativePoint { X = (int)origin.X, Y = (int)origin.Y };
                    ScreenToClient(handle, ref at);
                    uint left = GetPixel(context, at.X + (int)place.X + 4, at.Y + (int)place.Y + 30), right = GetPixel(context, at.X + (int)place.X + 390, at.Y + (int)place.Y + 30);
                    ReleaseDC(handle, context);
                    Check.That((left >> 16 & 255) > (left & 255) && (right & 255) > (right >> 16 & 255), "blue on the left and orange on the right, not " + left.ToString("x6") + " and " + right.ToString("x6"));
                });
                Check.Step("picture", () =>
                {
                    var picture = new RenderTargetBitmap(400, 60, 96, 96, PixelFormats.Pbgra32);
                    var visual = new DrawingVisual();
                    using (var context = visual.RenderOpen())
                        context.DrawRectangle(new LinearGradientBrush(Colors.Navy, Colors.Orange, 0), null, new Rect(0, 0, 400, 60));
                    picture.Render(visual);
                    var pixels = new byte[400 * 60 * 4]; picture.CopyPixels(pixels, 1600, 0);
                    Check.That(pixels[30 * 1600 + 3] == 255, "an opaque picture, not alpha " + pixels[30 * 1600 + 3]);
                    Check.That(pixels[30 * 1600] > pixels[30 * 1600 + 2], "blue on the left");
                    Check.That(pixels[30 * 1600 + 1596 + 2] > pixels[30 * 1600 + 1596], "orange on the right");
                });
                window.Close();
            };
            timer.Start();
        };
        Check.Step("closed", () => app.Run(window));
        Check.Step("shown", () => Check.That(rendered, "content that was rendered"));
        return Check.Done("wpf");
    }
}
