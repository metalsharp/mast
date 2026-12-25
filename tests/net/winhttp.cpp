// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// winhttp.dll against tests/net/server.py. The numbers and orders are those of Microsoft's documentation.
#include "check.h"
#include <winhttp.h>
#include <wincrypt.h>

#ifndef WINHTTP_OPTION_HTTP_PROTOCOL_REQUIRED
#define WINHTTP_OPTION_HTTP_PROTOCOL_REQUIRED 145
#endif
static const int POINTER_BITS = 8 * sizeof(void *);
static HINTERNET session;
static const wchar_t AGENT[] = L"Mast test/2.0";
static const wchar_t HERE[] = L"127.0.0.1";

struct Request {
    HINTERNET c, r;
    Request(const char *server, const wchar_t *verb, const std::string &path, HINTERNET s = nullptr, const wchar_t *host = HERE) {
        c = WinHttpConnect(s ? s : session, host, (INTERNET_PORT)ports[server], 0);
        r = WinHttpOpenRequest(c, verb, widen(path).c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, strcmp(server, "http") && strcmp(server, "silent") && strcmp(server, "closed") ? WINHTTP_FLAG_SECURE : 0);
    }
    ~Request() { WinHttpCloseHandle(r); WinHttpCloseHandle(c); }
    operator HINTERNET() const { return r; }
};
static BOOL go(HINTERNET r, const void *data = nullptr, DWORD n = 0) { return WinHttpSendRequest(r, nullptr, 0, (void *)data, n, n, 0) && WinHttpReceiveResponse(r, nullptr); }
static std::string read_all(HINTERNET r) {
    std::string all;
    DWORD n;
    while (WinHttpQueryDataAvailable(r, &n) && n) {
        std::string b(n, 0);
        DWORD got = 0;
        if (!WinHttpReadData(r, &b[0], n, &got) || !got) break;
        all.append(b, 0, got);
    }
    return all;
}
static std::string info(HINTERNET r, DWORD level, const wchar_t *name = nullptr, DWORD *index = nullptr) {
    wchar_t b[4096];
    DWORD n = sizeof b;
    if (!WinHttpQueryHeaders(r, level, name, b, &n, index)) return "error " + std::to_string(GetLastError());
    std::string t;
    for (DWORD i = 0; i < n / 2; i++) t += (char)b[i];
    return t;
}
static DWORD status(HINTERNET r) { DWORD v = 0, n = 4; return WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &v, &n, nullptr) ? v : 0; }
static bool set_number(HINTERNET h, DWORD option, DWORD v) { return WinHttpSetOption(h, option, &v, sizeof v); }
static DWORD number(HINTERNET h, DWORD option) { DWORD v = 0xDEAD, n = 4; return WinHttpQueryOption(h, option, &v, &n) ? v : 0xDEAD; }
static std::string get(const std::string &path, const char *server = "http") {
    Request r(server, L"GET", path);
    return go(r) ? std::to_string(status(r)) + " " + read_all(r) : "error " + std::to_string(GetLastError());
}

static void headers() {
    Request r("http", nullptr, "/plain");
    wchar_t b[256];
    DWORD n = sizeof b, index = 0;
    FAILS(WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE, nullptr, b, &n, nullptr), ERROR_WINHTTP_INCORRECT_HANDLE_STATE);
    FAILS(WinHttpReceiveResponse(r, nullptr), ERROR_WINHTTP_INCORRECT_HANDLE_STATE);
    FAILS(WinHttpReadData(r, b, 4, &n), ERROR_WINHTTP_INCORRECT_HANDLE_STATE);
    CHECK(go(r));
    SAYS(info(r, WINHTTP_QUERY_RAW_HEADERS_CRLF), "HTTP/1.1 200 All Right\r\ncontent-TYPE: text/plain\r\nX-One: 1\r\nSet-Cookie: a=1\r\nx-two: two\r\nX-One: 11\r\nSet-Cookie: b=2; path=/\r\nLast-Modified: Sun, 06 Nov 1994 08:49:37 GMT\r\nX-Number: 77\r\nContent-Length: 12\r\n\r\n");
    SAYS(info(r, WINHTTP_QUERY_STATUS_TEXT), "All Right");
    SAYS(info(r, WINHTTP_QUERY_CONTENT_TYPE), "text/plain");
    SAYS(info(r, WINHTTP_QUERY_CUSTOM, L"x-ONE", &index), "1");
    IS(index, 1);
    SAYS(info(r, WINHTTP_QUERY_CUSTOM, L"x-ONE", &index), "11");
    SAYS(info(r, WINHTTP_QUERY_CUSTOM, L"x-ONE", &index), "error 12150");
    SAYS(info(r, WINHTTP_QUERY_PASSPORT_CONFIG), "error 12150");
    n = 0;
    FAILS(WinHttpQueryHeaders(r, WINHTTP_QUERY_CONTENT_TYPE, nullptr, nullptr, &n, nullptr), ERROR_INSUFFICIENT_BUFFER);
    IS(n, 22);
    CHECK(WinHttpQueryHeaders(r, WINHTTP_QUERY_CONTENT_TYPE, nullptr, b, &n, nullptr));
    IS(n, 20);
    SYSTEMTIME t;
    n = sizeof t;
    CHECK(WinHttpQueryHeaders(r, WINHTTP_QUERY_LAST_MODIFIED | WINHTTP_QUERY_FLAG_SYSTEMTIME, nullptr, &t, &n, nullptr));
    IS(t.wYear * 100 + t.wSecond, 199437);
    n = sizeof b;
    CHECK(WinHttpQueryOption(r, WINHTTP_OPTION_URL, b, &n));
    SAYS(narrow(b), url("http", "/plain"));
    SAYS(read_all(r), "hello, world");
    CHECK(WinHttpReadData(r, b, sizeof b, &n));
    IS(n, 0);
    // The parsed forms, which mingw's library may not have.
    HMODULE dll = GetModuleHandleA("winhttp.dll");
    struct Pair { const wchar_t *name, *value; } *list = nullptr;
    auto query_ex = (DWORD(WINAPI *)(HINTERNET, DWORD, ULONGLONG, UINT, DWORD *, void *, void *, DWORD *, Pair **, DWORD *))GetProcAddress(dll, "WinHttpQueryHeadersEx");
    auto add_ex = (DWORD(WINAPI *)(HINTERNET, DWORD, ULONGLONG, ULONGLONG, DWORD, const Pair *))GetProcAddress(dll, "WinHttpAddRequestHeadersEx");
    DWORD count = 0;
    n = 0;
    IS(query_ex(r, WINHTTP_QUERY_RAW_HEADERS, 0, 0, nullptr, nullptr, nullptr, &n, &list, &count), ERROR_INSUFFICIENT_BUFFER);
    std::vector<uint64_t> room(n / 8 + 1);
    IS(query_ex(r, WINHTTP_QUERY_RAW_HEADERS, 0, 0, nullptr, nullptr, room.data(), &n, &list, &count), 0);
    IS(count, 9);
    if (count == 9) { SAYS(narrow(list[0].name), "content-TYPE"); SAYS(narrow(list[8].value), "12"); }
    IS(query_ex(r, WINHTTP_QUERY_STATUS_CODE, 0, 0, nullptr, nullptr, room.data(), &n, &list, &count), ERROR_INVALID_PARAMETER);
    Request q("http", L"GET", "/echo");
    Pair more[] = { { L"X-A", L"1" }, { L"X-B", L"2" } };
    IS(add_ex(q, WINHTTP_ADDREQ_FLAG_ADD, 1, 0, 2, more), 0);
    CHECK(go(q));
    CHECK(has(read_all(q), "\r\nX-A: 1\r\nX-B: 2\r\n"));
}

