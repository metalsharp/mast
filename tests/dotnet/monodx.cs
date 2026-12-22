// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Managed DirectX by monoDX: its mathematics, Direct3D 9's adapters and capabilities, a keyboard of DirectInput, a
// device of DirectSound, each in a window. monoDX has all of Managed DirectX's names, but much of it only throws
// NotImplementedException, Direct3D's Device among it: such a step prints "skip NAME" and isn't a failure of ours.

using System;
using System.Drawing;
using System.Windows.Forms;
using Microsoft.DirectX;
using Direct3D = Microsoft.DirectX.Direct3D;
using DirectInput = Microsoft.DirectX.DirectInput;
using DirectSound = Microsoft.DirectX.DirectSound;

static class Program
{
    static void Step(string name, Action action)
    {
        Check.Step(name, () =>
        {
            try { action(); }
            catch (NotImplementedException) { Console.WriteLine("skip " + name + ": monoDX doesn't implement it"); }
        });
    }

    static bool Near(float a, float b) { return Math.Abs(a - b) < 0.001f; }

    [STAThread]
    static int Main()
    {
        Check.Limit(18);
        Step("vectors", () =>
        {
            var cross = Vector3.Cross(new Vector3(1, 0, 0), new Vector3(0, 1, 0));
            Check.That(cross.X == 0 && cross.Y == 0 && cross.Z == 1, "0, 0, 1");
            Check.That(new Vector3(2, 3, 6).Length() == 7, "a length of 7");
        });
        Step("matrices", () =>
        {
            var view = Matrix.LookAtLH(new Vector3(0, 0, -5), new Vector3(0, 0, 0), new Vector3(0, 1, 0));
            Check.That(Near(view.M43, 5) && Near(view.M11, 1), "the eye 5 behind, not " + view.M43);
            var back = Matrix.Invert(view);
            Check.That(Near(back.M43, -5), "the eye's place, not " + back.M43);
            var projection = Matrix.PerspectiveFovLH((float)Math.PI / 2, 1, 1, 100);
            Check.That(Near(projection.M11, 1) && Near(projection.M34, 1), "a projection");
        });
        Step("adapters", () =>
        {
            Console.WriteLine("   " + Direct3D.Manager.Adapters.Count + ": " + Direct3D.Manager.Adapters[0].Information.Description);
            Check.That(Direct3D.Manager.Adapters.Count > 0, "an adapter");
        });
        Step("formats", () => Check.That(Direct3D.Manager.CheckDeviceType(0, Direct3D.DeviceType.Hardware, Direct3D.Format.X8R8G8B8, Direct3D.Format.X8R8G8B8, true), "a device in a window"));
        Step("capabilities", () => Direct3D.Manager.GetDeviceCaps(0, Direct3D.DeviceType.Hardware));
        using (var form = new Form { Text = "Mast: Managed DirectX", ClientSize = new Size(480, 320) })
        {
            form.Show();
            Application.DoEvents();
            Step("device", () =>
            {
                var present = new Direct3D.PresentParameters { Windowed = true, SwapEffect = Direct3D.SwapEffect.Discard };
                var device = new Direct3D.Device(0, Direct3D.DeviceType.Hardware, form, Direct3D.CreateFlags.HardwareVertexProcessing, present);
                for (int frame = 0; frame < 60; frame++)
                {
                    device.Clear(Direct3D.ClearFlags.Target, Color.Navy, 1, 0);
                    device.Present();
                    Application.DoEvents();
                }
                device.Dispose();
            });
            Step("input devices", () =>
            {
                int count = 0;
                foreach (DirectInput.DeviceInstance instance in DirectInput.Manager.GetDevices(DirectInput.DeviceClass.All, DirectInput.EnumDevicesFlags.AllDevices)) count++;
                Check.That(count >= 2, "a keyboard and a mouse, not " + count);
            });
            Step("keyboard", () =>
            {
                var keyboard = new DirectInput.Device(DirectInput.SystemGuid.Keyboard);
                keyboard.SetCooperativeLevel(form, DirectInput.CooperativeLevelFlags.Background | DirectInput.CooperativeLevelFlags.NonExclusive);
                keyboard.SetDataFormat(DirectInput.DeviceDataFormat.Keyboard);
                keyboard.Acquire();
                keyboard.GetCurrentKeyboardState();
                keyboard.Unacquire(); keyboard.Dispose();
            });
            Step("sound", () =>
            {
                var device = new DirectSound.Device();
                device.SetCooperativeLevel(form, DirectSound.CooperativeLevel.Normal);
            });
        }
        return Check.Done("monodx");
    }
}
