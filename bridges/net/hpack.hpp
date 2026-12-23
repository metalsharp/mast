// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// HPACK, the headers of HTTP/2, from RFC 7541.
#pragma once
#include <cstdint>
#include <deque>
#include <string>
#include <utility>
#include <vector>

namespace net::hpack {

using Field = std::pair<std::string, std::string>;
std::string huffman(const std::string &t);
bool unhuffman(const std::string &t, std::string &out);

// A block of fields. It leaves nothing in the server's table, and says of names and passwords that nobody on the way may
// either. `shrink`: the block begins with the table's new size, 0.
std::string encode(const std::vector<Field> &fields, bool shrink = false);

// One direction's table.
class Decoder {
public:
    // False: the connection can't go on. `most` is the size of the fields together.
    bool decode(const std::string &block, std::vector<Field> &out, size_t most);
private:
    std::deque<Field> table;                                    // the newest first
    size_t size = 0, room = 4096;
    void shrink(size_t to);
    bool at(uint64_t index, Field &out) const;
};

} // namespace net::hpack