static void sending() {
    Request r("http", L"POST", "/echo?a=b c");
    CHECK(WinHttpAddRequestHeaders(r, L"X-First: 1\r\nX-Second: 2", (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD));
    CHECK(WinHttpAddRequestHeaders(r, L"X-First: one", (DWORD)-1, WINHTTP_ADDREQ_FLAG_REPLACE));
    CHECK(WinHttpAddRequestHeaders(r, L"X-Second: 3", (DWORD)-1, WINHTTP_ADDREQ_FLAG_COALESCE_WITH_SEMICOLON));
    FAILS(WinHttpAddRequestHeaders(r, L"X-First: 1", (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD_IF_NEW), ERROR_WINHTTP_HEADER_ALREADY_EXISTS);
    CHECK(WinHttpSendRequest(r, L"Content-Type: a/b", (DWORD)-1, (void *)"the ", 4, 8, 0));
    DWORD put = 0;
    CHECK(WinHttpWriteData(r, "body", 4, &put));
    IS(put, 4);
    CHECK(WinHttpReceiveResponse(r, nullptr));
    auto t = read_all(r);
    CHECK(t.rfind("POST /echo?a=b%20c HTTP/1.1\r\n", 0) == 0);
    CHECK(has(t, "\r\nX-First: one\r\nX-Second: 2; 3\r\nContent-Type: a/b\r\n"));
    CHECK(has(t, "\r\nUser-Agent: Mast test/2.0\r\n") && has(t, "\r\nConnection: Keep-Alive\r\n") && has(t, "\r\nContent-Length: 8\r\n") && has(t, "\r\n\r\nthe body"));
    CHECK(!has(t, "Accept"));
    // Raw and escaped paths.
    const wchar_t *kinds[] = { L"text/plain", L"a/b", nullptr };
    HINTERNET q = WinHttpOpenRequest(r.c, L"PATCH", L"/echo%20x?%20{y}", nullptr, L"http://from.test/", kinds, WINHTTP_FLAG_ESCAPE_DISABLE | WINHTTP_FLAG_REFRESH);
    DWORD n;
    CHECK(q);
    CHECK(go(q));
    IS(status(q), 404);
    CHECK(info(q, WINHTTP_QUERY_RAW_HEADERS_CRLF | WINHTTP_QUERY_FLAG_REQUEST_HEADERS).rfind("PATCH /echo%20x?%20{y} HTTP/1.1\r\nAccept: text/plain, a/b\r\nReferer: http://from.test/\r\nPragma: no-cache\r\nCache-Control: no-cache\r\n", 0) == 0);
    WinHttpCloseHandle(q);
    // A big body in pieces, and one in chunks of the program's own.
    Request big("http", L"PUT", "/count");
    std::string all(5000000, 0);
    for (size_t i = 0; i < all.size(); i++) all[i] = (char)big_byte(i);
    CHECK(WinHttpSendRequest(big, nullptr, 0, nullptr, 0, (DWORD)all.size(), 0));
    for (size_t at = 0; at < all.size(); at += n) if (!WinHttpWriteData(big, &all[at], (DWORD)std::min<size_t>(300001, all.size() - at), &n)) { CHECK(!"written"); break; }
    CHECK(WinHttpReceiveResponse(big, nullptr));
    SAYS(read_all(big), "5000000 1");
    Request own("http", L"POST", "/echo");
    CHECK(WinHttpSendRequest(own, L"Transfer-Encoding: chunked", (DWORD)-1, nullptr, 0, 0, 0));
    CHECK(WinHttpWriteData(own, "3\r\nabc\r\n0\r\n\r\n", 13, &n));
    CHECK(WinHttpReceiveResponse(own, nullptr));
    CHECK(has(read_all(own), "\r\n\r\nabc"));
}

static void bodies() {
    SAYS(get("/chunked"), "200 hello, world");
    SAYS(get("/open"), "200 until the end");
    SAYS(get("/early"), "200 late");
    SAYS(get("/status/204"), "204 ");
    SAYS(get("/nothing"), "error 12030");
    SAYS(get("/garbage"), "error 12152");
    SAYS(get("/long-head"), "error 12182");
    Request l("http", L"GET", "/long-head");
    CHECK(set_number(l, WINHTTP_OPTION_MAX_RESPONSE_HEADER_SIZE, 200000));
    CHECK(go(l));
    SAYS(read_all(l), "long");
    // ReadData fills its buffer, ReadDataEx gives what there is.
    Request a("http", L"GET", "/slow-body?300"), b("http", L"GET", "/slow-body?300");
    char t[32] = {};
    DWORD n = 0;
    CHECK(go(a));
    CHECK(WinHttpReadData(a, t, sizeof t, &n));
    SAYS(std::string(t, n), "firstfinal");
    auto read_ex = (DWORD(WINAPI *)(HINTERNET, void *, DWORD, DWORD *, ULONGLONG, DWORD, void *))GetProcAddress(GetModuleHandleA("winhttp.dll"), "WinHttpReadDataEx");
    CHECK(go(b));
    IS(read_ex(b, t, sizeof t, &n, 0, 0, nullptr), 0);
    SAYS(std::string(t, n), "first");
    IS(read_ex(b, t, sizeof t, &n, 1, 0, nullptr), 0);
    SAYS(std::string(t, n), "final");
    Request s("http", L"GET", "/short");
    CHECK(go(s));
    BOOL good = WinHttpReadData(s, t, sizeof t, &n);
    CHECK(!good || n == 5);
    if (good) FAILS(WinHttpReadData(s, t, sizeof t, &n), ERROR_WINHTTP_CONNECTION_ERROR);
    std::string plain;
    for (int i = 0; i < 1000; i++) plain += "squeezed ";
    for (const char *path : { "/gzip", "/deflate" }) {
        Request z("http", L"GET", path);
        CHECK(set_number(z, WINHTTP_OPTION_DECOMPRESSION, WINHTTP_DECOMPRESSION_FLAG_ALL));
        CHECK(go(z));
        SAYS(read_all(z), plain);
        CHECK(info(z, WINHTTP_QUERY_CONTENT_ENCODING) == path + 1);
        if (path[1] == 'g') SAYS(info(z, WINHTTP_QUERY_CUSTOM, L"X-Asked"), "gzip, deflate");
    }
    Request z("http", L"GET", "/gzip");
    CHECK(go(z));
    CHECK(read_all(z).size() < 500);
}

// Memory stays bounded while a body that nobody reads waits, and a big one goes through.
static void big() {
    Request r("http", L"GET", "/big?200000000");
    get("/sent");
    CHECK(go(r));
    Sleep(500);
    auto sent = atoi(get("/sent").c_str() + 4);
    printf("  %d bytes of 200000000 were sent before anything was read\n", sent);
    CHECK(sent < 20000000);
    std::vector<unsigned char> b(1 << 20);
    uint64_t at = 0;
    bool good = true;
    DWORD n;
    while (WinHttpReadData(r, b.data(), (DWORD)b.size(), &n) && n) { for (DWORD i = 0; i < n; i += 997) good &= b[i] == big_byte(at + i); at += n; }
    IS(at, 200000000);
    CHECK(good);
}

static void redirects() {
    Request r("http", L"GET", "/redirect/10");
    CHECK(go(r));
    IS(status(r), 200);
    SAYS(get("/redirect/11"), "error 12156");
    Request few("http", L"GET", "/redirect/2");
    CHECK(set_number(few, WINHTTP_OPTION_MAX_HTTP_AUTOMATIC_REDIRECTS, 1));
    FAILS(go(few), ERROR_WINHTTP_REDIRECT_FAILED);
    for (DWORD option : { (DWORD)WINHTTP_OPTION_REDIRECT_POLICY, (DWORD)WINHTTP_OPTION_DISABLE_FEATURE }) {
        Request q("http", L"GET", "/redirect/2");
        CHECK(set_number(q, option, option == WINHTTP_OPTION_REDIRECT_POLICY ? WINHTTP_OPTION_REDIRECT_POLICY_NEVER : WINHTTP_DISABLE_REDIRECTS));
        CHECK(go(q));
        IS(status(q), 302);
        SAYS(info(q, WINHTTP_QUERY_LOCATION), "/redirect/1");
        SAYS(read_all(q), "moved");
    }
    for (int code : { 302, 307 }) {
        Request p("http", L"POST", "/to?" + std::to_string(code) + ",/echo");
        CHECK(go(p, "data", 4));
        CHECK(read_all(p).rfind(code == 307 ? "POST /echo " : "GET /echo ", 0) == 0);
    }
    // A body that was written in pieces can't be sent again by the library.
    Request p("http", L"POST", "/to?307,/echo");
    DWORD n;
    CHECK(WinHttpSendRequest(p, nullptr, 0, nullptr, 0, 4, 0));
    CHECK(WinHttpWriteData(p, "data", 4, &n));
    FAILS(WinHttpReceiveResponse(p, nullptr), ERROR_WINHTTP_RESEND_REQUEST);
}

static void logins() {
    Request r("http", L"GET", "/digest");
    DWORD supported, first, target;
    CHECK(go(r));
    IS(status(r), 401);
    CHECK(WinHttpQueryAuthSchemes(r, &supported, &first, &target));
    IS(supported, WINHTTP_AUTH_SCHEME_DIGEST);
    IS(first, WINHTTP_AUTH_SCHEME_DIGEST);
    IS(target, WINHTTP_AUTH_TARGET_SERVER);
    CHECK(WinHttpSetCredentials(r, target, first, L"user", L"secret", nullptr));
    CHECK(go(r));
    IS(status(r), 200);
    CHECK(go(r));                                               // they were for one send alone
    IS(status(r), 401);
    Request b("http", L"GET", "/basic");
    CHECK(WinHttpSetCredentials(b, WINHTTP_AUTH_TARGET_SERVER, WINHTTP_AUTH_SCHEME_BASIC, L"user", L"secret", nullptr));
    CHECK(go(b));
    IS(status(b), 200);
    Request o("http", L"GET", "/basic");
    CHECK(WinHttpSetOption(o, WINHTTP_OPTION_USERNAME, (void *)L"user", 4));
    CHECK(WinHttpSetOption(o, WINHTTP_OPTION_PASSWORD, (void *)L"secret", 6));
    CHECK(go(o));
    IS(status(o), 200);
    Request n("http", L"GET", "/ntlm");
    CHECK(go(n));
    CHECK(WinHttpQueryAuthSchemes(n, &supported, &first, &target));
    IS(supported, WINHTTP_AUTH_SCHEME_NEGOTIATE | WINHTTP_AUTH_SCHEME_NTLM);
    IS(first, WINHTTP_AUTH_SCHEME_NEGOTIATE);
    FAILS(WinHttpSetCredentials(n, 0, 3, L"user", L"secret", nullptr), ERROR_INVALID_PARAMETER);
}

// NTLM and Negotiate, whose server is strict (ntlm.py). A login holds for its connection.
static std::string user_is(const char *server, const std::string &path, DWORD scheme, const wchar_t *user, const wchar_t *pass, const wchar_t *verb = L"GET", const std::string &body = "") {
    Request r(server, verb, path);
    if (strcmp(server, "http")) set_number(r, WINHTTP_OPTION_SECURITY_FLAGS, SECURITY_FLAG_IGNORE_UNKNOWN_CA);
    if (scheme) CHECK(WinHttpSetCredentials(r, WINHTTP_AUTH_TARGET_SERVER, scheme, user, pass, nullptr));
    return go(r, body.data(), (DWORD)body.size()) ? std::to_string(status(r)) + " " + read_all(r) : "error " + std::to_string(GetLastError());
}
static void strong_logins() {
    const wchar_t *USER_ = L"TESTS\\j\xF6rg", *PASS = L"P\xE4ssword 1";
    const std::string IN_ = "200 TESTS\\j\xC3\xB6rg ";
    const DWORD NTLM_ = WINHTTP_AUTH_SCHEME_NTLM, NEGOTIATE_ = WINHTTP_AUTH_SCHEME_NEGOTIATE;
    auto in = [&](const std::string &t) { SAYS(t.substr(0, IN_.size()), IN_); return atoi(t.c_str() + std::min(t.size(), IN_.size())); };
    for (const char *server : { "http", "good" }) {
        in(user_is(server, "/ntlm", NTLM_, USER_, PASS));
        in(user_is(server, "/ntlm", NEGOTIATE_, USER_, PASS));
        in(user_is(server, "/ntlm/only", NTLM_, USER_, PASS));
        in(user_is(server, "/ntlm/old", NTLM_, USER_, PASS));
        in(user_is(server, "/ntlm/negotiate", NEGOTIATE_, USER_, PASS));
        in(user_is(server, "/ntlm/close", NTLM_, USER_, PASS));
        SAYS(user_is(server, "/ntlm", 0, nullptr, nullptr), "401 out");      // not on another's connection
        SAYS(user_is(server, "/ntlm", NTLM_, USER_, L"wrong"), "401 out: password");
        SAYS(user_is(server, "/ntlm", NEGOTIATE_, USER_, L"wrong"), "401 out: password");
        SAYS(user_is(server, "/ntlm", NTLM_, nullptr, nullptr), "401 out");  // and never the Mac's user
        SAYS(user_is(server, "/ntlm/only", NEGOTIATE_, USER_, PASS), "401 out");
        // The connection stays logged in for the same name.
        int one = in(user_is(server, "/ntlm", NTLM_, USER_, PASS));
        IS(in(user_is(server, "/ntlm", NTLM_, USER_, PASS)), one);
        SAYS(user_is(server, "/ntlm/away", NTLM_, USER_, PASS).substr(0, 13), "200 GET /echo");
    }
    SAYS(user_is("http", "/ntlm?any", NTLM_, L"j\xF6rg@tests.test", PASS).substr(0, 20), "200 j\xC3\xB6rg@tests.test");
    // Bodies come whole, whether they are given at once or in parts, and any scheme will do by options.
    std::string big(300000, 'b');
    auto t = user_is("http", "/ntlm", NTLM_, USER_, PASS, L"POST", "the body");
    in(t);
    CHECK(has(t, " 8 the body"));
    CHECK(has(user_is("http", "/ntlm/negotiate", NEGOTIATE_, USER_, PASS, L"POST", big), " 300000 bbb"));
    {
        Request r("http", L"POST", "/ntlm/close");
        CHECK(WinHttpSetOption(r, WINHTTP_OPTION_USERNAME, (void *)USER_, (DWORD)wcslen(USER_)));
        CHECK(WinHttpSetOption(r, WINHTTP_OPTION_PASSWORD, (void *)PASS, (DWORD)wcslen(PASS)));
        BOOL done = FALSE;
        int times = 0;
        for (; !done && times < 5; times++) {
            CHECK(WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 9, 0));
            for (const char *part : { "one ", "two ", "3" }) { DWORD put; CHECK(WinHttpWriteData(r, part, (DWORD)strlen(part), &put)); }
            done = WinHttpReceiveResponse(r, nullptr);
            if (!done) IS(GetLastError(), ERROR_WINHTTP_RESEND_REQUEST);
        }
        CHECK(done);
        IS(times, 2);
        CHECK(has(read_all(r), " 9 one two 3"));
    }
    // The name that a login was for.
    for (DWORD with_port : { 0, 1 }) {
        Request r("http", L"GET", "/ntlm?any");
        wchar_t b[64];
        DWORD n = sizeof b;
        FAILS(WinHttpQueryOption(r, WINHTTP_OPTION_SERVER_SPN_USED, b, &n), ERROR_WINHTTP_INCORRECT_HANDLE_STATE);
        CHECK(set_number(r, WINHTTP_OPTION_SPN, with_port));
        CHECK(WinHttpSetCredentials(r, WINHTTP_AUTH_TARGET_SERVER, NTLM_, L"nobody", L"", nullptr));
        CHECK(go(r));
        IS(status(r), 401);
        CHECK(WinHttpQueryOption(r, WINHTTP_OPTION_SERVER_SPN_USED, b, &n));
        SAYS(narrow(b), "HTTP/127.0.0.1" + (with_port ? ":" + std::to_string(ports["http"]) : ""));
    }
    // At a proxy, for a request that it answers itself and for a connection through it.
    for (const char *server : { "http", "good" }) for (DWORD scheme : { NTLM_, NEGOTIATE_ }) for (bool right : { true, false }) {
        auto name = L"127.0.0.1:" + std::to_wstring(ports["strong"]);
        HINTERNET s = WinHttpOpen(AGENT, WINHTTP_ACCESS_TYPE_NAMED_PROXY, name.c_str(), nullptr, 0);
        {
            Request r(server, L"GET", "/plain", s, L"named.test");
            if (strcmp(server, "http")) set_number(r, WINHTTP_OPTION_SECURITY_FLAGS, SECURITY_FLAG_IGNORE_UNKNOWN_CA | SECURITY_FLAG_IGNORE_CERT_CN_INVALID);
            CHECK(go(r));
            IS(status(r), 407);
            CHECK(WinHttpSetCredentials(r, WINHTTP_AUTH_TARGET_PROXY, scheme, USER_, right ? PASS : L"wrong", nullptr));
            CHECK(go(r));
            IS(status(r), right ? 200 : 407);
            CHECK(!right || has(read_all(r), strcmp(server, "http") ? "hello, world" : "GET http://named.test:"));
        }
        WinHttpCloseHandle(s);
    }
}

// The program's own certificates.
static std::string known_as(const char *server, PCCERT_CONTEXT c, DWORD protocols, bool none = false) {
    Request r(server, L"GET", "/who");
    set_number(r, WINHTTP_OPTION_SECURITY_FLAGS, SECURITY_FLAG_IGNORE_UNKNOWN_CA);
    if (protocols) CHECK(set_number(r.r, WINHTTP_OPTION_SECURE_PROTOCOLS, protocols));
    if (c) CHECK(WinHttpSetOption(r, WINHTTP_OPTION_CLIENT_CERT_CONTEXT, (void *)c, sizeof *c));
    if (none) CHECK(WinHttpSetOption(r, WINHTTP_OPTION_CLIENT_CERT_CONTEXT, WINHTTP_NO_CLIENT_CERT_CONTEXT, 0));
    return go(r) ? read_all(r) : "error " + std::to_string(GetLastError());
}
static void identities() {
    PCCERT_CONTEXT client = own_certificate("client"), curve = own_certificate("curve"), stranger = own_certificate("stranger");
    if (!client || !curve || !stranger) return;
    {
        const DWORD v = 0x800;
        const std::string tls = " TLSv1.2";
        for (const char *server : { "demands", "asks" }) {
            SAYS(known_as(server, client, v), "client" + tls);
            SAYS(known_as(server, curve, v), "curve" + tls);
            SAYS(known_as(server, client, v), "client" + tls);
            SAYS(known_as(server, nullptr, v), "error 12044");
        }
        SAYS(known_as("asks", nullptr, v, true), "nobody" + tls);
        SAYS(known_as("asks", nullptr, v), "error 12044");      // not on the connection of who said it had none
        SAYS(known_as("demands", nullptr, v, true), "error 12044");
        SAYS(known_as("good", client, v), "nobody" + tls);      // which doesn't ask
        CHECK(known_as("demands", stranger, v).rfind("error", 0) == 0);
    }
    // TLS 1.3, where the server's refusal comes after the handshake: a server of openssl's.
    CHECK(has(known_as("newest", client, 0x2000), "CN=client"));
    CHECK(has(known_as("newest", curve, 0x2000), "CN=curve"));
    CHECK(has(known_as("newest", client, 0), "TLSv1.3"));
    SAYS(known_as("newest", nullptr, 0x2000), "error 12044");
    SAYS(known_as("newest", nullptr, 0x2000, true), "error 12044");
    // A certificate alone.
    PCCERT_CONTEXT bare = CertCreateCertificateContext(X509_ASN_ENCODING, client->pbCertEncoded, client->cbCertEncoded);
    SAYS(known_as("asks", bare, 0), "error 12185");
    CertFreeCertificateContext(bare);
    // The error, then the authorities that the server names, the certificate, and the request once more.
    Request r("newest", L"GET", "/who");
    set_number(r, WINHTTP_OPTION_SECURITY_FLAGS, SECURITY_FLAG_IGNORE_UNKNOWN_CA);
    CHECK(set_number(r.r, WINHTTP_OPTION_SECURE_PROTOCOLS, 0x800));     // openssl names none in TLS 1.3
    struct Issuers { CERT_NAME_BLOB *names; DWORD count; } *list = nullptr;
    DWORD n = sizeof list;
    FAILS(WinHttpQueryOption(r, WINHTTP_OPTION_CLIENT_CERT_ISSUER_LIST, &list, &n), ERROR_WINHTTP_INCORRECT_HANDLE_STATE);
    FAILS(go(r), ERROR_WINHTTP_CLIENT_AUTH_CERT_NEEDED);
    n = 0;
    FAILS(WinHttpQueryOption(r, WINHTTP_OPTION_CLIENT_CERT_ISSUER_LIST, nullptr, &n), ERROR_INSUFFICIENT_BUFFER);
    IS(n, sizeof list);
    CHECK(WinHttpQueryOption(r, WINHTTP_OPTION_CLIENT_CERT_ISSUER_LIST, &list, &n));
    if (list) {
        IS(list->count, 1);
        CHECK(list->count && CertCompareCertificateName(X509_ASN_ENCODING, list->names, &client->pCertInfo->Issuer));
        GlobalFree(list);
    }
    FAILS(WinHttpSetOption(r, WINHTTP_OPTION_CLIENT_CERT_CONTEXT, (void *)client, 7), ERROR_INVALID_PARAMETER);
    CHECK(WinHttpSetOption(r, WINHTTP_OPTION_CLIENT_CERT_CONTEXT, (void *)client, sizeof *client));
    CertFreeCertificateContext(client);
    CertFreeCertificateContext(curve);
    CertFreeCertificateContext(stranger);
    CHECK(go(r));
    CHECK(has(read_all(r), "client"));
}

// HTTP/2, whose server is http2.py.
static HINTERNET two(const std::string &path, const wchar_t *verb = L"GET", const char *server = "two", DWORD protocols = 1, HINTERNET s = nullptr) {
    HINTERNET c = WinHttpConnect(s ? s : session, HERE, (INTERNET_PORT)ports[server], 0), r = WinHttpOpenRequest(c, verb, widen(path).c_str(), nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE);
    WinHttpCloseHandle(c);
    set_number(r, WINHTTP_OPTION_SECURITY_FLAGS, SECURITY_FLAG_IGNORE_UNKNOWN_CA);
    CHECK(set_number(r, WINHTTP_OPTION_ENABLE_HTTP_PROTOCOL, protocols));
    return r;
}
static std::string said(HINTERNET r, const std::string &body = "") {
    auto t = go(r, body.data(), (DWORD)body.size()) ? std::to_string(status(r)) + " " + read_all(r) : "error " + std::to_string(GetLastError());
    WinHttpCloseHandle(r);
    return t;
}
static std::string counted(const std::string &what) { return get("/counted?" + what); }
static DWORD WINAPI said_there(void *p) { auto *t = (std::pair<HINTERNET, std::string> *)p; t->second = said(t->first); return 0; }
static void http2() {
    HINTERNET r = two("/plain");
    IS(number(r, WINHTTP_OPTION_HTTP_PROTOCOL_USED), 0);
    CHECK(go(r));
    IS(number(r, WINHTTP_OPTION_HTTP_PROTOCOL_USED), WINHTTP_PROTOCOL_FLAG_HTTP2);
    SAYS(info(r, WINHTTP_QUERY_RAW_HEADERS_CRLF), "HTTP/2.0 200\r\ncontent-length: 12\r\ncontent-type: text/plain\r\nx-one: 1\r\nset-cookie: two=2\r\nx-one: 11\r\n\r\n");
    SAYS(read_all(r), "hello, world");
    WinHttpCloseHandle(r);
    // Only for who asks for it, of a server that speaks it.
    r = two("/plain", L"GET", "two", 0);
    CHECK(go(r));
    IS(number(r, WINHTTP_OPTION_HTTP_PROTOCOL_USED), 0);
    CHECK(info(r, WINHTTP_QUERY_RAW_HEADERS_CRLF).rfind("HTTP/1.1 ", 0) == 0);
    WinHttpCloseHandle(r);
    r = two("/plain", L"GET", "good");
    CHECK(go(r));
    IS(number(r, WINHTTP_OPTION_HTTP_PROTOCOL_USED), 0);
    WinHttpCloseHandle(r);
    r = two("/plain", L"GET", "good");
    CHECK(set_number(r, WINHTTP_OPTION_HTTP_PROTOCOL_REQUIRED, 1));
    SAYS(said(r), "error 12190");
    r = two("/plain");
    CHECK(set_number(r, WINHTTP_OPTION_HTTP_PROTOCOL_REQUIRED, 1));
    SAYS(said(r), "200 hello, world");
    r = two("/plain");
    FAILS(set_number(r, WINHTTP_OPTION_ENABLE_HTTP_PROTOCOL, 8), ERROR_INVALID_PARAMETER);
    FAILS(set_number(session, WINHTTP_OPTION_HTTP2_KEEPALIVE, 100), ERROR_INVALID_PARAMETER);
    WinHttpCloseHandle(r);
    // What is sent.
    r = two("/echo?a=b c", L"POST");
    CHECK(WinHttpAddRequestHeaders(r, L"X-First: One\r\nConnection: X-First\r\nTE: gzip", (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD));
    auto t = said(r, "the body");
    CHECK(has(t, ":method: POST\n:scheme: https\n:authority: 127.0.0.1:" + std::to_string(ports["two"]) + "\n:path: /echo?a=b%20c\nx-first: One\n"));
    if (!(has(t, "\nuser-agent: Mast test/2.0\n") && has(t, "\ncontent-length: 8\n") && has(t, "\ncookie: ") && has(t, "two=2") && has(t, "\n\nthe body") && !has(t, "\nte:"))) SAYS(t, "the request's fields");
    // The same connection for all of these, and only one.
    auto number_of = [](const char *path = "/number") { return said(two(path)); };
    auto same = number_of();
    SAYS(number_of(), same);
    SAYS(said(two("/status?204")), "204 ");
    SAYS(said(two("/status?404")), "404 ");
    SAYS(said(two("/plain", L"HEAD")), "200 ");
    SAYS(said(two("/to?/plain")), "200 hello, world");
    SAYS(said(two("/frames")), "200 one two");
    SAYS(said(two("/later")), "200 done");
    SAYS(said(two("/longer")), "200 done");
    r = two("/longer");
    CHECK(set_number(r, WINHTTP_OPTION_REQUIRE_STREAM_END, 1));
    SAYS(said(r), "200 done, and more");
    r = two("/frames");
    CHECK(go(r));
    IS(info(r, WINHTTP_QUERY_CUSTOM, L"x-end") == "yes", 1);
    WinHttpCloseHandle(r);
    SAYS(number_of(), same);
    // Bodies beyond every window, both ways, given at once, in parts, and in chunks for HTTP/1.1.
    std::string big(3000000, 0);
    for (size_t i = 0; i < big.size(); i++) big[i] = (char)big_byte(i);
    SAYS(said(two("/count", L"POST"), big), "200 3000000 1");
    SAYS(said(two("/count", L"POST", "tight"), big.substr(0, 100000)), "error 12044");
    for (const char *server : { "two", "tight" }) {
        r = two("/count", L"PUT", server);
        CHECK(WinHttpSetOption(r, WINHTTP_OPTION_CLIENT_CERT_CONTEXT, WINHTTP_NO_CLIENT_CERT_CONTEXT, 0));
        CHECK(WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 200000, 0));
        DWORD put;
        for (size_t at = 0; at < 200000; at += put) if (!WinHttpWriteData(r, &big[at], (DWORD)std::min<size_t>(33333, 200000 - at), &put)) { CHECK(!"written"); break; }
        CHECK(WinHttpReceiveResponse(r, nullptr));
        SAYS(read_all(r), "200000 1");
        WinHttpCloseHandle(r);
    }
    r = two("/echo", L"POST");
    CHECK(WinHttpSendRequest(r, L"Transfer-Encoding: chunked", (DWORD)-1, nullptr, 0, 0, 0));
    DWORD put, n;
    for (const char *part : { "3\r", "\nabc\r\n2;x=y\r\nd", "e\r\n0\r\n", "\r\n" }) CHECK(WinHttpWriteData(r, part, (DWORD)strlen(part), &put));
    CHECK(WinHttpReceiveResponse(r, nullptr));
    t = read_all(r);
    CHECK(has(t, "\n\nabcde") && !has(t, "chunked"));
    WinHttpCloseHandle(r);
    t = said(two("/big?20000000"));
    CHECK(t.size() == 20000004);
    bool good = true;
    for (size_t i = 0; i + 4 < t.size(); i++) good = good && (unsigned char)t[i + 4] == big_byte(i % (256 * 251));
    CHECK(good);
    // An answer that doesn't wait for the body.
    SAYS(said(two("/early", L"POST"), big), "200 enough");
    // One that nobody reads doesn't hold the others, and is given up when its handle goes.
    counted("h2+reset+8");
    r = two("/big?100000000");
    CHECK(go(r));
    SAYS(number_of(), same);
    WinHttpCloseHandle(r);
    for (int i = 0; i < 100 && (t = counted("h2+reset+8")) == "200 0"; i++) Sleep(20);
    SAYS(t, "200 1");
    SAYS(number_of(), same);
    // Three at once on one connection.
    auto meet = [&](const char *name, const char *server, DWORD queue_off = 0) {
        std::pair<HINTERNET, std::string> all[3];
        HANDLE threads[3];
        for (int i = 0; i < 3; i++) {
            all[i].first = two("/" + std::string(name) + std::to_string(i + 1), L"GET", server);
            if (queue_off) CHECK(set_number(all[i].first, WINHTTP_OPTION_DISABLE_STREAM_QUEUE, 1));
            threads[i] = CreateThread(nullptr, 0, said_there, &all[i], 0, nullptr);
        }
        std::string t;
        for (int i = 0; i < 3; i++) { WaitForSingleObject(threads[i], INFINITE); CloseHandle(threads[i]); t += all[i].second + ";"; }
        return t;
    };
    SAYS(meet("meet/a?", "two"), "200 1 of 3;200 2 of 3;200 3 of 3;");
    SAYS(number_of(), same);
    // Where the server lets only one go on, the others wait, or get connections of their own.
    auto first = said(two("/number", L"GET", "few"));
    SAYS(meet("slowly?10", "few"), first + ";" + first + ";" + first + ";");
    SAYS(counted("h2+too+many"), "200 0");
    CHECK(meet("slowly?20", "few", 1) != first + ";" + first + ";" + first + ";");
    SAYS(counted("h2+too+many"), "200 0");
    SAYS(counted("h2+too+much"), "200 0");
    // What a server ends, and what it wants otherwise.
    r = two("/reset?11");
    FAILS(go(r), ERROR_WINHTTP_CONNECTION_ERROR + 1);
    IS(number(r, WINHTTP_OPTION_STREAM_ERROR_CODE), 11);
    WinHttpCloseHandle(r);
    r = two("/half");
    CHECK(go(r));
    char b[64];
    CHECK(WinHttpReadData(r, b, 4, &n) && n == 4);
    CHECK(!WinHttpReadData(r, b, 4, &n));
    WinHttpCloseHandle(r);
    SAYS(number_of(), same);
    SAYS(said(two("/refused?w" + std::to_string(sizeof b + POINTER_BITS), L"POST"), "again"), "200 at last again");
    SAYS(said(two("/goaway?w" + std::to_string(POINTER_BITS))), "200 elsewhere");
    r = two("/older");
    CHECK(go(r));
    IS(number(r, WINHTTP_OPTION_HTTP_PROTOCOL_USED), 0);
    CHECK(info(r, WINHTTP_QUERY_VERSION) == "HTTP/1.1");
    WinHttpCloseHandle(r);
    // NTLM is for a connection of its own.
    r = two("/ntlm", L"POST");
    CHECK(WinHttpSetCredentials(r, WINHTTP_AUTH_TARGET_SERVER, WINHTTP_AUTH_SCHEME_NTLM, L"TESTS\\J\xF6rg", L"P\xE4ssword 1", nullptr));
    t = said(r, "body");
    CHECK(t.rfind("200 TESTS", 0) == 0 && has(t, "body"));
    // Wrong answers end the stream or the connection, and nothing of them gets through.
    for (const char *what : { "early", "case", "lines", "name", "nothing", "late", "pseudo" }) SAYS(said(two("/wrong/" + std::string(what))), "error 12152");
    auto now = number_of();
    SAYS(number_of(), now);
    counted("h2+goaway+1");
    for (const char *what : { "push", "idle", "between", "size", "table", "huffman" }) { SAYS(said(two("/wrong/" + std::string(what))), "error 12152"); CHECK(number_of() != now); now = number_of(); }
    for (int i = 0; i < 50 && (t = counted("h2+goaway+1")) == "200 0"; i++) Sleep(20);
    CHECK(t != "200 0");
    // Through a proxy, and with a certificate of the program's.
    auto proxy = L"127.0.0.1:" + std::to_wstring(ports["proxy"]);
    HINTERNET s = WinHttpOpen(AGENT, WINHTTP_ACCESS_TYPE_NAMED_PROXY, proxy.c_str(), nullptr, 0);
    r = two("/plain", L"GET", "two", 1, s);
    CHECK(go(r));
    IS(number(r, WINHTTP_OPTION_HTTP_PROTOCOL_USED), 1);
    WinHttpCloseHandle(r);
    CHECK(set_number(s, WINHTTP_OPTION_ENABLE_HTTP2_PLUS_CLIENT_CERT, 1));
    if (PCCERT_CONTEXT c = own_certificate("client")) {
        for (HINTERNET one : { s, session }) {
            r = two("/plain", L"GET", one == s ? "tight" : "two", 1, one);
            CHECK(WinHttpSetOption(r, WINHTTP_OPTION_CLIENT_CERT_CONTEXT, (void *)c, sizeof *c));
            CHECK(go(r));
            IS(number(r, WINHTTP_OPTION_HTTP_PROTOCOL_USED), one == s);
            WinHttpCloseHandle(r);
        }
        CertFreeCertificateContext(c);
    }
    WinHttpCloseHandle(s);
}

static void cookies() {
    HINTERNET s = WinHttpOpen(AGENT, WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0);
    { Request r("http", L"GET", "/cookies/set", s); CHECK(go(r)); }
    { Request r("http", L"GET", "/cookies", s); CHECK(go(r)); auto t = read_all(r); CHECK(has(t, "session=s1") && has(t, "hidden=h1") && !has(t, "safe")); }
    { Request r("http", L"GET", "/cookies", s); CHECK(set_number(r, WINHTTP_OPTION_DISABLE_FEATURE, WINHTTP_DISABLE_COOKIES)); CHECK(go(r)); SAYS(read_all(r), "none"); }
    WinHttpCloseHandle(s);
    s = WinHttpOpen(AGENT, WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0);
    { Request r("http", L"GET", "/cookies", s); CHECK(go(r)); SAYS(read_all(r), "none"); }       // each session has its own
    WinHttpCloseHandle(s);
}

static DWORD insecure;
static void CALLBACK on_insecure(HINTERNET, DWORD_PTR, DWORD status, void *info, DWORD) { if (status == WINHTTP_CALLBACK_STATUS_SECURE_FAILURE) insecure = *(DWORD *)info; }
static std::string secure(const char *server, DWORD ignore) {
    Request r(server, L"GET", "/plain");
    if (ignore) CHECK(set_number(r, WINHTTP_OPTION_SECURITY_FLAGS, ignore));
    insecure = 0;
    WinHttpSetStatusCallback(r, on_insecure, WINHTTP_CALLBACK_FLAG_SECURE_FAILURE, 0);
    if (!go(r)) return "error " + std::to_string(GetLastError()) + " " + std::to_string(insecure);
    CHECK(number(r, WINHTTP_OPTION_SECURITY_FLAGS) & SECURITY_FLAG_SECURE);
    CHECK(number(r, WINHTTP_OPTION_SECURITY_KEY_BITNESS) >= 128);
    PCCERT_CONTEXT c = nullptr;
    DWORD n = sizeof c;
    char name[64] = {};
    CHECK(WinHttpQueryOption(r, WINHTTP_OPTION_SERVER_CERT_CONTEXT, &c, &n));
    if (c) { CHECK(c->cbCertEncoded > 300); CHECK(CertGetNameStringA(c, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, nullptr, name, sizeof name)); SAYS(name, server); CertFreeCertificateContext(c); }
    WINHTTP_CERTIFICATE_INFO i = {};
    n = sizeof i;
    CHECK(WinHttpQueryOption(r, WINHTTP_OPTION_SECURITY_CERTIFICATE_STRUCT, &i, &n));
    CHECK(has(narrow(i.lpszSubjectInfo), server));
    LocalFree(i.lpszSubjectInfo); LocalFree(i.lpszIssuerInfo);
    return read_all(r);
}
static void certificates() {
    const DWORD CA = SECURITY_FLAG_IGNORE_UNKNOWN_CA, CN = SECURITY_FLAG_IGNORE_CERT_CN_INVALID, DATE = SECURITY_FLAG_IGNORE_CERT_DATE_INVALID;
    SAYS(secure("good", 0), "error 12175 " + std::to_string(WINHTTP_CALLBACK_STATUS_FLAG_INVALID_CA));
    SAYS(secure("good", CA), "hello, world");
    SAYS(secure("good", 0).substr(0, 11), "error 12175");
    SAYS(secure("other", CA), "error 12175 " + std::to_string(WINHTTP_CALLBACK_STATUS_FLAG_CERT_CN_INVALID));
    SAYS(secure("other", CA | CN), "hello, world");
    SAYS(secure("expired", CA), "error 12175 " + std::to_string(WINHTTP_CALLBACK_STATUS_FLAG_CERT_DATE_INVALID));
    SAYS(secure("expired", CA | DATE), "hello, world");
    // Between https and http the policy decides.
    for (DWORD policy : { (DWORD)WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP, (DWORD)WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS }) {
        Request r("good", L"GET", "/to?302," + url("http", "/plain"));
        CHECK(set_number(r, WINHTTP_OPTION_SECURITY_FLAGS, CA));
        CHECK(set_number(r, WINHTTP_OPTION_REDIRECT_POLICY, policy));
        CHECK(go(r));
        IS(status(r), policy == WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS ? 200 : 302);
    }
    // The versions of TLS.
    Request old("good", L"GET", "/plain"), new_("good", L"GET", "/plain");
    CHECK(set_number(new_, WINHTTP_OPTION_SECURITY_FLAGS, CA));
    CHECK(set_number(new_, WINHTTP_OPTION_SECURE_PROTOCOLS, WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2));
    CHECK(go(new_));
    FAILS(set_number(old, WINHTTP_OPTION_SECURE_PROTOCOLS, WINHTTP_FLAG_SECURE_PROTOCOL_SSL3), ERROR_NOT_SUPPORTED);
}

static void failures_() {
    SAYS(get("/", "closed"), "error 12029");
    Request r("silent", L"GET", "/");
    CHECK(WinHttpSetTimeouts(r, 0, 1000, 1000, 300));
    DWORD t = GetTickCount();
    CHECK(WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, 0));
    FAILS(WinHttpReceiveResponse(r, nullptr), ERROR_WINHTTP_TIMEOUT);
    t = GetTickCount() - t;
    CHECK(t >= 250 && t < 3000);
    FAILS(WinHttpCloseHandle((HINTERNET)0x1234), ERROR_INVALID_HANDLE);
    FAILS(WinHttpReceiveResponse(session, nullptr), ERROR_WINHTTP_INCORRECT_HANDLE_TYPE);
    FAILS(WinHttpConnect(session, nullptr, 80, 0), ERROR_INVALID_PARAMETER);
    FAILS(WinHttpOpen(AGENT, WINHTTP_ACCESS_TYPE_NAMED_PROXY, nullptr, nullptr, 0), ERROR_INVALID_PARAMETER);
    FAILS(WinHttpSetTimeouts(session, 0, -2, 0, 0), ERROR_INVALID_PARAMETER);
    // A parent's end is not its child's.
    HINTERNET s = WinHttpOpen(AGENT, WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0);
    HINTERNET c = WinHttpConnect(s, HERE, (INTERNET_PORT)ports["http"], 0);
    HINTERNET q = WinHttpOpenRequest(c, nullptr, L"/plain", nullptr, nullptr, nullptr, 0);
    CHECK(WinHttpCloseHandle(s));
    CHECK(WinHttpCloseHandle(c));
    CHECK(go(q));
    SAYS(read_all(q), "hello, world");
    CHECK(WinHttpCloseHandle(q));
}

