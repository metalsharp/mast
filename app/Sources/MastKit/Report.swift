// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// What helps to find a problem, as a text for the person to read and to send on themself. The person's name isn't in it.
public enum Report {
    public static func text(app: String, framework: Framework?, places: Places, home: String = NSHomeDirectory(), user: String = NSUserName()) -> String {
        func run(_ program: String, _ arguments: [String]) -> String {
            guard let result = try? Command.run(program, arguments) else { return "-" }
            return (String(decoding: result.output, as: UTF8.self) + result.errors).trimmingCharacters(in: .whitespacesAndNewlines)
        }
        func file(_ url: URL) -> String { Files.data(url, limit: LineFile.limit).map { String(decoding: $0, as: UTF8.self).trimmingCharacters(in: .newlines) } ?? "-" }
        var parts = [("Mast.app", app), ("macOS", ProcessInfo.processInfo.operatingSystemVersionString), ("Mac", run("/usr/sbin/sysctl", ["-n", "machdep.cpu.brand_string", "hw.memsize"]))]
        if let framework {
            parts += [("mast.framework", framework.folder.path + "\n" + (framework.version() ?? "-")), ("mast doctor", run(framework.command.path, ["doctor"]))]
        } else { parts.append(("mast.framework", "-")) }
        parts += [("choices.conf", hidden(file(places.choices))), ("last-game.conf", file(places.lastGame))]
        for engine in OwnEngines(places: places).list() { parts.append(("engine.conf", file(places.engines.appending(path: "\(engine.id)/engine.conf")))) }
        return clean(parts.map { "== \($0.0)\n\($0.1)\n" }.joined(separator: "\n"), home: home, user: user)
    }

    /// A program's own variable can be a secret, so only its name is told.
    static func hidden(_ choices: String) -> String { choices.replacing(/(?m)^(variable [^=\n]*=).+$/) { "\($0.output.1)…" } }

    static func clean(_ text: String, home: String, user: String) -> String {
        var text = text
        if home.count > 1 { text = text.replacing(home, with: "~") }
        // As a word only, so that a short name doesn't make holes in others.
        guard !user.isEmpty, let word = try? NSRegularExpression(pattern: "(?<![A-Za-z0-9])\(NSRegularExpression.escapedPattern(for: user))(?![A-Za-z0-9])", options: .caseInsensitive) else { return text }
        return word.stringByReplacingMatches(in: text, range: NSRange(text.startIndex..., in: text), withTemplate: "…")
    }
}
