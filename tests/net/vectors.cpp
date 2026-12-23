// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What the bridge computes, against the examples of its specifications. A program of the Mac's own.
#include <cstdio>
#include "../../bridges/net/hpack.hpp"
#include "../../bridges/net/ntlm.hpp"

static int failures, checks;
static std::string unhex(const char *t) {
    std::string o;
    for (; *t; t++) {
        if (*t == ' ') continue;
        unsigned v = 0;
        sscanf(t++, "%2x", &v);
        o += static_cast<char>(v);
    }
    return o;
}
static void same(const std::string &a, const std::string &b, const char *what) {
    checks++;
    if (a == b) return;
    failures++;
    printf("  %s:", what);
    for (unsigned char c : a) printf(" %02x", c);
    printf("\n");
}

// [MS-NLMP] 4.2.4.
static void ntlm() {
    using namespace net::ntlm;
    auto names = unhex("02 00 0c 00 44 00 6f 00 6d 00 61 00 69 00 6e 00 01 00 0c 00 53 00 65 00 72 00 76 00 65 00 72 00 00 00 00 00");
    auto a = answer(credentials(u"Domain\\User", u"Password"), unhex("0123456789abcdef"), unhex("aaaaaaaaaaaaaaaa"), 0, names);
    same(a.lm, unhex("86 c3 50 97 ac 9c ec 10 25 54 76 4a 57 cc cc 19 aa aa aa aa aa aa aa aa"), "LMv2 response");
    same(a.nt.substr(0, 16), unhex("68 cd 0a b8 51 e5 1c 96 aa bc 92 7b eb ef 6a 1c"), "NTLMv2 response");
    same(a.nt.substr(16), unhex("01 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 aa aa aa aa aa aa aa aa 00 00 00 00") + names + std::string(4, 0), "temp");
    std::string key(16, 0x55);
    same(rc4(a.session_key, key), unhex("c5 da d2 54 4f c9 79 90 94 ce 1c e9 0b c9 d0 3e"), "encrypted session key");
    same(sealing_key(key), unhex("59 f6 00 97 3c c4 96 0a 25 48 0a 7c 19 6e 4c 58"), "sealing key");
    same(signing_key(key), unhex("47 88 dc 86 1b 47 82 f3 5d 43 fd 98 fe 1a 2d 39"), "signing key");
}

// RFC 7541, C.4 and C.6: requests and answers of one connection each.
static void hpack() {
    using namespace net::hpack;
    auto all = [](Decoder &d, const char *block) {
        std::vector<Field> fields;
        std::string t;
        if (!d.decode(unhex(block), fields, 65536)) return std::string("no");
        for (auto &[k, v] : fields) t += k + "=" + v + ";";
        return t;
    };
    same(huffman("www.example.com"), unhex("f1e3 c2e5 f23a 6ba0 ab90 f4ff"), "Huffman's code");
    std::string every, back;
    for (int i = 0; i < 256; i++) every += static_cast<char>(i);
    same(unhuffman(huffman(every), back) ? back : "", every, "every byte in Huffman's code");
    same(unhuffman(unhex("ffffffff"), back) ? "yes" : "no", "no", "the end's code in a text");
    same(unhuffman(unhex("f1ff"), back) ? "yes" : "no", "no", "eight ones at a text's end");
    Decoder asked, said;
    const std::string where = ":method=GET;:scheme=http;:path=/;:authority=www.example.com;";
    same(all(asked, "8286 8441 8cf1 e3c2 e5f2 3a6b a0ab 90f4 ff"), where, "C.4.1");
    same(all(asked, "8286 84be 5886 a8eb 1064 9cbf"), where + "cache-control=no-cache;", "C.4.2");
    same(all(asked, "8287 85bf 4088 25a8 49e9 5ba9 7d7f 8925 a849 e95b b8e8 b4bf"), ":method=GET;:scheme=https;:path=/index.html;:authority=www.example.com;custom-key=custom-value;", "C.4.3");
    same(all(asked, "82 c5"), "no", "a place beyond the table");
    // With a table of 256 bytes, so that fields fall out of it.
    const char *first = "3fe1 0148 8264 0258 85ae c377 1a4b 6196 d07a be94 1054 d444 a820 0595 040b 8166 e082 a62d 1bff 6e91 9d29 ad17 1863 c78f 0b97 c8e9 ae82 ae43 d3";
    same(all(said, first), ":status=302;cache-control=private;date=Mon, 21 Oct 2013 20:13:21 GMT;location=https://www.example.com;", "C.6.1");
    same(all(said, "4883 640e ffc1 c0bf"), ":status=307;cache-control=private;date=Mon, 21 Oct 2013 20:13:21 GMT;location=https://www.example.com;", "C.6.2");
    same(all(said, "88c1 6196 d07a be94 1054 d444 a820 0595 040b 8166 e084 a62d 1bff c05a 839b d9ab 77ad 94e7 821d d7f2 e6c7 b335 dfdf cd5b 3960 d5af 2708 7f36 72c1 ab27 0fb5 291f 9587 3160 65c0 03ed 4ee5 b106 3d50 07"),
        ":status=200;cache-control=private;date=Mon, 21 Oct 2013 20:13:22 GMT;location=https://www.example.com;content-encoding=gzip;set-cookie=foo=ASDJKHQKBZXOQWEOPIUAXQWEOIU; max-age=3600; version=1;", "C.6.3");
    std::vector<Field> fields = { { ":method", "GET" }, { ":path", "/a?b" }, { "x-long", std::string(300, 'z') + "\xFF" }, { "cookie", "" }, { "accept-encoding", "gzip, deflate" } }, again;
    Decoder d;
    same(d.decode(encode(fields, true), again, 65536) && again == fields ? "yes" : "no", "yes", "our own fields");
}

int main() {
    ntlm();
    hpack();
    printf("done, %d checks, %d failed\n", checks, failures);
    return failures != 0;
}