static void options() {
    IS(number(session, WINHTTP_OPTION_HANDLE_TYPE), WINHTTP_HANDLE_TYPE_SESSION);
    Request r("http", L"GET", "/plain");
    IS(number(r.c, WINHTTP_OPTION_HANDLE_TYPE), WINHTTP_HANDLE_TYPE_CONNECT);
    IS(number(r, WINHTTP_OPTION_HANDLE_TYPE), WINHTTP_HANDLE_TYPE_REQUEST);
    IS(number(session, WINHTTP_OPTION_CONNECT_TIMEOUT), 60000);
    IS(number(session, WINHTTP_OPTION_SEND_TIMEOUT), 30000);
    IS(number(session, WINHTTP_OPTION_RECEIVE_TIMEOUT), 30000);
    IS(number(session, WINHTTP_OPTION_RECEIVE_RESPONSE_TIMEOUT), 90000);
    IS(number(session, WINHTTP_OPTION_RESOLVE_TIMEOUT), 0);
    IS(number(session, WINHTTP_OPTION_REDIRECT_POLICY), WINHTTP_OPTION_REDIRECT_POLICY_DEFAULT);
    IS(number(session, WINHTTP_OPTION_MAX_HTTP_AUTOMATIC_REDIRECTS), 10);
    IS(number(session, WINHTTP_OPTION_MAX_RESPONSE_HEADER_SIZE), 65536);
    IS(number(session, WINHTTP_OPTION_WEB_SOCKET_KEEPALIVE_INTERVAL), 30000);
    IS(number(session, WINHTTP_OPTION_MAX_CONNS_PER_SERVER), 0xFFFFFFFF);
    FAILS(set_number(session, WINHTTP_OPTION_WEB_SOCKET_KEEPALIVE_INTERVAL, 14999), ERROR_INVALID_PARAMETER);
    FAILS(set_number(session, 9999, 1), ERROR_WINHTTP_INVALID_OPTION);
    FAILS(set_number(r, WINHTTP_OPTION_URL, 1), ERROR_WINHTTP_OPTION_NOT_SETTABLE);
    wchar_t b[128];
    DWORD n = 0;
    FAILS(WinHttpQueryOption(session, WINHTTP_OPTION_USER_AGENT, nullptr, &n), ERROR_INSUFFICIENT_BUFFER);
    IS(n, sizeof AGENT);
    CHECK(WinHttpQueryOption(session, WINHTTP_OPTION_USER_AGENT, b, &n));
    SAYS(narrow(b), narrow(AGENT));
    DWORD_PTR context = (DWORD_PTR)0x1122334455667788;
    CHECK(WinHttpSetOption(r, WINHTTP_OPTION_CONTEXT_VALUE, &context, sizeof context));
    context = 0;
    n = sizeof context;
    CHECK(WinHttpQueryOption(r, WINHTTP_OPTION_CONTEXT_VALUE, &context, &n));
    CHECK(context == (DWORD_PTR)0x1122334455667788);
    CHECK(go(r));
    struct { DWORD cbSize; alignas(8) unsigned char LocalAddress[128], RemoteAddress[128]; } i = {};      // WINHTTP_CONNECTION_INFO
    i.cbSize = n = sizeof i;
    CHECK(WinHttpQueryOption(r, WINHTTP_OPTION_CONNECTION_INFO, &i, &n));
    auto *a = i.RemoteAddress;
    IS(a[0], AF_INET);
    IS(a[2] * 256 + a[3], ports["http"]);
    IS(a[4], 127);
    // URLs and dates.
    URL_COMPONENTS c = {};
    c.dwStructSize = sizeof c;
    c.dwSchemeLength = c.dwHostNameLength = c.dwUrlPathLength = c.dwExtraInfoLength = (DWORD)-1;
    const wchar_t *u = L"https://a.test:444/p/q?r=s";
    CHECK(WinHttpCrackUrl(u, 0, 0, &c));
    IS(c.nScheme, INTERNET_SCHEME_HTTPS);
    IS(c.nPort, 444);
    CHECK(c.lpszHostName == u + 8 && c.dwHostNameLength == 6 && c.lpszUrlPath == u + 18 && c.dwUrlPathLength == 4 && c.dwExtraInfoLength == 4);
    n = 5;
    FAILS(WinHttpCreateUrl(&c, 0, b, &n), ERROR_INSUFFICIENT_BUFFER);
    IS(n, wcslen(u) + 1);
    CHECK(WinHttpCreateUrl(&c, 0, b, &n));
    SAYS(narrow(b), narrow(u));
    FAILS(WinHttpCrackUrl(L"ftp://a.test/", 0, 0, &c), ERROR_WINHTTP_UNRECOGNIZED_SCHEME);
    FAILS(WinHttpCrackUrl(L"http:", 0, 0, &c), ERROR_WINHTTP_INVALID_URL);
    SYSTEMTIME d = { 1994, 11, 0, 6, 8, 49, 37, 0 }, e = {};
    wchar_t t[WINHTTP_TIME_FORMAT_BUFSIZE / sizeof(wchar_t)];
    CHECK(WinHttpTimeFromSystemTime(&d, t));
    SAYS(narrow(t), "Sun, 06 Nov 1994 08:49:37 GMT");
    CHECK(WinHttpTimeToSystemTime(t, &e));
    CHECK(!memcmp(&d, &e, sizeof d));
    CHECK(WinHttpCheckPlatform());
}

