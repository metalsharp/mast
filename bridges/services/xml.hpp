// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A small XML: elements, attributes and text, as the definitions of tasks and the text of speech have them. No DTDs.
#pragma once
#include <memory>
#include <string>
#include <vector>

struct Xml;
using Node = std::shared_ptr<Xml>;
struct Xml {
    std::u16string name, text;                  // one with no name is text between elements, only if `mixed` was asked for
    std::vector<std::pair<std::u16string, std::u16string>> attributes;
    std::vector<Node> children;
    size_t at = 0, length = 0;                  // where its text is in what was read
    Node child(const std::u16string &n) const { for (auto &c : children) if (c->name == n) return c; return nullptr; }
    const std::u16string *attribute(const std::u16string &n) const { for (auto &a : attributes) if (a.first == n) return &a.second; return nullptr; }
    void set_attribute(const std::u16string &n, const std::u16string &v) { for (auto &a : attributes) if (a.first == n) { a.second = v; return; } attributes.push_back({ n, v }); }
};
Node xml_read(const std::u16string &text, bool mixed = false);      // nothing if it isn't well formed
std::u16string xml_text(const Node &root, bool declaration = true);
Node xml_copy(const Node &n);
std::u16string xml_trimmed(const std::u16string &t);
