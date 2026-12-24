// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
// A program whose assembly is not beside it but in the cache.
public static class Uses { public static int Main() { System.Console.WriteLine(Shared.Words + ", " + typeof(Shared).Assembly.GetName().Version); return 0; } }