static std::string through(const std::string &proxy, const char *server, const wchar_t *host, const std::string &path, bool login = false) {
    HINTERNET s = WinHttpOpen(AGENT, WINHTTP_ACCESS_TYPE_NAMED_PROXY, widen(proxy).c_str(), nullptr, 0);
    std::string t;
    {
        Request r(server, L"GET", path, s, host);
        if (strcmp(server, "http")) set_number(r, WINHTTP_OPTION_SECURITY_FLAGS, SECURITY_FLAG_IGNORE_UNKNOWN_CA | SECURITY_FLAG_IGNORE_CERT_CN_INVALID);
        if (login) CHECK(WinHttpSetCredentials(r, WINHTTP_AUTH_TARGET_PROXY, WINHTTP_AUTH_SCHEME_BASIC, L"puser", L"psecret", nullptr));
        t = go(r) ? std::to_string(status(r)) + " " + read_all(r) : "error " + std::to_string(GetLastError());
    }
    WinHttpCloseHandle(s);
    return t;
}
static void proxies() {
    auto at = [](const char *p) { return "127.0.0.1:" + std::to_string(ports[p]); };
    CHECK(through(at("proxy"), "http", L"named.test", "/x").rfind("200 GET http://named.test:", 0) == 0);
    SAYS(through(at("proxy"), "good", L"named.test", "/plain"), "200 hello, world");
    SAYS(through(at("login"), "http", L"named.test", "/x"), "407 who?");
    SAYS(through(at("login"), "good", L"named.test", "/plain").substr(0, 3), "407");
    SAYS(through(at("login"), "good", L"named.test", "/plain", true), "200 hello, world");
    WINHTTP_PROXY_INFO i = {}, back = {};
    DWORD n = sizeof back;
    CHECK(WinHttpGetDefaultProxyConfiguration(&i));
    CHECK(i.dwAccessType == WINHTTP_ACCESS_TYPE_NO_PROXY || i.dwAccessType == WINHTTP_ACCESS_TYPE_NAMED_PROXY);
    if (i.lpszProxy) GlobalFree(i.lpszProxy);
    if (i.lpszProxyBypass) GlobalFree(i.lpszProxyBypass);
    WINHTTP_CURRENT_USER_IE_PROXY_CONFIG ie = {};
    CHECK(WinHttpGetIEProxyConfigForCurrentUser(&ie));
    if (ie.lpszProxy) GlobalFree(ie.lpszProxy);
    if (ie.lpszProxyBypass) GlobalFree(ie.lpszProxyBypass);
    if (ie.lpszAutoConfigUrl) GlobalFree(ie.lpszAutoConfigUrl);
    HINTERNET s = WinHttpOpen(AGENT, WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0);
    auto name = widen(at("proxy"));
    i = { WINHTTP_ACCESS_TYPE_NAMED_PROXY, &name[0], nullptr };
    CHECK(WinHttpSetOption(s, WINHTTP_OPTION_PROXY, &i, sizeof i));
    CHECK(WinHttpQueryOption(s, WINHTTP_OPTION_PROXY, &back, &n));
    IS(back.dwAccessType, WINHTTP_ACCESS_TYPE_NAMED_PROXY);
    SAYS(narrow(back.lpszProxy), at("proxy"));
    GlobalFree(back.lpszProxy);
    // A script, from the server itself.
    WINHTTP_AUTOPROXY_OPTIONS o = {};
    auto script = widen(url("http", "/proxy.pac"));
    o.dwFlags = WINHTTP_AUTOPROXY_CONFIG_URL;
    o.lpszAutoConfigUrl = script.c_str();
    CHECK(WinHttpGetProxyForUrl(s, L"http://by-proxy.test/", &o, &i));
    IS(i.dwAccessType, WINHTTP_ACCESS_TYPE_NAMED_PROXY);
    SAYS(narrow(i.lpszProxy), "proxy.test:8080");
    if (i.lpszProxy) GlobalFree(i.lpszProxy);
    CHECK(WinHttpGetProxyForUrl(s, L"http://direct.test/", &o, &i));
    IS(i.dwAccessType, WINHTTP_ACCESS_TYPE_NO_PROXY);
    auto missing = widen(url("closed", "/proxy.pac"));
    missing.replace(0, 5, L"http");
    o.lpszAutoConfigUrl = missing.c_str();
    FAILS(WinHttpGetProxyForUrl(s, L"http://by-proxy.test/", &o, &i), ERROR_WINHTTP_UNABLE_TO_DOWNLOAD_SCRIPT);
    o.dwFlags = 0;
    FAILS(WinHttpGetProxyForUrl(s, L"http://by-proxy.test/", &o, &i), ERROR_INVALID_PARAMETER);
    WinHttpCloseHandle(s);
}

