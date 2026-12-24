// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// FNA as an XNA game sees it: a window of SDL3, pictures by FNA3D with MojoShader's effects, a sound by FAudio.

using System;
using Microsoft.Xna.Framework;
using Microsoft.Xna.Framework.Audio;
using Microsoft.Xna.Framework.Graphics;
using Microsoft.Xna.Framework.Input;

class Sample : Game
{
    readonly GraphicsDeviceManager graphics;
    SpriteBatch batch; Texture2D checker; BasicEffect effect; RenderTarget2D target; SoundEffect sound; SoundEffectInstance playing;
    int frames;

    public Sample()
    {
        graphics = new GraphicsDeviceManager(this) { PreferredBackBufferWidth = 480, PreferredBackBufferHeight = 320 };
        Window.Title = "Mast: FNA"; IsMouseVisible = true;
    }

    protected override void LoadContent()
    {
        Check.Step("device", () => Console.WriteLine("   " + GraphicsDevice.Adapter.Description + ", " + GraphicsDevice.GraphicsProfile));
        Check.Step("texture", () =>
        {
            checker = new Texture2D(GraphicsDevice, 64, 64);
            var pixels = new Color[64 * 64];
            for (int i = 0; i < pixels.Length; i++) pixels[i] = ((i / 8 + i / 64 / 8) & 1) == 0 ? Color.Orange : Color.Navy;
            checker.SetData(pixels);
        });
        Check.Step("effects", () =>
        {
            batch = new SpriteBatch(GraphicsDevice);
            effect = new BasicEffect(GraphicsDevice) { TextureEnabled = true, Texture = checker, World = Matrix.Identity, View = Matrix.Identity, Projection = Matrix.Identity };
            target = new RenderTarget2D(GraphicsDevice, 64, 64);
        });
        Check.Step("sound", () =>
        {
            var wave = new byte[44100];
            for (int i = 0; i < wave.Length / 2; i++)
            {
                short v = (short)(Math.Sin(i * 2 * Math.PI * 440 / 44100) * 8000);
                wave[2 * i] = (byte)v; wave[2 * i + 1] = (byte)(v >> 8);
            }
            sound = new SoundEffect(wave, 44100, AudioChannels.Mono);
            playing = sound.CreateInstance(); playing.Play();
            Check.That(playing.State == SoundState.Playing, "a sound that plays");
        });
    }

    protected override void Update(GameTime time)
    {
        Keyboard.GetState(); Mouse.GetState(); GamePad.GetState(PlayerIndex.One);
        base.Update(time);
        if (frames >= 90) Exit();
    }

    void Quad()
    {
        var corners = new[]
        {
            new VertexPositionTexture(new Vector3(-0.8f, 0.8f, 0), new Vector2(0, 0)), new VertexPositionTexture(new Vector3(0.8f, 0.8f, 0), new Vector2(1, 0)),
            new VertexPositionTexture(new Vector3(-0.8f, -0.8f, 0), new Vector2(0, 1)), new VertexPositionTexture(new Vector3(0.8f, -0.8f, 0), new Vector2(1, 1)),
        };
        GraphicsDevice.RasterizerState = RasterizerState.CullNone;
        foreach (var pass in effect.CurrentTechnique.Passes)
        {
            pass.Apply();
            GraphicsDevice.DrawUserPrimitives(PrimitiveType.TriangleStrip, corners, 0, 2);
        }
    }

    protected override void Draw(GameTime time)
    {
        frames++;
        if (frames == 5) Check.Step("picture", () =>
        {
            GraphicsDevice.SetRenderTarget(target);
            GraphicsDevice.Clear(Color.Red);
            batch.Begin(); batch.Draw(checker, new Rectangle(0, 0, 32, 64), Color.White); batch.End();
            GraphicsDevice.SetRenderTarget(null);
            var pixels = new Color[64 * 64]; target.GetData(pixels);
            Check.That(pixels[60] == Color.Red, "red where only the clear drew, not " + pixels[60]);
            Check.That(pixels[2] == Color.Orange || pixels[2] == Color.Navy, "the texture on the left, not " + pixels[2]);
        });
        GraphicsDevice.Clear(Color.CornflowerBlue);
        Quad();
        batch.Begin(); batch.Draw(checker, new Vector2(10 + frames, 10), Color.White); batch.End();
        base.Draw(time);
    }

    public int Frames { get { return frames; } }
    public bool Sounded { get { return playing != null; } }
}

static class Program
{
    [STAThread]
    static int Main()
    {
        Check.Limit(19);
        Check.Step("closed", () =>
        {
            using (var game = new Sample())
            {
                game.Run();
                Check.That(game.Frames >= 90, "90 frames, not " + game.Frames);
            }
        });
        return Check.Done("fna");
    }
}
