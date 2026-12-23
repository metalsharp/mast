// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation
import Security

public enum Signature {
    public enum Problem: Error, Equatable { case broken(OSStatus) }

    /// What Apple itself signed.
    public static let apple = "anchor apple"

    static func code(_ url: URL) throws -> SecStaticCode {
        var code: SecStaticCode?
        let status = SecStaticCodeCreateWithPath(url as CFURL, [], &code)
        guard status == errSecSuccess, let code else { throw Problem.broken(status) }
        return code
    }

    /// Fails unless every file is as it was signed and the signer is who `requirement` says. Without one, only the first is looked at.
    public static func check(_ url: URL, requirement: String?) throws {
        let code = try code(url)
        var wanted: SecRequirement?
        if let requirement {
            let status = SecRequirementCreateWithString(requirement as CFString, [], &wanted)
            guard status == errSecSuccess else { throw Problem.broken(status) }
        }
        let flags = SecCSFlags(rawValue: kSecCSStrictValidate | kSecCSCheckAllArchitectures | kSecCSCheckNestedCode)
        let status = SecStaticCodeCheckValidity(code, flags, wanted)
        guard status == errSecSuccess else { throw Problem.broken(status) }
    }

    /// The team that signed a bundle, or nil for one without, such as one that was only signed ad hoc.
    public static func team(of url: URL) -> String? {
        guard let code = try? code(url) else { return nil }
        var information: CFDictionary?
        guard SecCodeCopySigningInformation(code, SecCSFlags(rawValue: kSecCSSigningInformation), &information) == errSecSuccess,
              let team = (information as? [String: Any])?[kSecCodeInfoTeamIdentifier as String] as? String,
              !team.isEmpty, team.allSatisfy({ $0.isASCII && ($0.isLetter || $0.isNumber) }) else { return nil }
        return team
    }

    /// The same team with a certificate of Apple's making.
    public static func requirement(team: String) -> String { "anchor apple generic and certificate leaf[subject.OU] = \"\(team)\"" }
}