// Asynchronous use. The callback writes down what it is told, and goes on by itself with a request whose context says so.
static const DWORD ALL = WINHTTP_CALLBACK_FLAG_ALL_NOTIFICATIONS;
struct Conversation {
    CRITICAL_SECTION lock;
    std::string sequence, body, extra;
    HANDLE step = CreateSemaphoreA(nullptr, 0, 1000, nullptr), closed = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    DWORD error = 0, count = 0;
    DWORD_PTR function = 0;
    bool drives = false;
    char buffer[4096];
    Conversation() { InitializeCriticalSection(&lock); }
    void note(const std::string &t) { EnterCriticalSection(&lock); sequence += (sequence.empty() ? "" : " ") + t; LeaveCriticalSection(&lock); }
    std::string take() { EnterCriticalSection(&lock); std::string t; t.swap(sequence); LeaveCriticalSection(&lock); return t; }
    bool wait() { return WaitForSingleObject(step, 10000) == WAIT_OBJECT_0; }
};
static void CALLBACK listener(HINTERNET h, DWORD_PTR context, DWORD status, void *info, DWORD n) {
    auto *c = (Conversation *)context;
    if (!c) return;
    char name[16];
    snprintf(name, sizeof name, "%lx", status);
    c->note(name);
    if (status == WINHTTP_CALLBACK_STATUS_REDIRECT) { if (n != wcslen((wchar_t *)info)) c->note("length"); }
    if (status == WINHTTP_CALLBACK_STATUS_REQUEST_ERROR) { auto *r = (WINHTTP_ASYNC_RESULT *)info; c->error = r->dwError; c->function = r->dwResult; ReleaseSemaphore(c->step, 1, nullptr); }
    if (status == WINHTTP_CALLBACK_STATUS_REQUEST_SENT || status == WINHTTP_CALLBACK_STATUS_RESPONSE_RECEIVED) for (int i = 1; i < 16; i++) ((volatile DWORD *)info)[i] = status;
    if (status == WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING) { SetEvent(c->closed); return; }
    if (status == WINHTTP_CALLBACK_STATUS_DATA_AVAILABLE) c->count = *(DWORD *)info;
    if (status == WINHTTP_CALLBACK_STATUS_READ_COMPLETE) c->count = n;
    if (status == WINHTTP_CALLBACK_STATUS_WRITE_COMPLETE) c->count = *(DWORD *)info;
    if (!c->drives) { if (status & ((WINHTTP_CALLBACK_FLAG_ALL_COMPLETIONS & ~WINHTTP_CALLBACK_STATUS_REQUEST_ERROR) | WINHTTP_CALLBACK_STATUS_CLOSE_COMPLETE | WINHTTP_CALLBACK_STATUS_SHUTDOWN_COMPLETE)) ReleaseSemaphore(c->step, 1, nullptr); return; }
    BOOL good = TRUE;
    if (status == WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE) good = WinHttpReceiveResponse(h, nullptr);
    if (status == WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE) good = WinHttpQueryDataAvailable(h, nullptr);
    if (status == WINHTTP_CALLBACK_STATUS_DATA_AVAILABLE) { if (c->count) good = WinHttpReadData(h, c->buffer, std::min<DWORD>(c->count, sizeof c->buffer), nullptr); else ReleaseSemaphore(c->step, 1, nullptr); }
    if (status == WINHTTP_CALLBACK_STATUS_READ_COMPLETE) { if (info != c->buffer) c->note("buffer"); c->body.append(c->buffer, n); good = WinHttpQueryDataAvailable(h, nullptr); }
    if (!good) { c->note("failed"); ReleaseSemaphore(c->step, 1, nullptr); }
}
static void async() {
    HINTERNET s = WinHttpOpen(AGENT, WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, WINHTTP_FLAG_ASYNC);
    CHECK(WinHttpSetStatusCallback(s, listener, ALL, 0) == nullptr);
    CHECK(WinHttpSetStatusCallback(s, listener, ALL, 0) == listener);
    {
        Conversation c;
        c.drives = true;
        {
            Request r("http", L"GET", "/redirect/1", s);
            CHECK(WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, (DWORD_PTR)&c));
            CHECK(c.wait());
            // Resolving, connecting, sending, and what completes it; the redirect is a second request on the connection.
            auto q = c.take();
            std::string start = "1 2 4 8 10 20 400000 40 80 4000 10 20 40 80 20000 40000 80000";
            SAYS(q.substr(0, start.size()), start);
            CHECK(c.body.rfind("GET /echo", 0) == 0);
        }
        CHECK(WaitForSingleObject(c.closed, 5000) == WAIT_OBJECT_0);
        SAYS(c.take(), "800");
    }
    {
        // An error, told once.
        Conversation c;
        Request r("closed", L"GET", "/", s);
        CHECK(WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, (DWORD_PTR)&c));
        CHECK(c.wait());
        IS(c.error, ERROR_WINHTTP_CANNOT_CONNECT);
        IS(c.function, API_SEND_REQUEST);
        SAYS(c.take(), "1 200000");
    }
    {
        // What is here already is told by the call itself, with the notification before it returns.
        Conversation c;
        Request r("http", L"GET", "/big?5000", s);
        CHECK(WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, (DWORD_PTR)&c));
        CHECK(c.wait());
        CHECK(WinHttpReceiveResponse(r, nullptr));
        CHECK(c.wait());
        std::string whole;
        bool good = true, ended = false;
        for (int asked = 0; good && !ended && asked < 200; asked++) {
            c.take();
            DWORD there = 0, got = 0;
            good = WinHttpQueryDataAvailable(r, &there);
            auto told = c.take();
            good = good && c.wait();
            if (!there) { ended = told == "40000" && !c.count; continue; }
            good = good && told == "40000" && c.count == there && there <= sizeof c.buffer * 2;
            std::string part(there, 0);
            good = good && WinHttpReadData(r, &part[0], there, &got) && c.take() == "80000" && c.wait() && got == there && c.count == there;
            whole += part;
        }
        CHECK(good);
        CHECK(ended);
        IS(whole.size(), 5000);
        for (size_t j = 0; good && j < whole.size(); j++) good = (unsigned char)whole[j] == big_byte(j);
        CHECK(good);
    }
    {
        // Another operation while one runs, and the end of the handle while it waits.
        Conversation c;
        HINTERNET k = WinHttpConnect(s, HERE, (INTERNET_PORT)ports["silent"], 0);
        HINTERNET r = WinHttpOpenRequest(k, L"POST", L"/", nullptr, nullptr, nullptr, 0);
        CHECK(WinHttpSendRequest(r, nullptr, 0, (void *)"ab", 2, 4, (DWORD_PTR)&c));
        CHECK(c.wait());
        CHECK(WinHttpWriteData(r, "cd", 2, nullptr));
        CHECK(c.wait());
        IS(c.count, 2);
        CHECK(WinHttpReceiveResponse(r, nullptr));
        FAILS(WinHttpReceiveResponse(r, nullptr), ERROR_WINHTTP_INCORRECT_HANDLE_STATE);
        Sleep(100);
        c.take();
        CHECK(WinHttpCloseHandle(r));
        CHECK(WaitForSingleObject(c.closed, 5000) == WAIT_OBJECT_0);
        IS(c.error, ERROR_WINHTTP_OPERATION_CANCELLED);
        IS(c.function, API_RECEIVE_RESPONSE);
        Sleep(50);
        SAYS(c.take(), "200000 800");
        WinHttpCloseHandle(k);
    }
    {
        // Many at once.
        static Conversation many[64];
        std::vector<Request *> all;
        for (int i = 0; i < 64; i++) {
            many[i].drives = true;
            all.push_back(new Request("http", L"GET", "/big?" + std::to_string(20000 + i), s));
            CHECK(WinHttpSendRequest(*all[i], nullptr, 0, nullptr, 0, 0, (DWORD_PTR)&many[i]));
        }
        for (int i = 0; i < 64; i++) {
            CHECK(many[i].wait());
            bool good = many[i].body.size() == (size_t)(20000 + i);
            for (size_t j = 0; good && j < many[i].body.size(); j++) good = (unsigned char)many[i].body[j] == big_byte(j);
            CHECK(good);
        }
        // Closed at every moment of their work.
        for (int i = 0; i < 64; i++) { many[i].body.clear(); CHECK(WinHttpSendRequest(*all[i], nullptr, 0, nullptr, 0, 0, (DWORD_PTR)&many[i])); if (i % 4 == 0) Sleep(1); delete all[i]; }
        for (int i = 0; i < 64; i++) { CHECK(WaitForSingleObject(many[i].closed, 5000) == WAIT_OBJECT_0); auto q = many[i].take(); CHECK(q.size() >= 3 && q.substr(q.size() - 3) == "800"); }
    }
    // The resolver of proxies.
    HINTERNET resolver = nullptr;
    IS(WinHttpCreateProxyResolver(s, &resolver), 0);
    Conversation c;
    WINHTTP_AUTOPROXY_OPTIONS o = {};
    auto script = widen(url("http", "/proxy.pac"));
    o.dwFlags = WINHTTP_AUTOPROXY_CONFIG_URL;
    o.lpszAutoConfigUrl = script.c_str();
    WinHttpSetStatusCallback(resolver, listener, ALL, 0);
    IS(WinHttpGetProxyForUrlEx(resolver, L"http://by-proxy.test/", &o, (DWORD_PTR)&c), ERROR_IO_PENDING);
    for (int i = 0; i < 100 && !has(c.sequence, "1000000"); i++) Sleep(50);
    WINHTTP_PROXY_RESULT result = {};
    IS(WinHttpGetProxyResult(resolver, &result), 0);
    CHECK(result.cEntries >= 1 && result.pEntries[0].fProxy);
    if (result.cEntries) { SAYS(narrow(result.pEntries[0].pwszProxy), "proxy.test"); IS(result.pEntries[0].ProxyPort, 8080); }
    WinHttpFreeProxyResult(&result);
    WinHttpCloseHandle(resolver);
    WinHttpCloseHandle(s);
}

static HINTERNET upgrade(HINTERNET s, const char *server, const std::string &path, DWORD *code = nullptr) {
    Request r(server, L"GET", path, s);
    CHECK(WinHttpSetOption(r, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0));
    if (strcmp(server, "http")) set_number(r, WINHTTP_OPTION_SECURITY_FLAGS, SECURITY_FLAG_IGNORE_UNKNOWN_CA);
    if (!WinHttpSendRequest(r, L"Sec-WebSocket-Protocol: chat", (DWORD)-1, nullptr, 0, 0, 0)) { if (code) *code = GetLastError(); return nullptr; }
    CHECK(WinHttpReceiveResponse(r, nullptr));
    if (code) *code = status(r);
    if (status(r) == 101) SAYS(info(r, WINHTTP_QUERY_CUSTOM, L"Sec-WebSocket-Protocol"), "chat");
    return WinHttpWebSocketCompleteUpgrade(r, 0);               // and the request's handle may go
}
static std::string message(HINTERNET w, WINHTTP_WEB_SOCKET_BUFFER_TYPE &kind, DWORD piece = 4096) {
    std::string all, b(piece, 0);
    DWORD n, e;
    do {
        if ((e = WinHttpWebSocketReceive(w, &b[0], piece, &n, &kind))) return "error " + std::to_string(e);
        all.append(b, 0, n);
    } while (kind == WINHTTP_WEB_SOCKET_BINARY_FRAGMENT_BUFFER_TYPE || kind == WINHTTP_WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE);
    return all;
}
static void sockets() {
    const auto TEXT_ = WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, TEXT_PART = WINHTTP_WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE, BINARY = WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE;
    WINHTTP_WEB_SOCKET_BUFFER_TYPE kind;
    USHORT code = 0;
    char why[123];
    DWORD n = 0, e = 0;
    for (const char *server : { "http", "good" }) {
        HINTERNET w = upgrade(session, server, "/ws");
        CHECK(w);
        IS(WinHttpWebSocketSend(w, TEXT_, (void *)"hello", 5), 0);
        SAYS(message(w, kind), "hello");
        IS(kind, TEXT_);
        std::string big(300000, 0);
        for (size_t i = 0; i < big.size(); i++) big[i] = (char)big_byte(i);
        IS(WinHttpWebSocketSend(w, BINARY, &big[0], (DWORD)big.size()), 0);
        CHECK(message(w, kind, 10000) == big);
        IS(kind, BINARY);
        IS(WinHttpWebSocketSend(w, TEXT_PART, (void *)"in ", 3), 0);
        IS(WinHttpWebSocketSend(w, TEXT_, (void *)"parts", 5), 0);
        SAYS(message(w, kind), "in parts");
        IS(WinHttpWebSocketSend(w, TEXT_, nullptr, 0), 0);
        SAYS(message(w, kind), "");
        IS(WinHttpWebSocketSend(w, WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE, nullptr, 0), ERROR_INVALID_PARAMETER);
        IS(WinHttpWebSocketQueryCloseStatus(w, &code, why, sizeof why, &n), ERROR_INVALID_OPERATION);
        IS(WinHttpWebSocketClose(w, 1000, (void *)"bye", 3), 0);
        IS(WinHttpWebSocketQueryCloseStatus(w, &code, why, sizeof why, &n), 0);
        IS(code, 1000);
        IS(WinHttpWebSocketSend(w, TEXT_, (void *)"late", 4), ERROR_INVALID_OPERATION);
        CHECK(WinHttpCloseHandle(w));
    }
    // After a shutdown the server may go on until it closes too.
    HINTERNET half = upgrade(session, "http", "/ws/more");
    IS(WinHttpWebSocketShutdown(half, 1001, nullptr, 0), 0);
    IS(WinHttpWebSocketShutdown(half, 1001, nullptr, 0), ERROR_INVALID_OPERATION);
    IS(WinHttpWebSocketSend(half, TEXT_, (void *)"late", 4), ERROR_INVALID_OPERATION);
    SAYS(message(half, kind), "one more");
    SAYS(message(half, kind), "and another");
    IS(kind, BINARY);
    SAYS(message(half, kind), "");
    IS(kind, WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE);
    IS(WinHttpWebSocketReceive(half, why, sizeof why, &n, &kind), ERROR_INVALID_OPERATION);
    IS(WinHttpWebSocketQueryCloseStatus(half, &code, why, sizeof why, &n), 0);
    IS(code, 1001);
    IS(WinHttpWebSocketClose(half, 1000, nullptr, 0), 0);
    CHECK(WinHttpCloseHandle(half));
    half = upgrade(session, "http", "/ws/more");
    IS(WinHttpWebSocketShutdown(half, 1001, nullptr, 0), 0);
    IS(WinHttpWebSocketClose(half, 1000, nullptr, 0), 0);
    IS(WinHttpWebSocketReceive(half, why, sizeof why, &n, &kind), ERROR_INVALID_OPERATION);
    CHECK(WinHttpCloseHandle(half));
    // The server's fragments, and what comes between them.
    HINTERNET f = upgrade(session, "http", "/ws");
    IS(WinHttpWebSocketSend(f, TEXT_, (void *)"fragments", 9), 0);
    char part[64];
    IS(WinHttpWebSocketReceive(f, part, sizeof part, &n, &kind), 0);
    SAYS(std::string(part, n), "first ");
    IS(kind, TEXT_PART);
    IS(WinHttpWebSocketReceive(f, part, sizeof part, &n, &kind), 0);
    SAYS(std::string(part, n), "second");
    IS(kind, TEXT_);
    SAYS(message(f, kind), "pong ");
    IS(WinHttpWebSocketSend(f, TEXT_, (void *)"ping", 4), 0);
    SAYS(message(f, kind), "pong me");
    IS(WinHttpWebSocketSend(f, TEXT_, (void *)"slowly", 6), 0);
    std::string parts(300, 0);
    IS(WinHttpWebSocketReceive(f, &parts[0], 300, &n, &kind), 0);
    IS(n, 256);
    CHECK(parts.substr(0, 256) == std::string(100, 'a') + std::string(100, 'b') + std::string(56, 'c'));
    IS(kind, BINARY);
    // What isn't UTF-8 is no text, though a fragment may end within a character.
    IS(WinHttpWebSocketSend(f, TEXT_, (void *)"\xC3(", 2), ERROR_INVALID_PARAMETER);
    IS(WinHttpWebSocketSend(f, TEXT_PART, (void *)"\xC3", 1), 0);
    IS(WinHttpWebSocketSend(f, BINARY, (void *)"x", 1), ERROR_INVALID_PARAMETER);
    IS(WinHttpWebSocketSend(f, TEXT_, (void *)"\xA9", 1), 0);
    SAYS(message(f, kind, 1), "\xC3\xA9");
    // The time of a receive, after which the socket still works.
    IS(WinHttpWebSocketClose(f, 1000, nullptr, 4), ERROR_INVALID_PARAMETER);
    IS(WinHttpWebSocketClose(f, 1000, parts.data(), 124), ERROR_INVALID_PARAMETER);
    IS(WinHttpWebSocketClose(f, 1000, nullptr, 0), 0);
    WinHttpCloseHandle(f);
    {
        HINTERNET own = WinHttpOpen(AGENT, WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0);
        WinHttpSetTimeouts(own, 0, 5000, 5000, 200);
        CHECK(set_number(own, WINHTTP_OPTION_WEB_SOCKET_CLOSE_TIMEOUT, 300));
        FAILS(set_number(own, WINHTTP_OPTION_WEB_SOCKET_KEEPALIVE_INTERVAL, 14999), ERROR_INVALID_PARAMETER);
        HINTERNET q = upgrade(own, "http", "/ws/hang");
        DWORD t = GetTickCount();
        SAYS(message(q, kind), "error 12002");
        CHECK(GetTickCount() - t < 2000);
        IS(WinHttpWebSocketSend(q, TEXT_, (void *)"after", 5), 0);
        SAYS(message(q, kind), "after");
        t = GetTickCount();
        IS(WinHttpWebSocketClose(q, 1000, nullptr, 0), ERROR_WINHTTP_TIMEOUT);
        t = GetTickCount() - t;
        CHECK(t >= 250 && t < 2000);
        WinHttpCloseHandle(q);
        WinHttpCloseHandle(own);
    }
    // What a server must not send ends the connection, and it is told why.
    const std::pair<const char *, int> wrong[] = { { "masked", 1002 }, { "bits", 1002 }, { "kind", 1002 }, { "long-ping", 1002 }, { "part-of-ping", 1002 }, { "more", 1002 }, { "again", 1002 }, { "text", 1007 }, { "half", 1007 },
        { "surrogate", 1007 }, { "status", 1002 }, { "one-byte", 1002 } };
    for (auto &one : wrong) {
        HINTERNET q = upgrade(session, "http", std::string("/ws/wrong/") + one.first);
        SAYS(message(q, kind) + " " + one.first, std::string("error 12152 ") + one.first);
        IS(WinHttpWebSocketSend(q, TEXT_, (void *)"late", 4), ERROR_INVALID_OPERATION);
        WinHttpCloseHandle(q);
        Sleep(20);
        SAYS(get(std::string("/closing/") + one.first), "200 " + std::to_string(one.second));
    }
    {
        Request r("http", L"GET", "/ws/unaccepted");
        CHECK(WinHttpSetOption(r, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0));
        CHECK(WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, 0));
        FAILS(WinHttpReceiveResponse(r, nullptr), ERROR_WINHTTP_INVALID_SERVER_RESPONSE);
        FAILS(WinHttpWebSocketCompleteUpgrade(r, 0), ERROR_WINHTTP_INCORRECT_HANDLE_STATE);
    }
    // Through a proxy, by CONNECT though it isn't secure.
    {
        auto name = L"127.0.0.1:" + std::to_wstring(ports["proxy"]);
        HINTERNET own = WinHttpOpen(AGENT, WINHTTP_ACCESS_TYPE_NAMED_PROXY, name.c_str(), nullptr, 0);
        auto before = get("/proxied");
        HINTERNET q = upgrade(own, "http", "/ws");
        CHECK(get("/proxied") != before);
        IS(WinHttpWebSocketSend(q, TEXT_, (void *)"far", 3), 0);
        SAYS(message(q, kind), "far");
        WinHttpCloseHandle(q);
        WinHttpCloseHandle(own);
    }
    // The server closes first.
    HINTERNET w = upgrade(session, "http", "/ws/bye");
    SAYS(message(w, kind), "");
    IS(kind, WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE);
    IS(WinHttpWebSocketQueryCloseStatus(w, &code, nullptr, 0, &n), ERROR_INSUFFICIENT_BUFFER);
    IS(n, 7);
    IS(WinHttpWebSocketQueryCloseStatus(w, &code, why, sizeof why, &n), 0);
    IS(code, 4001);
    SAYS(std::string(why, n), "so long");
    WinHttpCloseHandle(w);
    IS(WinHttpWebSocketReceive(w = upgrade(session, "http", "/ws/quiet"), why, sizeof why, &n, &kind), 0);
    IS(WinHttpWebSocketQueryCloseStatus(w, &code, why, sizeof why, &n), 0);
    IS(code, WINHTTP_WEB_SOCKET_EMPTY_CLOSE_STATUS);
    IS(n, 0);
    IS(WinHttpWebSocketClose(w, 1000, nullptr, 0), 0);
    WinHttpCloseHandle(w);
    w = upgrade(session, "http", "/ws/drop");
    SAYS(message(w, kind), "error 12030");
    WinHttpCloseHandle(w);
    // No WebSocket there.
    CHECK(!upgrade(session, "http", "/status/404", &e));
    IS(e, 404);
    CHECK(!upgrade(session, "closed", "/ws", &e));
    IS(e, ERROR_WINHTTP_CANNOT_CONNECT);
    CHECK(!upgrade(session, "expired", "/ws", &e));
    IS(e, ERROR_WINHTTP_SECURE_FAILURE);
    // Asynchronous: a receive waits while a send runs, and the handle's end cancels it.
    HINTERNET s = WinHttpOpen(AGENT, WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, WINHTTP_FLAG_ASYNC);
    WinHttpSetStatusCallback(s, listener, ALL, 0);
    Conversation c;
    Request r("http", L"GET", "/ws", s);
    CHECK(WinHttpSetOption(r, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0));
    CHECK(WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, (DWORD_PTR)&c));
    CHECK(c.wait());
    CHECK(WinHttpReceiveResponse(r, nullptr));
    CHECK(c.wait());
    IS(status(r), 101);
    Conversation d;
    w = WinHttpWebSocketCompleteUpgrade(r, (DWORD_PTR)&d);
    CHECK(w);
    char b[64];
    IS(WinHttpWebSocketReceive(w, b, sizeof b, nullptr, nullptr), 0);
    IS(WinHttpWebSocketReceive(w, b, sizeof b, nullptr, nullptr), ERROR_INVALID_OPERATION);
    Sleep(50);
    d.take();
    IS(WinHttpWebSocketSend(w, TEXT_, (void *)"async", 5), 0);
    CHECK(d.wait());
    CHECK(d.wait());
    auto q = d.take();
    CHECK(q == "100000 80000" || q == "80000 100000");
    SAYS(std::string(b, 5), "async");
    IS(WinHttpWebSocketReceive(w, b, sizeof b, nullptr, nullptr), 0);
    Sleep(50);
    CHECK(WinHttpCloseHandle(w));
    CHECK(WaitForSingleObject(d.closed, 5000) == WAIT_OBJECT_0);
    IS(d.error, ERROR_WINHTTP_OPERATION_CANCELLED);
    SAYS(d.take(), "200000 800");
    // A close ends a receive that waits, and waits itself for the server's.
    {
        Conversation u, v;
        Request q("http", L"GET", "/ws", s);
        CHECK(WinHttpSetOption(q, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0));
        CHECK(WinHttpSendRequest(q, nullptr, 0, nullptr, 0, 0, (DWORD_PTR)&u));
        CHECK(u.wait());
        CHECK(WinHttpReceiveResponse(q, nullptr));
        CHECK(u.wait());
        w = WinHttpWebSocketCompleteUpgrade(q, (DWORD_PTR)&v);
        IS(WinHttpWebSocketReceive(w, b, sizeof b, nullptr, nullptr), 0);
        Sleep(50);
        v.take();
        IS(WinHttpWebSocketClose(w, 1000, (void *)"bye", 3), 0);
        CHECK(v.wait());
        CHECK(v.wait());
        IS(v.error, ERROR_WINHTTP_OPERATION_CANCELLED);
        auto both = v.take();
        CHECK(both == "200000 2000000" || both == "2000000 200000");
        IS(WinHttpWebSocketQueryCloseStatus(w, &code, why, sizeof why, &n), 0);
        SAYS(std::string(why, n), "done");
        // And a shutdown tells when it is done.
        Conversation x;
        Request p("http", L"GET", "/ws", s);
        CHECK(WinHttpSetOption(p, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0));
        CHECK(WinHttpSendRequest(p, nullptr, 0, nullptr, 0, 0, (DWORD_PTR)&u));
        CHECK(u.wait());
        CHECK(WinHttpReceiveResponse(p, nullptr));
        CHECK(u.wait());
        HINTERNET y = WinHttpWebSocketCompleteUpgrade(p, (DWORD_PTR)&x);
        x.take();
        IS(WinHttpWebSocketShutdown(y, 1000, nullptr, 0), 0);
        CHECK(x.wait());
        SAYS(x.take(), "4000000");
        IS(WinHttpWebSocketReceive(y, b, sizeof b, nullptr, nullptr), 0);
        CHECK(x.wait());
        SAYS(x.take(), "80000");
        WinHttpCloseHandle(w);
        WinHttpCloseHandle(y);
        CHECK(WaitForSingleObject(v.closed, 5000) == WAIT_OBJECT_0);
        CHECK(WaitForSingleObject(x.closed, 5000) == WAIT_OBJECT_0);
    }
    WinHttpCloseHandle(s);
}

// Connections that a program marks, and how many there are.
static void groups() {
    struct Group { ULONG n; GUID id; };
    struct Host { const wchar_t *name; ULONG n; Group *groups; };
    struct Result { ULONG n; Host *hosts; };
    struct Match { GUID id; ULONGLONG flags; };
    HMODULE dll = GetModuleHandleA("winhttp.dll");
    auto ask = (DWORD(WINAPI *)(HINTERNET, const GUID *, ULONGLONG, Result **))(void *)GetProcAddress(dll, "WinHttpQueryConnectionGroup");
    auto let_go = (void(WINAPI *)(Result *))(void *)GetProcAddress(dll, "WinHttpFreeQueryConnectionGroupResult");
    const GUID one = { 0x11111111, 1, 2, { 3 } }, two = { 0x22222222, 1, 2, { 3 } };
    // A name of its own, as the other tests have connections too.
    HINTERNET c = WinHttpConnect(session, L"localhost", (INTERNET_PORT)ports["http"], 0);
    auto count = [&](const GUID *g) {
        Result *r = nullptr;
        DWORD e = ask(c, g, 1, &r);
        if (e) return "error " + std::to_string(e);
        std::string t;
        for (ULONG i = 0; i < r->n; i++) for (ULONG k = 0; k < r->hosts[i].n; k++) t += narrow(r->hosts[i].name) + " " + std::to_string(r->hosts[i].groups[k].n) + (r->hosts[i].groups[k].id.Data1 ? " marked " : " plain ");
        let_go(r);
        return t;
    };
    auto fetch = [&](const GUID *mark, const Match *match) {
        HINTERNET r = WinHttpOpenRequest(c, nullptr, L"/connection", nullptr, nullptr, nullptr, 0);
        if (mark) CHECK(WinHttpSetOption(r, WINHTTP_OPTION_CONNECTION_GUID, (void *)mark, sizeof *mark));
        if (match) CHECK(WinHttpSetOption(r, WINHTTP_OPTION_MATCH_CONNECTION_GUID, (void *)match, sizeof *match));
        std::string t = go(r) ? read_all(r) : "error";
        WinHttpCloseHandle(r);
        return t.substr(0, t.find(' '));
    };
    SAYS(count(nullptr), "");
    auto first = fetch(&one, nullptr);
    SAYS(count(nullptr), "localhost 1 marked ");
    SAYS(count(&two), "");
    Match a = { one, 1 }, b = { two, 0 }, d = { two, 1 };
    SAYS(fetch(nullptr, &a), first);
    auto second = fetch(nullptr, &d);
    CHECK(second != first);
    SAYS(fetch(nullptr, &b), second);
    SAYS(count(&two), "localhost 1 marked ");
    IS(ask(session, nullptr, 0, nullptr), ERROR_INVALID_PARAMETER);
    WinHttpCloseHandle(c);
    // Changes of the proxies, which don't happen here.
    auto version = (DWORD(WINAPI *)(HINTERNET, DWORD *))(void *)GetProcAddress(dll, "WinHttpGetProxySettingsVersion");
    auto listen = (DWORD(WINAPI *)(ULONGLONG, void *, void *, void **))(void *)GetProcAddress(dll, "WinHttpRegisterProxyChangeNotification");
    auto stop = (DWORD(WINAPI *)(void *))(void *)GetProcAddress(dll, "WinHttpUnregisterProxyChangeNotification");
    DWORD v = 0;
    IS(version(session, &v), 0);
    CHECK(v);
    void *h = nullptr;
    IS(listen(1, (void *)+[](ULONGLONG, void *) {}, nullptr, &h), 0);
    CHECK(h);
    IS(stop(h), 0);
    IS(stop(h), ERROR_INVALID_PARAMETER);
}

// Run where the network is denied to the process.
static void denied() {
    DWORD t = GetTickCount(), e = 0;
    SAYS(get("/plain"), "error 12029");
    SAYS(get("/plain", "good"), "error 12029");
    CHECK(!upgrade(session, "http", "/ws", &e));
    IS(e, ERROR_WINHTTP_CANNOT_CONNECT);
    CHECK(GetTickCount() - t < 5000);
}

int main(int argc, char **argv) {
    session = WinHttpOpen(AGENT, WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    static const Test tests[] = { { "headers", headers }, { "sending", sending }, { "bodies", bodies }, { "big", big }, { "redirects", redirects }, { "logins", logins }, { "strong", strong_logins }, { "identities", identities }, { "http2", http2 }, { "cookies", cookies }, { "certificates", certificates },
        { "failures", failures_ }, { "options", options }, { "proxies", proxies }, { "async", async }, { "sockets", sockets }, { "groups", groups } };
    static const Test alone[] = { { "denied", denied } };
    if (argc > 1 && !strcmp(argv[1], "denied")) return run_tests(alone, 1, argc, argv);
    return run_tests(tests, sizeof tests / sizeof *tests, argc, argv);
}
