// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// wininet.dll against tests/net/server.py. The numbers and orders are those of Microsoft's documentation.
#include "check.h"
#include <wininet.h>

static HINTERNET session;
static const char AGENT[] = "Mast test/1.0";

static std::string read_all(HINTERNET r, DWORD piece = 4096) {
    std::string all, b(piece, 0);
    DWORD n;
    while (InternetReadFile(r, &b[0], piece, &n) && n) all.append(b, 0, n);
    return all;
}
static std::string info(HINTERNET r, DWORD level, DWORD index = 0) {
    char b[8192];
    DWORD n = sizeof b;
    return HttpQueryInfoA(r, level, b, &n, &index) ? std::string(b, n) : "error " + std::to_string(GetLastError());
}
static DWORD status(HINTERNET r) { DWORD v = 0, n = 4; return HttpQueryInfoA(r, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &v, &n, nullptr) ? v : 0; }
struct Request {
    HINTERNET c, r;
    Request(const char *server, const char *verb, const std::string &path, DWORD flags = 0, HINTERNET s = nullptr, DWORD_PTR context = 0) {
        c = InternetConnectA(s ? s : session, "127.0.0.1", (INTERNET_PORT)ports[server], nullptr, nullptr, INTERNET_SERVICE_HTTP, 0, context);
        r = HttpOpenRequestA(c, verb, path.c_str(), nullptr, nullptr, nullptr, flags, context);
    }
    ~Request() { InternetCloseHandle(r); InternetCloseHandle(c); }
    operator HINTERNET() const { return r; }
};

// What the first game uses.
static void first() {
    DWORD state = 0;
    CHECK(InternetGetConnectedState(&state, 0) || GetLastError() == ERROR_INTERNET_DISCONNECTED);
    HINTERNET s = InternetOpenA("Game", INTERNET_OPEN_TYPE_PRECONFIG, nullptr, nullptr, 0);
    CHECK(s);
    DWORD ms = 5000;
    CHECK(InternetSetOptionA(s, INTERNET_OPTION_CONNECT_TIMEOUT, &ms, sizeof ms));
    char text[256];
    DWORD n = sizeof text;
    CHECK(InternetCanonicalizeUrlA("http://127.0.0.1/a b/../c d?x=y z", text, &n, 0));
    SAYS(text, "http://127.0.0.1/c%20d?x=y z");
    IS(n, strlen(text));
    URL_COMPONENTSA c = {};
    char host[64], path[128];
    c.dwStructSize = sizeof c;
    c.lpszHostName = host; c.dwHostNameLength = sizeof host;
    c.lpszUrlPath = path; c.dwUrlPathLength = sizeof path;
    CHECK(InternetCrackUrlA(url("http", "/plain?q").c_str(), 0, 0, &c));
    SAYS(host, "127.0.0.1");
    SAYS(path, "/plain?q");
    IS(c.nPort, ports["http"]);
    IS(c.nScheme, INTERNET_SCHEME_HTTP);
    HINTERNET h = InternetConnectA(s, host, c.nPort, nullptr, nullptr, INTERNET_SERVICE_HTTP, 0, 0);
    CHECK(h);
    HINTERNET r = HttpOpenRequestA(h, "GET", "/plain", nullptr, nullptr, nullptr, INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE, 0);
    CHECK(r);
    CHECK(HttpSendRequestA(r, nullptr, 0, nullptr, 0));
    DWORD code = 0;
    n = sizeof code;
    CHECK(HttpQueryInfoA(r, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &code, &n, nullptr));
    IS(code, 200);
    SAYS(read_all(r), "hello, world");
    CHECK(InternetCloseHandle(r));
    CHECK(InternetCloseHandle(h));
    CHECK(InternetCloseHandle(s));
    FAILS(InternetCloseHandle(s), ERROR_INVALID_HANDLE);
}

static void headers() {
    Request r("http", nullptr, "/plain");
    FAILS(HttpQueryInfoA(r, HTTP_QUERY_STATUS_CODE, nullptr, nullptr, nullptr), ERROR_INVALID_PARAMETER);
    CHECK(HttpSendRequestA(r, nullptr, 0, nullptr, 0));
    SAYS(info(r, HTTP_QUERY_RAW_HEADERS_CRLF), "HTTP/1.1 200 All Right\r\ncontent-TYPE: text/plain\r\nX-One: 1\r\nSet-Cookie: a=1\r\nx-two: two\r\nX-One: 11\r\nSet-Cookie: b=2; path=/\r\nLast-Modified: Sun, 06 Nov 1994 08:49:37 GMT\r\nX-Number: 77\r\nContent-Length: 12\r\n\r\n");
    auto raw = info(r, HTTP_QUERY_RAW_HEADERS);
    SAYS(raw.substr(0, 34), std::string("HTTP/1.1 200 All Right\0content-TYP", 34));
    SAYS(info(r, HTTP_QUERY_STATUS_CODE), "200");
    SAYS(info(r, HTTP_QUERY_STATUS_TEXT), "All Right");
    SAYS(info(r, HTTP_QUERY_VERSION), "HTTP/1.1");
    SAYS(info(r, HTTP_QUERY_CONTENT_TYPE), "text/plain");
    SAYS(info(r, HTTP_QUERY_SET_COOKIE), "a=1");
    SAYS(info(r, HTTP_QUERY_SET_COOKIE, 1), "b=2; path=/");
    SAYS(info(r, HTTP_QUERY_SET_COOKIE, 2), "error 12150");
    SAYS(info(r, HTTP_QUERY_REFRESH), "error 12150");
    char b[64] = "x-one";
    DWORD n = sizeof b, index = 0;
    CHECK(HttpQueryInfoA(r, HTTP_QUERY_CUSTOM, b, &n, &index));
    SAYS(b, "1");
    IS(index, 1);
    strcpy(b, "X-One"); n = sizeof b;
    CHECK(HttpQueryInfoA(r, HTTP_QUERY_CUSTOM, b, &n, &index));
    SAYS(b, "11");
    strcpy(b, "X-One"); n = sizeof b;
    FAILS(HttpQueryInfoA(r, HTTP_QUERY_CUSTOM, b, &n, &index), ERROR_HTTP_HEADER_NOT_FOUND);
    strcpy(b, "X-Number"); n = sizeof b;
    CHECK(HttpQueryInfoA(r, HTTP_QUERY_CUSTOM | HTTP_QUERY_FLAG_NUMBER, b, &n, nullptr));
    IS(*(DWORD *)b, 77);
    IS(n, 4);
    SYSTEMTIME t = {};
    n = sizeof t;
    CHECK(HttpQueryInfoA(r, HTTP_QUERY_LAST_MODIFIED | HTTP_QUERY_FLAG_SYSTEMTIME, &t, &n, nullptr));
    IS(t.wYear * 10000 + t.wMonth * 100 + t.wDay, 19941106);
    IS(t.wHour * 10000 + t.wMinute * 100 + t.wSecond, 84937);
    IS(t.wDayOfWeek, 0);
    // Sizes are in bytes: with the zero when it doesn't fit, else without.
    n = 4;
    FAILS(HttpQueryInfoA(r, HTTP_QUERY_CONTENT_TYPE, b, &n, nullptr), ERROR_INSUFFICIENT_BUFFER);
    IS(n, 11);
    CHECK(HttpQueryInfoA(r, HTTP_QUERY_CONTENT_TYPE, b, &n, nullptr));
    IS(n, 10);
    n = 0;
    FAILS(HttpQueryInfoW(r, HTTP_QUERY_CONTENT_TYPE, nullptr, &n, nullptr), ERROR_INSUFFICIENT_BUFFER);
    IS(n, 22);
    wchar_t w[32];
    CHECK(HttpQueryInfoW(r, HTTP_QUERY_CONTENT_TYPE, w, &n, nullptr));
    IS(n, 20);
    SAYS(narrow(w), "text/plain");
    n = 2;
    FAILS(HttpQueryInfoA(r, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, b, &n, nullptr), ERROR_INSUFFICIENT_BUFFER);
    IS(n, 4);
    SAYS(read_all(r, 5), "hello, world");
}

static void sending() {
    Request r("http", "POST", "/echo?a=b c");
    CHECK(HttpAddRequestHeadersA(r, "X-First: 1\r\nX-Second: 2\r\n", (DWORD)-1, HTTP_ADDREQ_FLAG_ADD));
    FAILS(HttpAddRequestHeadersA(r, "X-First: 9", (DWORD)-1, HTTP_ADDREQ_FLAG_ADD_IF_NEW), ERROR_HTTP_HEADER_ALREADY_EXISTS);
    CHECK(HttpAddRequestHeadersA(r, "X-First: one", (DWORD)-1, HTTP_ADDREQ_FLAG_REPLACE));
    CHECK(HttpAddRequestHeadersA(r, "X-Second: three", (DWORD)-1, HTTP_ADDREQ_FLAG_COALESCE_WITH_COMMA));
    FAILS(HttpAddRequestHeadersA(r, "X-Third: 3", (DWORD)-1, HTTP_ADDREQ_FLAG_REPLACE), ERROR_HTTP_HEADER_NOT_FOUND);
    FAILS(HttpAddRequestHeadersA(r, "no header", (DWORD)-1, HTTP_ADDREQ_FLAG_ADD), ERROR_HTTP_INVALID_HEADER);
    SAYS(info(r, HTTP_QUERY_RAW_HEADERS_CRLF | HTTP_QUERY_FLAG_REQUEST_HEADERS), "POST /echo?a=b%20c HTTP/1.1\r\nX-First: one\r\nX-Second: 2, three\r\n\r\n");
    CHECK(HttpSendRequestA(r, "Content-Type: a/b\r\n", (DWORD)-1, (void *)"the body", 8));
    auto t = read_all(r);
    CHECK(t.rfind("POST /echo?a=b%20c HTTP/1.1\r\n", 0) == 0);
    CHECK(has(t, "\r\nX-First: one\r\nX-Second: 2, three\r\nContent-Type: a/b\r\n"));
    CHECK(has(t, "\r\nUser-Agent: Mast test/1.0\r\n"));
    CHECK(has(t, "\r\nHost: 127.0.0.1:" + std::to_string(ports["http"]) + "\r\n"));
    CHECK(has(t, "\r\nContent-Length: 8\r\n"));
    CHECK(has(t, "\r\n\r\nthe body"));
    CHECK(!has(t, "Accept"));
    // Again on the same handle.
    CHECK(HttpSendRequestW(r, L"X-Again: yes", (DWORD)-1, nullptr, 0));
    t = read_all(r);
    CHECK(has(t, "\r\nX-Again: yes\r\n"));
    CHECK(has(t, "\r\nContent-Length: 0\r\n"));
    // Accept, Referer and versions.
    HINTERNET c = InternetConnectW(session, L"127.0.0.1", (INTERNET_PORT)ports["http"], nullptr, nullptr, INTERNET_SERVICE_HTTP, 0, 0);
    const wchar_t *kinds[] = { L"text/*", L"image/png", nullptr };
    HINTERNET q = HttpOpenRequestW(c, L"PUT", L"echo", L"HTTP/1.0", L"http://from.test/", kinds, INTERNET_FLAG_PRAGMA_NOCACHE, 0);
    CHECK(HttpSendRequestW(q, nullptr, 0, nullptr, 0));
    t = read_all(q);
    CHECK(t.rfind("PUT /echo HTTP/1.0\r\n", 0) == 0);
    CHECK(has(t, "\r\nAccept: text/*, image/png\r\nReferer: http://from.test/\r\n"));
    CHECK(has(t, "\r\nPragma: no-cache\r\n"));
    InternetCloseHandle(c);
    FAILS(HttpSendRequestW(q, nullptr, 0, nullptr, 0), ERROR_INVALID_HANDLE);      // closed with its parent
}

static void parts() {
    Request r("http", "POST", "/count");
    INTERNET_BUFFERSA b = {};
    std::string all(1000000, 0);
    for (size_t i = 0; i < all.size(); i++) all[i] = (char)big_byte(i);
    b.dwStructSize = sizeof b;
    b.lpvBuffer = &all[0]; b.dwBufferLength = 1000; b.dwBufferTotal = (DWORD)all.size();
    CHECK(HttpSendRequestExA(r, &b, nullptr, 0, 0));
    DWORD put;
    for (size_t at = 1000; at < all.size(); at += put) if (!InternetWriteFile(r, &all[at], (DWORD)std::min((size_t)77777, all.size() - at), &put)) { CHECK(!"written"); break; }
    CHECK(HttpEndRequestA(r, nullptr, 0, 0));
    IS(status(r), 200);
    SAYS(read_all(r), "1000000 1");
    Request q("http", "POST", "/echo");
    INTERNET_BUFFERSW w = {};
    w.dwStructSize = sizeof w;
    w.lpcszHeader = L"Transfer-Encoding: chunked"; w.dwHeadersLength = (DWORD)-1;
    CHECK(HttpSendRequestExW(q, &w, nullptr, 0, 0));
    CHECK(InternetWriteFile(q, "4\r\nabcd\r\n0\r\n\r\n", 14, &put));
    CHECK(HttpEndRequestW(q, nullptr, 0, 0));
    auto t = read_all(q);
    CHECK(has(t, "\r\n\r\nabcd"));
    CHECK(!has(t, "Content-Length"));
    b.dwStructSize = 1;
    FAILS(HttpSendRequestExA(r, &b, nullptr, 0, 0), ERROR_INVALID_PARAMETER);
}

static std::string get(const std::string &path, DWORD flags = 0, const char *server = "http", DWORD *error = nullptr) {
    Request r(server, "GET", path, flags);
    if (!HttpSendRequestA(r, nullptr, 0, nullptr, 0)) { if (error) *error = GetLastError(); return "error " + std::to_string(GetLastError()); }
    return std::to_string(status(r)) + " " + read_all(r);
}
static void bodies() {
    SAYS(get("/chunked"), "200 hello, world");
    SAYS(get("/open"), "200 until the end");
    SAYS(get("/early"), "200 late");
    SAYS(get("/status/204"), "204 ");
    SAYS(get("/status/304"), "304 ");
    SAYS(get("/status/500"), "500 status");
    SAYS(get("/nothing"), "error 12030");
    SAYS(get("/garbage"), "error 12152");
    Request r("http", "HEAD", "/big?5000");
    CHECK(HttpSendRequestA(r, nullptr, 0, nullptr, 0));
    SAYS(info(r, HTTP_QUERY_CONTENT_LENGTH), "5000");
    SAYS(read_all(r), "");
    Request q("http", "GET", "/short");
    CHECK(HttpSendRequestA(q, nullptr, 0, nullptr, 0));
    char b[200];
    DWORD n = 77;
    BOOL good = InternetReadFile(q, b, sizeof b, &n);
    CHECK(!good || n == 5);                                     // the five bytes, or that the rest is missing
    if (good) FAILS(InternetReadFile(q, b, sizeof b, &n), ERROR_INTERNET_CONNECTION_ABORTED);
    // What there is, without taking it.
    Request a("http", "GET", "/plain");
    FAILS(InternetReadFile(a, b, sizeof b, &n), ERROR_INTERNET_INCORRECT_HANDLE_STATE);
    CHECK(HttpSendRequestA(a, nullptr, 0, nullptr, 0));
    CHECK(InternetQueryDataAvailable(a, &n, 0, 0));
    IS(n, 12);
    INTERNET_BUFFERSA i = {};
    i.dwStructSize = sizeof i; i.lpvBuffer = b; i.dwBufferLength = 5;
    CHECK(InternetReadFileExA(a, &i, 0, 0));
    IS(i.dwBufferLength, 5);
    SAYS(std::string(b, 5), "hello");
    SAYS(read_all(a), ", world");
    CHECK(InternetQueryDataAvailable(a, &n, 0, 0));
    IS(n, 0);
}

static void redirects() {
    Request r("http", "GET", "/redirect/3");
    CHECK(HttpSendRequestA(r, nullptr, 0, nullptr, 0));
    IS(status(r), 200);
    char b[256];
    DWORD n = sizeof b;
    CHECK(InternetQueryOptionA(r, INTERNET_OPTION_URL, b, &n));
    SAYS(b, url("http", "/echo"));
    SAYS(get("/redirect/3", INTERNET_FLAG_NO_AUTO_REDIRECT), "302 moved");
    SAYS(get("/redirect/200"), "error 12156");
    for (int code : { 301, 302, 303, 307 }) {
        Request p("http", "POST", "/to?" + std::to_string(code) + ",/echo");
        CHECK(HttpSendRequestA(p, nullptr, 0, (void *)"data", 4));
        auto t = read_all(p);
        CHECK(t.rfind(code == 307 ? "POST /echo " : "GET /echo ", 0) == 0);
        CHECK(has(t, "\r\n\r\ndata") == (code == 307));
    }
    SAYS(get("/to?302,ftp://x.test/"), "error 12156");
}

static void files() {
    // Big bodies, and positions in them.
    Request r("http", "GET", "/big?30000000", INTERNET_FLAG_RELOAD);
    CHECK(HttpSendRequestA(r, nullptr, 0, nullptr, 0));
    std::vector<unsigned char> b(1 << 20);
    uint64_t at = 0;
    DWORD n;
    bool good = true, full = true;
    while (InternetReadFile(r, b.data(), (DWORD)b.size(), &n) && n) { for (DWORD i = 0; i < n; i++) good &= b[i] == big_byte(at + i); at += n; full &= n == b.size() || at == 30000000; }
    CHECK(good);
    CHECK(full);
    IS(at, 30000000);
    for (const char *path : { "/big?1000000", "/big?1000000&norange" }) {
        Request q("http", "GET", path);
        CHECK(HttpSendRequestA(q, nullptr, 0, nullptr, 0));
        CHECK(InternetReadFile(q, b.data(), 100, &n));
        IS(InternetSetFilePointer(q, 0, nullptr, FILE_CURRENT, 0), 100);
        IS(InternetSetFilePointer(q, 500000, nullptr, FILE_BEGIN, 0), 500000);
        CHECK(InternetReadFile(q, b.data(), 10, &n));
        IS(n, 10);
        IS(b[0], big_byte(500000));
        IS(InternetSetFilePointer(q, -5, nullptr, FILE_END, 0), 999995);
        CHECK(InternetReadFile(q, b.data(), 10, &n));
        IS(n, 5);
        IS(b[4], big_byte(999999));
        IS(InternetSetFilePointer(q, 7, nullptr, FILE_BEGIN, 0), 7);
        CHECK(InternetReadFile(q, b.data(), 1, &n));
        IS(b[0], big_byte(7));
        IS(InternetSetFilePointer(q, -1, nullptr, FILE_CURRENT, 0), 7);
        IS(InternetSetFilePointer(q, -100, nullptr, FILE_CURRENT, 0), INVALID_SET_FILE_POINTER);
        IS(GetLastError(), ERROR_NEGATIVE_SEEK);
        SAYS(info(q, HTTP_QUERY_CONTENT_LENGTH), "1000000");
    }
    CHECK(get("/ranges") != "200 0");
}

static void decoding() {
    std::string plain;
    for (int i = 0; i < 1000; i++) plain += "squeezed ";
    Request r("http", "GET", "/gzip");
    CHECK(HttpSendRequestA(r, nullptr, 0, nullptr, 0));
    auto raw = read_all(r);
    CHECK(raw.size() > 2 && raw.size() < 500 && raw[0] == 0x1F && (unsigned char)raw[1] == 0x8B);     // as it came
    SAYS(info(r, HTTP_QUERY_CONTENT_ENCODING), "gzip");
    char asked[32] = "X-Asked";
    DWORD n = sizeof asked;
    CHECK(HttpQueryInfoA(r, HTTP_QUERY_CUSTOM, asked, &n, nullptr));
    SAYS(asked, "none");
    for (const char *path : { "/gzip", "/deflate" }) {
        Request q("http", "GET", path);
        BOOL on = TRUE;
        CHECK(InternetSetOptionA(q, INTERNET_OPTION_HTTP_DECODING, &on, sizeof on));
        CHECK(HttpSendRequestA(q, "Accept-Encoding: gzip, deflate", (DWORD)-1, nullptr, 0));
        SAYS(info(q, HTTP_QUERY_CONTENT_ENCODING), "error 12150");
        SAYS(info(q, HTTP_QUERY_CONTENT_LENGTH), "error 12150");
        SAYS(read_all(q, 1000), plain);
    }
    Request q("http", "GET", "/not-gzip");
    BOOL on = TRUE;
    CHECK(InternetSetOptionA(q, INTERNET_OPTION_HTTP_DECODING, &on, sizeof on));
    if (HttpSendRequestA(q, "Accept-Encoding: gzip", (DWORD)-1, nullptr, 0)) FAILS(InternetReadFile(q, asked, sizeof asked, &n), 12175);
}

static void logins() {
    SAYS(get("/basic"), "401 out");
    auto as_user = [](const char *path, const char *user, const char *pass, DWORD flags) {
        HINTERNET c = InternetConnectA(session, "127.0.0.1", (INTERNET_PORT)ports["http"], user, pass, INTERNET_SERVICE_HTTP, 0, 0);
        HINTERNET r = HttpOpenRequestA(c, "GET", path, nullptr, nullptr, nullptr, flags, 0);
        CHECK(HttpSendRequestA(r, nullptr, 0, nullptr, 0));
        auto t = std::to_string(status(r)) + " " + read_all(r);
        InternetCloseHandle(c);
        return t;
    };
    SAYS(as_user("/basic", "user", "secret", 0), "200 in");
    SAYS(as_user("/basic", "user", "wrong", 0), "401 out");
    SAYS(as_user("/basic", "user", "secret", INTERNET_FLAG_NO_AUTH), "401 out");
    SAYS(as_user("/digest", "user", "secret", 0), "200 in");
    SAYS(as_user("/digest", "user", "wrong", 0), "401 out");
    SAYS(as_user("/ntlm", "user", "secret", 0), "401 out: password");
    // NTLM, or what a server has instead of it, is chosen by itself.
    auto t = as_user("/ntlm", "TESTS\\J\xC3\xB6RG", "P\xC3\xA4ssword 1", 0);
    SAYS(t.substr(0, 16), "200 TESTS\\J\xC3\xB6RG ");
    t = as_user("/ntlm/kerberos", "TESTS\\J\xC3\xB6RG", "P\xC3\xA4ssword 1", 0);
    SAYS(t.substr(0, 16), "200 TESTS\\J\xC3\xB6RG ");
    // By options after the first answer, on the same request.
    Request r("http", "GET", "/basic");
    CHECK(HttpSendRequestA(r, nullptr, 0, nullptr, 0));
    IS(status(r), 401);
    CHECK(InternetSetOptionA(r, INTERNET_OPTION_USERNAME, (void *)"user", 4));
    CHECK(InternetSetOptionW(r, INTERNET_OPTION_PASSWORD, (void *)L"secret", 6));
    CHECK(HttpSendRequestA(r, nullptr, 0, nullptr, 0));
    IS(status(r), 200);
}

static void cookies() {
    InternetSetOptionA(nullptr, INTERNET_OPTION_END_BROWSER_SESSION, nullptr, 0);
    auto here = url("http", "/");
    get("/cookies/set");
    auto t = get("/cookies");
    CHECK(has(t, "session=s1") && has(t, "hidden=h1") && has(t, "lasting=l"));
    CHECK(!has(t, "safe") && !has(t, "deep") && !has(t, "other"));
    CHECK(has(get("/cookies/deep/x"), "deep=d"));
    SAYS(get("/cookies", INTERNET_FLAG_NO_COOKIES), "200 none");
    char b[256];
    DWORD n = sizeof b;
    CHECK(InternetGetCookieA(here.c_str(), nullptr, b, &n));
    CHECK(has(b, "session=s1") && !has(b, "hidden"));           // no HttpOnly ones
    IS(n, strlen(b) + 1);
    n = sizeof b;
    CHECK(InternetGetCookieExA(here.c_str(), "hidden", b, &n, INTERNET_COOKIE_HTTPONLY, nullptr));
    SAYS(b, "hidden=h1");
    n = 3;
    FAILS(InternetGetCookieExA(here.c_str(), "session", b, &n, 0, nullptr), ERROR_INSUFFICIENT_BUFFER);
    IS(n, 11);
    n = 0;
    CHECK(InternetGetCookieExW(widen(here).c_str(), L"session", nullptr, &n, 0, nullptr));
    IS(n, 22);
    n = sizeof b;
    FAILS(InternetGetCookieExA(here.c_str(), "nosuch", b, &n, 0, nullptr), ERROR_NO_MORE_ITEMS);
    FAILS(InternetGetCookieA(nullptr, nullptr, b, &n), ERROR_INVALID_PARAMETER);
    CHECK(InternetSetCookieA(here.c_str(), "mine", "m; path=/"));
    CHECK(InternetSetCookieA(here.c_str(), nullptr, "whole=w; path=/"));
    IS(InternetSetCookieExW(widen(here).c_str(), L"third", L"3; path=/", 0, 0), COOKIE_STATE_ACCEPT);
    t = get("/cookies");
    CHECK(has(t, "mine=m") && has(t, "whole=w") && has(t, "third=3"));
    CHECK(InternetSetCookieA(here.c_str(), "mine", "; path=/; expires=Sat, 01-Jan-2000 00:00:00 GMT"));
    CHECK(!has(get("/cookies"), "mine"));
    CHECK(InternetSetOptionA(nullptr, INTERNET_OPTION_END_BROWSER_SESSION, nullptr, 0));
    SAYS(get("/cookies"), "200 lasting=l");
    CHECK(InternetSetCookieA(here.c_str(), "lasting", "; path=/; expires=Sat, 01-Jan-2000 00:00:00 GMT"));
    SAYS(get("/cookies"), "200 none");
}

static std::string secure(const char *server, DWORD flags, DWORD option = 0) {
    Request r(server, "GET", "/plain", INTERNET_FLAG_SECURE | flags);
    if (option) CHECK(InternetSetOptionA(r, INTERNET_OPTION_SECURITY_FLAGS, &option, sizeof option));
    if (!HttpSendRequestA(r, nullptr, 0, nullptr, 0)) return "error " + std::to_string(GetLastError());
    DWORD v = 0, n = sizeof v;
    CHECK(InternetQueryOptionA(r, INTERNET_OPTION_SECURITY_FLAGS, &v, &n));
    CHECK(v & SECURITY_FLAG_SECURE);
    CHECK(InternetQueryOptionA(r, INTERNET_OPTION_SECURITY_KEY_BITNESS, &v, &n));
    CHECK(v == 128 || v == 256);
    INTERNET_CERTIFICATE_INFO i;
    n = sizeof i;
    CHECK(InternetQueryOptionA(r, INTERNET_OPTION_SECURITY_CERTIFICATE_STRUCT, &i, &n));
    CHECK(has(i.lpszSubjectInfo, server));
    CHECK(has(i.lpszIssuerInfo, "Mast Test CA"));
    LocalFree(i.lpszSubjectInfo); LocalFree(i.lpszIssuerInfo);
    return read_all(r);
}
static void certificates() {
    SAYS(secure("good", 0), "error 12045");                     // the tests' own authority
    SAYS(secure("good", 0, SECURITY_FLAG_IGNORE_UNKNOWN_CA), "hello, world");
    SAYS(secure("good", 0), "error 12045");                     // ignored for that request alone
    SAYS(secure("other", 0, SECURITY_FLAG_IGNORE_UNKNOWN_CA), "error 12038");
    SAYS(secure("other", INTERNET_FLAG_IGNORE_CERT_CN_INVALID, SECURITY_FLAG_IGNORE_UNKNOWN_CA), "hello, world");
    SAYS(secure("expired", 0, SECURITY_FLAG_IGNORE_UNKNOWN_CA), "error 12037");
    SAYS(secure("expired", INTERNET_FLAG_IGNORE_CERT_DATE_INVALID, SECURITY_FLAG_IGNORE_UNKNOWN_CA), "hello, world");
    SAYS(secure("http", 0).substr(0, 8), "error 12");           // no TLS there
    // Between http and https.
    Request r("http", "GET", "/to?302," + url("good", "/echo"));
    DWORD v = SECURITY_FLAG_IGNORE_UNKNOWN_CA;
    CHECK(InternetSetOptionA(r, INTERNET_OPTION_SECURITY_FLAGS, &v, sizeof v));
    CHECK(HttpSendRequestA(r, nullptr, 0, nullptr, 0));
    IS(status(r), 200);
    for (DWORD f : { 0ul, (DWORD)INTERNET_FLAG_IGNORE_REDIRECT_TO_HTTP }) {
        Request q("good", "GET", "/to?302," + url("http", "/plain"), INTERNET_FLAG_SECURE | f);
        CHECK(InternetSetOptionA(q, INTERNET_OPTION_SECURITY_FLAGS, &v, sizeof v));
        if (f) CHECK(HttpSendRequestA(q, nullptr, 0, nullptr, 0)); else FAILS(HttpSendRequestA(q, nullptr, 0, nullptr, 0), ERROR_INTERNET_HTTPS_TO_HTTP_ON_REDIR);
    }
}

// The program's own certificates: the server's question ends the first request, and the second goes on with one, or without.
static void identities() {
    PCCERT_CONTEXT client = own_certificate("client");
    DWORD ignore = SECURITY_FLAG_IGNORE_UNKNOWN_CA;
    char b[64];
    DWORD n;
    for (const char *server : { "demands", "asks" }) for (bool with : { true, false }) {
        Request r(server, "GET", "/who", INTERNET_FLAG_SECURE);
        CHECK(InternetSetOptionA(r, INTERNET_OPTION_SECURITY_FLAGS, &ignore, sizeof ignore));
        FAILS(HttpSendRequestA(r, nullptr, 0, nullptr, 0), ERROR_INTERNET_CLIENT_AUTH_CERT_NEEDED);
        if (with) CHECK(InternetSetOptionA(r, INTERNET_OPTION_CLIENT_CERT_CONTEXT, (void *)client, sizeof *client));
        if (!with && !strcmp(server, "demands")) { FAILS(HttpSendRequestA(r, nullptr, 0, nullptr, 0), ERROR_INTERNET_CLIENT_AUTH_CERT_NEEDED); continue; }
        CHECK(HttpSendRequestA(r, nullptr, 0, nullptr, 0));
        CHECK(InternetReadFile(r, b, sizeof b, &n));
        SAYS(std::string(b, std::min(n, 7ul)), with ? "client " : "nobody ");
    }
    CertFreeCertificateContext(client);
}

static void http2() {
    DWORD ignore = SECURITY_FLAG_IGNORE_UNKNOWN_CA, protocols = 2, used = 0, n;      // HTTP_PROTOCOL_FLAG_HTTP2
    auto ask = [&](const char *server, const char *path, bool wanted, const char *verb = "GET", const std::string &body = "") {
        Request r(server, verb, path, INTERNET_FLAG_SECURE | INTERNET_FLAG_RELOAD);
        CHECK(InternetSetOptionA(r, INTERNET_OPTION_SECURITY_FLAGS, &ignore, sizeof ignore));
        if (wanted) CHECK(InternetSetOptionA(r, INTERNET_OPTION_ENABLE_HTTP_PROTOCOL, &protocols, sizeof protocols));
        if (!HttpSendRequestA(r, nullptr, 0, (void *)body.data(), (DWORD)body.size())) return "error " + std::to_string(GetLastError());
        CHECK(InternetQueryOptionA(r, INTERNET_OPTION_HTTP_PROTOCOL_USED, &used, &(n = sizeof used)));
        return std::to_string(status(r)) + " " + read_all(r);
    };
    SAYS(ask("two", "/plain", false), "200 hello, world");
    IS(used, 0);
    SAYS(ask("two", "/plain", true), "200 hello, world");
    IS(used, 2);
    SAYS(ask("good", "/plain", true).substr(0, 4), "200 ");
    IS(used, 0);
    auto same = ask("two", "/number", true);
    SAYS(ask("two", "/number", true), same);
    SAYS(ask("two", "/to?/plain", true), "200 hello, world");
    SAYS(ask("two", "/frames", true), "200 one two");
    SAYS(ask("two", "/older", true).substr(0, 4), "404 ");     // as HTTP/1.1 has no such page
    IS(used, 0);
    std::string big(500000, 0);
    for (size_t i = 0; i < big.size(); i++) big[i] = (char)(i * 7 + i / 251);
    SAYS(ask("two", "/count", true, "POST", big), "200 500000 1");
    SAYS(ask("two", "/wrong/lines", true).substr(0, 6), "error ");
    // It is a session's setting too.
    HINTERNET old = session;
    session = InternetOpenA(AGENT, INTERNET_OPEN_TYPE_DIRECT, nullptr, nullptr, 0);
    CHECK(InternetSetOptionA(session, INTERNET_OPTION_ENABLE_HTTP_PROTOCOL, &protocols, sizeof protocols));
    SAYS(ask("two", "/plain", false), "200 hello, world");
    IS(used, 2);
    InternetCloseHandle(session);
    session = old;
}

// FTP, whose server is ftp.py. Each connection finds its files anew.
static std::string reply() {
    DWORD e = 0, n = 0;
    char b[1024];
    if (InternetGetLastResponseInfoA(&e, nullptr, &n)) return "";
    IS(GetLastError(), ERROR_INSUFFICIENT_BUFFER);
    CHECK(n < sizeof b);
    CHECK(InternetGetLastResponseInfoA(&e, b, &n) && n == strlen(b));
    return b;
}
static std::string listed(HINTERNET c, const char *what) {
    WIN32_FIND_DATAA d;
    HINTERNET f = FtpFindFirstFileA(c, what, &d, INTERNET_FLAG_RELOAD, 0);
    if (!f) return "error " + std::to_string(GetLastError());
    std::string t;
    do {
        SYSTEMTIME s;
        FileTimeToSystemTime(&d.ftLastWriteTime, &s);
        char b[400];
        snprintf(b, sizeof b, "%s %s%llu %04d-%02d-%02d %02d:%02d;", d.cFileName, d.dwFileAttributes == FILE_ATTRIBUTE_DIRECTORY ? "folder " : "", (unsigned long long)d.nFileSizeHigh << 32 | d.nFileSizeLow, s.wYear, s.wMonth, s.wDay, s.wHour, s.wMinute);
        t += b;
    } while (InternetFindNextFileA(f, &d));
    IS(GetLastError(), ERROR_NO_MORE_FILES);
    CHECK(InternetCloseHandle(f));
    return t;
}
static std::string contents(const char *path) {
    std::string t;
    if (FILE *f = fopen(path, "rb")) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f))) t.append(b, n); fclose(f); } else t = "no file";
    return t;
}
static void ftp() {
    auto port = (INTERNET_PORT)ports["ftp"];
    FAILS(InternetConnectA(session, "127.0.0.1", port, "nobody", "x", INTERNET_SERVICE_FTP, 0, 0), ERROR_INTERNET_INCORRECT_USER_NAME);
    FAILS(InternetConnectA(session, "127.0.0.1", port, "anonymous", "x", INTERNET_SERVICE_FTP, 0, 0), ERROR_INTERNET_INCORRECT_PASSWORD);
    SAYS(reply(), "530 Login incorrect.\r\n");
    FAILS(InternetConnectA(session, "127.0.0.1", port, nullptr, "x", INTERNET_SERVICE_FTP, 0, 0), ERROR_INVALID_PARAMETER);
    FAILS(InternetConnectA(session, "127.0.0.1", (INTERNET_PORT)ports["closed"], nullptr, nullptr, INTERNET_SERVICE_FTP, 0, 0), ERROR_INTERNET_CANNOT_CONNECT);
    HINTERNET w = InternetConnectW(session, L"127.0.0.1", port, L"J\xF6rg", L"geheim: /@", INTERNET_SERVICE_FTP, INTERNET_FLAG_PASSIVE, 0);
    CHECK(w);
    HINTERNET c = InternetConnectA(session, "127.0.0.1", port, nullptr, nullptr, INTERNET_SERVICE_FTP, 0, 0);
    CHECK(c);
    DWORD v = 0, n = sizeof v;
    CHECK(InternetQueryOptionA(c, INTERNET_OPTION_HANDLE_TYPE, &v, &n));
    IS(v, INTERNET_HANDLE_TYPE_CONNECT_FTP);
    FAILS(HttpOpenRequestA(c, "GET", "/", nullptr, nullptr, nullptr, 0, 0), ERROR_INTERNET_INCORRECT_HANDLE_TYPE);
    // Folders.
    char b[1000];
    CHECK(FtpCreateDirectoryA(c, "\\pub\\new \"one\""));
    CHECK(FtpSetCurrentDirectoryA(c, "pub/new \"one\""));
    n = sizeof b;
    CHECK(FtpGetCurrentDirectoryA(c, b, &n));
    SAYS(b, "/pub/new \"one\"");
    IS(n, strlen(b));
    n = 14;
    FAILS(FtpGetCurrentDirectoryA(c, b, &n), ERROR_INSUFFICIENT_BUFFER);
    IS(n, 15);
    WCHAR wide[100];
    n = 100;
    CHECK(FtpGetCurrentDirectoryW(c, wide, &n) && !wcscmp(wide, L"/pub/new \"one\""));
    CHECK(FtpSetCurrentDirectoryW(c, L"/"));
    CHECK(FtpRemoveDirectoryA(c, "pub/new \"one\""));
    FAILS(FtpRemoveDirectoryA(c, "pub/new \"one\""), ERROR_INTERNET_EXTENDED_ERROR);
    SAYS(reply(), "550 not there\r\n");
    // Two commands in one name are none.
    FAILS(FtpDeleteFileA(c, "x\r\nDELE small.txt"), ERROR_INVALID_PARAMETER);
    // Listings of two kinds, and what is found in them.
    SYSTEMTIME now;
    GetLocalTime(&now);
    auto all = listed(c, nullptr);
    SAYS(all.substr(0, all.find("now.log")), "folder folder 0 2020-01-31 00:00;small.txt 10 2021-02-03 00:00;more than 4 GB 5000000000 1999-12-31 00:00;link 9 2022-03-04 00:00;");
    snprintf(b, sizeof b, "now.log 0 %04d-%02d-%02d", now.wYear, now.wMonth, now.wDay);
    CHECK(has(all, b));
    SAYS(listed(c, "*.TXT"), "small.txt 10 2021-02-03 00:00;");
    SAYS(listed(c, "/f?lder"), "folder folder 0 2020-01-31 00:00;");
    CHECK(listed(c, "*.*") == all);
    SAYS(listed(c, "*.none"), "error 18");
    SAYS(listed(c, "none"), "error 12003");
    CHECK(FtpCommandA(c, FALSE, FTP_TRANSFER_TYPE_ASCII, "SITE dos", 0, nullptr));
    SAYS(listed(c, ""), "folder folder 0 2020-01-31 00:05;small.txt 10 2021-02-03 15:04;");
    WIN32_FIND_DATAW dw;
    HINTERNET f = FtpFindFirstFileW(c, L"small*", &dw, 0, 0);
    CHECK(f && !wcscmp(dw.cFileName, L"small.txt") && dw.nFileSizeLow == 10);
    FAILS(InternetFindNextFileW(f, &dw), ERROR_NO_MORE_FILES);
    InternetCloseHandle(f);
    // Reading.
    FAILS(FtpOpenFileA(c, "none", GENERIC_READ, FTP_TRANSFER_TYPE_BINARY, 0), ERROR_INTERNET_EXTENDED_ERROR);
    SAYS(reply(), "550 none: No such file or directory\r\n");
    FAILS(FtpOpenFileA(c, "small.txt", GENERIC_READ | GENERIC_WRITE, 0, 0), ERROR_INVALID_PARAMETER);
    f = FtpOpenFileA(c, "small.txt", GENERIC_READ, FTP_TRANSFER_TYPE_ASCII, 0);
    CHECK(f);
    IS(FtpGetFileSize(f, &v), 10);
    FAILS(FtpDeleteFileA(c, "small.txt"), ERROR_FTP_TRANSFER_IN_PROGRESS);
    FAILS(InternetWriteFile(f, "x", 1, &n), ERROR_INTERNET_INVALID_OPERATION);
    CHECK(InternetQueryDataAvailable(f, &n, 0, 0) && n == 10);
    SAYS(read_all(f), "one\r\ntwo\r\n");
    CHECK(InternetReadFile(f, b, 1, &n) && n == 0);
    CHECK(InternetCloseHandle(f));
    std::string big(1024000, 0);
    for (size_t i = 0; i < big.size(); i++) big[i] = (char)i;
    CHECK(FtpSetCurrentDirectoryA(c, "/pub/deep"));
    f = FtpOpenFileA(c, "a b.bin", GENERIC_READ, FTP_TRANSFER_TYPE_BINARY, 0);
    IS(FtpGetFileSize(f, nullptr), big.size());
    CHECK(read_all(f) == big);
    CHECK(InternetCloseHandle(f));
    // One that is closed before its end leaves the connection as it was, also with EPSV.
    CHECK(FtpCommandA(c, FALSE, 0, "SITE epsv", 0, nullptr));
    f = FtpOpenFileA(c, "a b.bin", GENERIC_READ, FTP_TRANSFER_TYPE_BINARY, 0);
    CHECK(InternetReadFile(f, b, 10, &n) && n == 10);
    CHECK(InternetCloseHandle(f));
    CHECK(FtpSetCurrentDirectoryA(c, "/"));
    // Writing.
    f = FtpOpenFileA(c, "up.bin", GENERIC_WRITE, FTP_TRANSFER_TYPE_BINARY, 0);
    FAILS(InternetReadFile(f, b, 1, &n), ERROR_INTERNET_INVALID_OPERATION);
    for (size_t at = 0; at < big.size(); at += n) if (!InternetWriteFile(f, &big[at], (DWORD)std::min<size_t>(100000, big.size() - at), &n)) { CHECK(!"written"); break; }
    CHECK(InternetCloseHandle(f));
    FAILS(FtpOpenFileA(c, "forbidden", GENERIC_WRITE, FTP_TRANSFER_TYPE_BINARY, 0), ERROR_INTERNET_EXTENDED_ERROR);
    f = FtpOpenFileA(c, "full", GENERIC_WRITE, FTP_TRANSFER_TYPE_BINARY, 0);
    CHECK(InternetWriteFile(f, "x", 1, &n));
    FAILS(InternetCloseHandle(f), ERROR_INTERNET_EXTENDED_ERROR);
    // Whole files, to and from the program's own.
    CHECK(FtpRenameFileA(c, "up.bin", "pub/up.bin"));
    CHECK(FtpGetFileA(c, "pub/up.bin", "down.bin", TRUE, FILE_ATTRIBUTE_NORMAL, FTP_TRANSFER_TYPE_BINARY, 0));
    CHECK(contents("down.bin") == big);
    FAILS(FtpGetFileA(c, "pub/up.bin", "down.bin", TRUE, FILE_ATTRIBUTE_NORMAL, FTP_TRANSFER_TYPE_BINARY, 0), ERROR_FILE_EXISTS);
    FAILS(FtpGetFileW(c, L"none", L"down.bin", FALSE, FILE_ATTRIBUTE_NORMAL, FTP_TRANSFER_TYPE_BINARY, 0), ERROR_INTERNET_EXTENDED_ERROR);
    CHECK(contents("down.bin") == big);
    CHECK(FtpPutFileA(c, "down.bin", "again.bin", FTP_TRANSFER_TYPE_BINARY, 0));
    CHECK(FtpGetFileW(c, L"again.bin", L"down.bin", FALSE, FILE_ATTRIBUTE_NORMAL, FTP_TRANSFER_TYPE_BINARY, 0));
    CHECK(contents("down.bin") == big);
    FAILS(FtpPutFileA(c, "nothing.bin", "x", FTP_TRANSFER_TYPE_BINARY, 0), ERROR_FILE_NOT_FOUND);
    FAILS(FtpPutFileA(c, "down.bin", "full", FTP_TRANSFER_TYPE_BINARY, 0), ERROR_INTERNET_EXTENDED_ERROR);
    DeleteFileA("down.bin");
    CHECK(FtpDeleteFileA(c, "again.bin"));
    // Any command.
    CHECK(FtpCommandA(c, FALSE, FTP_TRANSFER_TYPE_BINARY, "TYPE I", 0, nullptr));
    CHECK(FtpCommandA(c, FALSE, FTP_TRANSFER_TYPE_BINARY, "SIZE pub/up.bin", 0, nullptr));
    SAYS(reply(), "213 1024000\r\n");
    FAILS(FtpCommandA(c, FALSE, FTP_TRANSFER_TYPE_BINARY, "NONSENSE", 0, nullptr), ERROR_INTERNET_EXTENDED_ERROR);
    f = nullptr;
    CHECK(FtpCommandA(c, TRUE, FTP_TRANSFER_TYPE_ASCII, "RETR small.txt", 0, &f) && f);
    SAYS(read_all(f), "one\r\ntwo\r\n");
    CHECK(InternetCloseHandle(f));
    get("/counted?ftp+QUIT");
    CHECK(InternetCloseHandle(w));
    CHECK(InternetCloseHandle(c));
    int left = 0;
    for (int i = 0; i < 100 && left < 2; i++) { left += atoi(get("/counted?ftp+QUIT").c_str() + strlen("200 ")); Sleep(20); }
    IS(left, 2);
    // By URL.
    auto at = [&](const std::string &who, const std::string &path, DWORD flags = 0) {
        HINTERNET h = InternetOpenUrlA(session, ("ftp://" + who + "127.0.0.1:" + std::to_string(port) + path).c_str(), nullptr, 0, flags, 0);
        if (!h) return "error " + std::to_string(GetLastError());
        auto t = read_all(h);
        CHECK(InternetCloseHandle(h));
        return t;
    };
    SAYS(at("", "/small.txt"), "one\r\ntwo\r\n");
    SAYS(at("J%C3%B6rg:geheim%3A%20%2F%40@", "/small.txt;type=a"), "one\r\ntwo\r\n");
    CHECK(at("", "/pub/deep/a%20b.bin") == big);
    SAYS(at("", "/none.txt"), "error 12003");
    SAYS(reply(), "550 none.txt: No such file or directory\r\n");
    SAYS(at("nobody@", "/small.txt"), "error 12013");
    CHECK(has(at("", "/"), "<a href=\"folder/\">folder/</a>") && has(at("", "/"), "<a href=\"more%20than%204%20GB\">more than 4 GB</a> 5000000000"));
    CHECK(has(at("", "/pub"), "<title>/pub</title>"));
    auto raw = at("", "/", INTERNET_FLAG_RAW_DATA);
    IS(raw.size(), 5 * sizeof(WIN32_FIND_DATAA));
    CHECK(!strcmp(((WIN32_FIND_DATAA *)raw.data())[1].cFileName, "small.txt"));
}

static void failures_() {
    SAYS(get("/", 0, "closed"), "error 12029");
    Request r("silent", "GET", "/");
    DWORD ms = 300, t = GetTickCount();
    CHECK(InternetSetOptionA(r, INTERNET_OPTION_RECEIVE_TIMEOUT, &ms, sizeof ms));
    FAILS(HttpSendRequestA(r, nullptr, 0, nullptr, 0), ERROR_INTERNET_TIMEOUT);
    t = GetTickCount() - t;
    CHECK(t >= 250 && t < 3000);
    FAILS(InternetReadFile((HINTERNET)0x1234, &ms, 4, &t), ERROR_INVALID_HANDLE);
    FAILS(InternetReadFile(session, &ms, 4, &t), ERROR_INTERNET_INCORRECT_HANDLE_TYPE);
    FAILS(InternetConnectA(session, nullptr, 0, nullptr, nullptr, INTERNET_SERVICE_HTTP, 0, 0), ERROR_INVALID_PARAMETER);
    FAILS(InternetConnectA(session, "127.0.0.1", 21, nullptr, nullptr, INTERNET_SERVICE_FTP, 0, 0), ERROR_INTERNET_CANNOT_CONNECT);
    FAILS(InternetOpenUrlA(session, "ftp://127.0.0.1/", nullptr, 0, 0, 0), ERROR_INTERNET_CANNOT_CONNECT);
    FAILS(InternetOpenUrlA(session, "nosuch://127.0.0.1/", nullptr, 0, 0, 0), ERROR_INTERNET_UNRECOGNIZED_SCHEME);
    FAILS(FtpDeleteFileA(session, "x"), ERROR_INTERNET_INCORRECT_HANDLE_TYPE);
    FAILS(FtpCommandA((HINTERNET)0x1234, FALSE, 0, "x", 0, nullptr), ERROR_INVALID_HANDLE);
    DWORD n = 0;
    char b[8];
    FAILS(GetUrlCacheEntryInfoA("http://127.0.0.1/", nullptr, &n), ERROR_FILE_NOT_FOUND);
    FAILS(FindFirstUrlCacheEntryA(nullptr, (INTERNET_CACHE_ENTRY_INFOA *)b, &n), ERROR_NO_MORE_ITEMS);
    FAILS(DeleteUrlCacheEntryA("http://127.0.0.1/"), ERROR_FILE_NOT_FOUND);
    CHECK(InternetCheckConnectionA(url("http", "/").c_str(), FLAG_ICC_FORCE_CONNECTION, 0));
    CHECK(!InternetCheckConnectionA(("http://127.0.0.1:" + std::to_string(ports["closed"])).c_str(), FLAG_ICC_FORCE_CONNECTION, 0));
}

static void options() {
    DWORD v = 0, n = sizeof v;
    CHECK(InternetQueryOptionA(session, INTERNET_OPTION_HANDLE_TYPE, &v, &n));
    IS(v, INTERNET_HANDLE_TYPE_INTERNET);
    Request r("http", "GET", "/plain");
    CHECK(InternetQueryOptionA(r.c, INTERNET_OPTION_HANDLE_TYPE, &v, &n));
    IS(v, INTERNET_HANDLE_TYPE_CONNECT_HTTP);
    CHECK(InternetQueryOptionA(r, INTERNET_OPTION_HANDLE_TYPE, &v, &n));
    IS(v, INTERNET_HANDLE_TYPE_HTTP_REQUEST);
    HINTERNET parent = nullptr;
    n = sizeof parent;
    CHECK(InternetQueryOptionA(r, INTERNET_OPTION_PARENT_HANDLE, &parent, &n));
    CHECK(parent == r.c);
    char b[256];
    n = 3;
    FAILS(InternetQueryOptionA(session, INTERNET_OPTION_USER_AGENT, b, &n), ERROR_INSUFFICIENT_BUFFER);
    IS(n, sizeof AGENT);
    CHECK(InternetQueryOptionA(session, INTERNET_OPTION_USER_AGENT, b, &n));
    SAYS(b, AGENT);
    IS(n, sizeof AGENT - 1);
    v = 1;
    FAILS(InternetSetOptionA(session, 9999, &v, sizeof v), ERROR_INTERNET_INVALID_OPTION);
    FAILS(InternetSetOptionA(session, INTERNET_OPTION_CONNECT_TIMEOUT, &v, 2), ERROR_INTERNET_BAD_OPTION_LENGTH);
    FAILS(InternetSetOptionA(r, INTERNET_OPTION_HANDLE_TYPE, &v, 4), ERROR_INTERNET_OPTION_NOT_SETTABLE);
    // Taken over from the session.
    HINTERNET s = InternetOpenA("other", INTERNET_OPEN_TYPE_DIRECT, nullptr, nullptr, 0);
    v = 1234;
    CHECK(InternetSetOptionA(s, INTERNET_OPTION_RECEIVE_TIMEOUT, &v, 4));
    Request q("http", "GET", "/plain", 0, s);
    n = 4;
    CHECK(InternetQueryOptionA(q, INTERNET_OPTION_RECEIVE_TIMEOUT, &v, &n));
    IS(v, 1234);
    INTERNET_PROXY_INFO *p = (INTERNET_PROXY_INFO *)b;
    n = sizeof b;
    CHECK(InternetQueryOptionA(s, INTERNET_OPTION_PROXY, p, &n));
    IS(p->dwAccessType, INTERNET_OPEN_TYPE_DIRECT);
    INTERNET_PER_CONN_OPTIONA o[2] = {};
    INTERNET_PER_CONN_OPTION_LISTA l = {};
    std::string proxy = "127.0.0.1:" + std::to_string(ports["proxy"]);
    o[0].dwOption = INTERNET_PER_CONN_FLAGS; o[0].Value.dwValue = PROXY_TYPE_PROXY;
    o[1].dwOption = INTERNET_PER_CONN_PROXY_SERVER; o[1].Value.pszValue = &proxy[0];
    l.dwSize = sizeof l; l.dwOptionCount = 2; l.pOptions = o;
    CHECK(InternetSetOptionA(s, INTERNET_OPTION_PER_CONNECTION_OPTION, &l, sizeof l));
    memset(o, 0, sizeof o);
    o[0].dwOption = INTERNET_PER_CONN_FLAGS; o[1].dwOption = INTERNET_PER_CONN_PROXY_SERVER;
    n = sizeof l;
    CHECK(InternetQueryOptionA(s, INTERNET_OPTION_PER_CONNECTION_OPTION, &l, &n));
    CHECK(o[0].Value.dwValue & PROXY_TYPE_PROXY);
    SAYS(o[1].Value.pszValue ? o[1].Value.pszValue : "none", proxy);
    GlobalFree(o[1].Value.pszValue);
    CHECK(InternetSetOptionA(nullptr, INTERNET_OPTION_SETTINGS_CHANGED, nullptr, 0));
    CHECK(InternetSetOptionA(nullptr, INTERNET_OPTION_REFRESH, nullptr, 0));
    InternetCloseHandle(s);
}

static std::string through(const std::string &proxy, const char *server, const std::string &host, const std::string &path, const char *user = nullptr, const char *bypass = nullptr) {
    HINTERNET s = InternetOpenA(AGENT, INTERNET_OPEN_TYPE_PROXY, proxy.c_str(), bypass, 0);
    bool tls = strcmp(server, "http");
    HINTERNET c = InternetConnectA(s, host.c_str(), (INTERNET_PORT)ports[server], nullptr, nullptr, INTERNET_SERVICE_HTTP, 0, 0);
    HINTERNET r = HttpOpenRequestA(c, "GET", path.c_str(), nullptr, nullptr, nullptr, tls ? INTERNET_FLAG_SECURE | INTERNET_FLAG_IGNORE_CERT_CN_INVALID : 0, 0);
    DWORD v = SECURITY_FLAG_IGNORE_UNKNOWN_CA;
    if (tls) InternetSetOptionA(r, INTERNET_OPTION_SECURITY_FLAGS, &v, 4);
    if (user) { InternetSetOptionA(r, INTERNET_OPTION_PROXY_USERNAME, (void *)user, (DWORD)strlen(user)); InternetSetOptionA(r, INTERNET_OPTION_PROXY_PASSWORD, (void *)"psecret", 7); }
    std::string t = HttpSendRequestA(r, nullptr, 0, nullptr, 0) ? std::to_string(status(r)) + " " + read_all(r) : "error " + std::to_string(GetLastError());
    InternetCloseHandle(s);
    return t;
}
static void proxies() {
    auto at = [](const char *p) { return "127.0.0.1:" + std::to_string(ports[p]); };
    auto t = through(at("proxy"), "http", "named.test", "/x");
    CHECK(t.rfind("200 GET http://named.test:" + std::to_string(ports["http"]) + "/x HTTP/1.1\r\n", 0) == 0);
    SAYS(through(at("proxy"), "good", "named.test", "/plain"), "200 hello, world");              // by CONNECT
    SAYS(through("http=" + at("proxy") + " https=" + at("proxy"), "good", "named.test", "/plain"), "200 hello, world");
    SAYS(through(at("proxy"), "good", "refused.test", "/plain").substr(0, 5), "error");
    SAYS(through(at("login"), "http", "named.test", "/x"), "407 who?");
    CHECK(through(at("login"), "http", "named.test", "/x", "puser").rfind("200 GET http://named", 0) == 0);
    SAYS(through(at("login"), "good", "named.test", "/plain", "puser"), "200 hello, world");
    SAYS(through("socks=" + at("socks"), "http", "named.test", "/plain"), "200 hello, world");
    SAYS(through("socks=" + at("socks"), "good", "named.test", "/plain"), "200 hello, world");
    SAYS(through(at("closed"), "http", "named.test", "/plain"), "error 12029");
    SAYS(through(at("closed"), "http", "127.0.0.1", "/plain", nullptr, "127.0.0.1"), "200 hello, world");
}

// Asynchronous use. The callback writes down what it is told.
struct Heard { HINTERNET h; DWORD_PTR context; DWORD status, n; std::string data; DWORD thread; };
static CRITICAL_SECTION heard_lock;
static std::vector<Heard> heard;
static HANDLE completed, closed_;
static DWORD_PTR last_result;
static DWORD last_error;
static void CALLBACK listener(HINTERNET h, DWORD_PTR context, DWORD status, void *info, DWORD n) {
    EnterCriticalSection(&heard_lock);
    heard.push_back({ h, context, status, n, info ? std::string((char *)info, n) : "", GetCurrentThreadId() });
    LeaveCriticalSection(&heard_lock);
    // Garry's Mod's was seen to write behind the four bytes that it gets. That must not reach anything of Mast's.
    if (status == INTERNET_STATUS_REQUEST_SENT || status == INTERNET_STATUS_RESPONSE_RECEIVED) for (int i = 1; i < 16; i++) ((volatile DWORD *)info)[i] = status;
    if (status == INTERNET_STATUS_REQUEST_COMPLETE) { auto *r = (INTERNET_ASYNC_RESULT *)info; last_result = r->dwResult; last_error = r->dwError; SetEvent(completed); }
    if (status == INTERNET_STATUS_HANDLE_CLOSING && *(HINTERNET *)info == h && context == 42) SetEvent(closed_);
}
static std::string sequence() {
    std::string t;
    EnterCriticalSection(&heard_lock);
    for (auto &h : heard) t += (t.empty() ? "" : " ") + std::to_string(h.status);
    heard.clear();
    LeaveCriticalSection(&heard_lock);
    return t;
}
static bool wait_done(HANDLE e = completed) { return WaitForSingleObject(e, 10000) == WAIT_OBJECT_0; }
static void async() {
    InitializeCriticalSection(&heard_lock);
    completed = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    closed_ = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    InternetSetOptionA(nullptr, INTERNET_OPTION_END_BROWSER_SESSION, nullptr, 0);        // no cookies, no connections
    HINTERNET s = InternetOpenA(AGENT, INTERNET_OPEN_TYPE_DIRECT, nullptr, nullptr, INTERNET_FLAG_ASYNC);
    CHECK(InternetSetStatusCallbackA(s, listener) == nullptr);
    CHECK(InternetSetStatusCallbackA(s, listener) == listener);
    {
        Request r("http", "GET", "/redirect/1", INTERNET_FLAG_NO_COOKIES, s, 42);
        SAYS(sequence(), "60 60");
        FAILS(HttpSendRequestA(r, nullptr, 0, nullptr, 0), ERROR_IO_PENDING);
        CHECK(wait_done());
        IS(last_result, TRUE);
        IS(last_error, 0);
        EnterCriticalSection(&heard_lock);
        for (auto &h : heard) { CHECK(h.h == r.r); IS(h.context, 42); CHECK(h.thread != GetCurrentThreadId()); if (h.status == INTERNET_STATUS_REDIRECT) SAYS(h.data.c_str(), url("http", "/echo")); }
        LeaveCriticalSection(&heard_lock);
        SAYS(sequence(), "10 11 20 21 30 31 40 41 110 30 31 40 41 100");
        IS(status(r), 200);
        char b[4096];
        DWORD n = 0;
        BOOL now = InternetReadFile(r, b, sizeof b, &n);
        if (!now) { IS(GetLastError(), ERROR_IO_PENDING); CHECK(wait_done()); IS(last_error, 0); }
        CHECK(n > 20 && !memcmp(b, "GET /echo", 9));
        // A body that comes late.
        Request q("http", "GET", "/slow-body?300", INTERNET_FLAG_NO_COOKIES, s, 43);
        FAILS(HttpSendRequestA(q, nullptr, 0, nullptr, 0), ERROR_IO_PENDING);
        CHECK(wait_done());
        INTERNET_BUFFERSA i = {};
        i.dwStructSize = sizeof i; i.lpvBuffer = b; i.dwBufferLength = 10;
        FAILS(InternetReadFileExA(q, &i, 0, 43), ERROR_IO_PENDING);
        CHECK(wait_done());
        IS(i.dwBufferLength, 10);
        SAYS(std::string(b, 10), "firstfinal");
        sequence();
    }
    CHECK(wait_done(closed_));
    {
        // FTP gives its handles by the callback.
        sequence();
        FAILS(InternetConnectA(s, "127.0.0.1", (INTERNET_PORT)ports["ftp"], nullptr, nullptr, INTERNET_SERVICE_FTP, 0, 42), ERROR_IO_PENDING);
        CHECK(wait_done());
        IS(last_error, 0);
        HINTERNET c = (HINTERNET)last_result;
        CHECK(sequence().rfind("10 11 20 21 41 30 31 40 41 30 31 40 41 60 100", 0) == 0);
        FAILS(FtpSetCurrentDirectoryA(c, "none"), ERROR_IO_PENDING);
        CHECK(wait_done());
        IS(last_error, ERROR_INTERNET_EXTENDED_ERROR);
        SAYS(reply(), "550 none: No such directory\r\n");
        FAILS(FtpOpenFileA(c, "small.txt", GENERIC_READ, FTP_TRANSFER_TYPE_BINARY, 51), ERROR_IO_PENDING);
        CHECK(wait_done());
        HINTERNET f = (HINTERNET)last_result;
        char b[100];
        DWORD n = 0;
        if (!InternetReadFile(f, b, sizeof b, &n)) { IS(GetLastError(), ERROR_IO_PENDING); CHECK(wait_done()); IS(last_error, 0); }
        IS(n, 10);
        CHECK(InternetCloseHandle(c));                          // with the file on it
        CHECK(wait_done(closed_));
        FAILS(InternetReadFile(f, b, sizeof b, &n), ERROR_INVALID_HANDLE);
        FAILS(InternetOpenUrlA(s, ("ftp://127.0.0.1:" + std::to_string(ports["ftp"]) + "/none").c_str(), nullptr, 0, 0, 52), ERROR_IO_PENDING);
        CHECK(wait_done());
        IS(last_result, 0);
        IS(last_error, ERROR_INTERNET_EXTENDED_ERROR);
        Sleep(50);
        ResetEvent(closed_);
        sequence();
    }
    // Closed while it waits: the operation ends with 12017, then the handle's end is told, and nothing after it.
    HINTERNET c = InternetConnectA(s, "127.0.0.1", (INTERNET_PORT)ports["silent"], nullptr, nullptr, INTERNET_SERVICE_HTTP, 0, 0);
    HINTERNET r = HttpOpenRequestA(c, "GET", "/", nullptr, nullptr, nullptr, 0, 42);
    sequence();
    FAILS(HttpSendRequestA(r, nullptr, 0, nullptr, 0), ERROR_IO_PENDING);
    Sleep(200);
    DWORD t = GetTickCount();
    CHECK(InternetCloseHandle(r));
    CHECK(wait_done(closed_));
    CHECK(GetTickCount() - t < 2000);
    IS(last_error, ERROR_INTERNET_OPERATION_CANCELLED);
    Sleep(100);
    auto q = sequence();
    CHECK(q.size() > 6 && q.substr(q.size() - 6) == "100 70");
    // InternetOpenUrl gives its handle in the result.
    WaitForSingleObject(completed, 0);
    FAILS(InternetOpenUrlA(s, url("http", "/plain").c_str(), nullptr, 0, 0, 44), ERROR_IO_PENDING);
    CHECK(wait_done());
    IS(last_error, 0);
    HINTERNET u = (HINTERNET)last_result;
    IS(status(u), 200);
    CHECK(InternetCloseHandle(u));
    FAILS(InternetOpenUrlA(s, ("http://127.0.0.1:" + std::to_string(ports["closed"])).c_str(), nullptr, 0, 0, 44), ERROR_IO_PENDING);
    CHECK(wait_done());
    IS(last_result, 0);
    IS(last_error, ERROR_INTERNET_CANNOT_CONNECT);
    // Without a context all of it is synchronous.
    HINTERNET z = InternetOpenUrlA(s, url("http", "/plain").c_str(), nullptr, 0, 0, 0);
    CHECK(z);
    SAYS(read_all(z), "hello, world");
    CHECK(InternetCloseHandle(s));
    FAILS(InternetCloseHandle(z), ERROR_INVALID_HANDLE);
}

static DWORD WINAPI one_of_many(void *p) {
    int i = (int)(INT_PTR)p;
    for (int k = 0; k < 5; k++) {
        int n = 1000 + i * 977 + k;
        HINTERNET h = InternetOpenUrlA(session, url("http", "/big?" + std::to_string(n)).c_str(), nullptr, 0, INTERNET_FLAG_RELOAD, 0);
        if (!h) { check(false, __LINE__, "a request among many"); continue; }
        auto t = read_all(h, 777);
        bool good = t.size() == (size_t)n;
        for (size_t j = 0; good && j < t.size(); j++) good = (unsigned char)t[j] == big_byte(j);
        check(good, __LINE__, "a body among many");
        InternetCloseHandle(h);
    }
    return 0;
}
static DWORD WINAPI close_later(void *h) { Sleep(200); InternetCloseHandle(h); return 0; }
static void many() {
    HANDLE t[48];
    for (int i = 0; i < 48; i++) t[i] = CreateThread(nullptr, 0, one_of_many, (void *)(INT_PTR)i, 0, nullptr);
    IS(WaitForMultipleObjects(48, t, TRUE, 60000), WAIT_OBJECT_0);
    for (auto h : t) CloseHandle(h);
    // One connection for requests one after another, and closing from another thread.
    auto a = get("/connection"), b = get("/connection");
    CHECK(a != b && a.substr(0, a.rfind(' ')) == b.substr(0, b.rfind(' ')));
    HINTERNET c = InternetConnectA(session, "127.0.0.1", (INTERNET_PORT)ports["silent"], nullptr, nullptr, INTERNET_SERVICE_HTTP, 0, 0);
    HINTERNET r = HttpOpenRequestA(c, "GET", "/", nullptr, nullptr, nullptr, 0, 0);
    HANDLE h = CreateThread(nullptr, 0, close_later, r, 0, nullptr);
    DWORD ms = GetTickCount();
    FAILS(HttpSendRequestA(r, nullptr, 0, nullptr, 0), ERROR_INTERNET_OPERATION_CANCELLED);
    CHECK(GetTickCount() - ms < 3000);
    WaitForSingleObject(h, INFINITE);
    CloseHandle(h);
    InternetCloseHandle(c);
}

static std::string canonical(const char *u, DWORD flags = 0) { char b[512]; DWORD n = sizeof b; return InternetCanonicalizeUrlA(u, b, &n, flags) && n == strlen(b) ? b : "error " + std::to_string(GetLastError()); }
static std::string combined(const char *u, const char *v, DWORD flags = 0) { char b[512]; DWORD n = sizeof b; return InternetCombineUrlA(u, v, b, &n, flags) && n == strlen(b) ? b : "error " + std::to_string(GetLastError()); }
static void urls() {
    SAYS(canonical("http://a.test/b/./c/../d"), "http://a.test/b/d");
    SAYS(canonical("HTTP://A.test"), "http://a.test/");
    SAYS(canonical("http:\\\\a.test\\b?c\\d"), "http://a.test/b?c\\d");
    SAYS(canonical("http://a.test/x?y  "), "http://a.test/x?y");
    SAYS(canonical("http://a.test/x?y  ", ICU_BROWSER_MODE), "http://a.test/x?y  ");
    SAYS(canonical("http://a.test/x y#f g"), "http://a.test/x%20y#f g");
    SAYS(canonical("http://a.test/x y", ICU_NO_ENCODE), "http://a.test/x y");
    SAYS(canonical("http://a.test/x%20y", ICU_DECODE | ICU_NO_ENCODE), "http://a.test/x y");
    SAYS(canonical("http://a.test/b/../c", ICU_NO_META), "http://a.test/b/../c");
    SAYS(combined("http://a.test/b/c?d", "e"), "http://a.test/b/e");
    SAYS(combined("http://a.test/b/c", "../e?f"), "http://a.test/e?f");
    SAYS(combined("http://a.test/b/c", "/e"), "http://a.test/e");
    SAYS(combined("http://a.test/b/c", "//h.test/e"), "http://h.test/e");
    SAYS(combined("http://a.test/b/c", "https://h.test/e"), "https://h.test/e");
    char b[8];
    DWORD n = sizeof b;
    FAILS(InternetCanonicalizeUrlA("http://a.test/", b, &n, 0), ERROR_INSUFFICIENT_BUFFER);
    IS(n, 15);
    wchar_t w[64];
    n = 4;
    FAILS(InternetCanonicalizeUrlW(L"http://a.test/", w, &n, 0), ERROR_INSUFFICIENT_BUFFER);
    IS(n, 15);
    const char *u = "https://me:pw@a.test:444/p/q.html?r=s#t";
    URL_COMPONENTSA c = {};
    c.dwStructSize = sizeof c;
    c.dwSchemeLength = c.dwHostNameLength = c.dwUserNameLength = c.dwPasswordLength = c.dwUrlPathLength = c.dwExtraInfoLength = 1;
    CHECK(InternetCrackUrlA(u, 0, 0, &c));
    SAYS(std::string(c.lpszScheme, c.dwSchemeLength), "https");
    SAYS(std::string(c.lpszHostName, c.dwHostNameLength), "a.test");
    SAYS(std::string(c.lpszUserName, c.dwUserNameLength), "me");
    SAYS(std::string(c.lpszPassword, c.dwPasswordLength), "pw");
    SAYS(std::string(c.lpszUrlPath, c.dwUrlPathLength), "/p/q.html");
    SAYS(std::string(c.lpszExtraInfo, c.dwExtraInfoLength), "?r=s#t");
    IS(c.nPort, 444);
    IS(c.nScheme, INTERNET_SCHEME_HTTPS);
    CHECK(c.lpszHostName == u + 14);
    char t[128];
    n = sizeof t;
    CHECK(InternetCreateUrlA(&c, 0, t, &n));
    SAYS(t, u);
    IS(n, strlen(u));
    n = 5;
    FAILS(InternetCreateUrlA(&c, 0, t, &n), ERROR_INSUFFICIENT_BUFFER);
    IS(n, strlen(u) + 1);
    memset(&c, 0, sizeof c);
    c.dwStructSize = sizeof c;
    FAILS(InternetCrackUrlA("no url", 0, 0, &c), ERROR_INTERNET_UNRECOGNIZED_SCHEME);
    c.lpszHostName = b; c.dwHostNameLength = 3;
    FAILS(InternetCrackUrlA(u, 0, 0, &c), ERROR_INSUFFICIENT_BUFFER);
    c.dwStructSize = 5;
    FAILS(InternetCrackUrlA(u, 0, 0, &c), ERROR_INVALID_PARAMETER);
    // Dates.
    SYSTEMTIME d = { 1994, 11, 0, 6, 8, 49, 37, 0 }, e = {};
    CHECK(InternetTimeFromSystemTimeA(&d, INTERNET_RFC1123_FORMAT, t, INTERNET_RFC1123_BUFSIZE));
    SAYS(t, "Sun, 06 Nov 1994 08:49:37 GMT");
    CHECK(InternetTimeToSystemTimeA(t, &e, 0));
    CHECK(!memcmp(&d, &e, sizeof d));
    FAILS(InternetTimeFromSystemTimeA(&d, INTERNET_RFC1123_FORMAT, t, 10), ERROR_INSUFFICIENT_BUFFER);
}

// Run where the network is denied to the process.
// What has pointers in it, and mingw's library may not have.
static void structures() {
    HMODULE dll = GetModuleHandleA("wininet.dll");
    struct Cookie { wchar_t *name, *value, *domain, *path; DWORD flags; FILETIME expires; BOOL has_expires; } *list = nullptr;
    auto get2 = (DWORD(WINAPI *)(const wchar_t *, const wchar_t *, DWORD, Cookie **, DWORD *))GetProcAddress(dll, "InternetGetCookieEx2");
    auto set2 = (DWORD(WINAPI *)(const wchar_t *, const Cookie *, const wchar_t *, DWORD, DWORD *))GetProcAddress(dll, "InternetSetCookieEx2");
    auto free2 = (void(WINAPI *)(Cookie *, DWORD))GetProcAddress(dll, "InternetFreeCookies");
    wchar_t name[] = L"two", value[] = L"2nd", other[] = L"three", path[] = L"/";
    Cookie one = { name, value, nullptr, path, 0, {}, FALSE }, more = { other, value, nullptr, path, 0, {}, TRUE };
    SYSTEMTIME year = { 2090, 1, 0, 1, 0, 0, 0, 0 };
    SystemTimeToFileTime(&year, &more.expires);
    DWORD state = 0, count = 0, n;
    const wchar_t *site = L"http://structures.test/";
    IS(set2(site, &one, nullptr, 0, &state), 0);
    IS(state, 1);
    IS(set2(site, &more, nullptr, 0, &state), 0);
    IS(get2(site, nullptr, 0, &list, &count), 0);
    IS(count, 2);
    if (count == 2) {
        int t = !wcscmp(list[1].name, L"two");
        SAYS(narrow(list[t].name), "two"); SAYS(narrow(list[t].value), "2nd"); SAYS(narrow(list[t].path), "/"); IS(list[t].has_expires, 0);
        SAYS(narrow(list[1 - t].name), "three"); IS(list[1 - t].has_expires, 1);
        CHECK(FileTimeToSystemTime(&list[1 - t].expires, &year));
        SYSTEMTIME now;
        GetSystemTime(&now);
        CHECK(year.wYear > now.wYear && year.wYear <= now.wYear + 2);       // it is kept for 400 days
    }
    free2(list, count);
    // What is accepted, and options that are as large as a pointer or have one.
    HINTERNET s = InternetOpenA("test", INTERNET_OPEN_TYPE_DIRECT, nullptr, nullptr, 0), c = InternetConnectA(s, "127.0.0.1", (INTERNET_PORT)ports["http"], nullptr, nullptr, INTERNET_SERVICE_HTTP, 0, 77);
    const char *kinds[] = { "text/a", "text/b", nullptr };
    HINTERNET r = HttpOpenRequestA(c, "GET", "/echo", nullptr, nullptr, kinds, 0, 78);
    CHECK(HttpSendRequestA(r, nullptr, 0, nullptr, 0));
    char b[2048];
    CHECK(InternetReadFile(r, b, sizeof b - 1, &n));
    b[n] = 0;
    CHECK(has(b, "Accept: text/a, text/b\r\n"));
    struct { DWORD_PTR socket; DWORD from, to, flags; } info = {};      // INTERNET_DIAGNOSTIC_SOCKET_INFO
    n = sizeof info;
    CHECK(InternetQueryOptionA(r, 67, &info, &n));
    IS(n, sizeof info);
    IS(info.to, ports["http"]);
    DWORD_PTR context = 0;
    n = sizeof context;
    CHECK(InternetQueryOptionA(r, INTERNET_OPTION_CONTEXT_VALUE, &context, &n));
    IS(context, 78);
    IS(n, sizeof context);
    InternetCloseHandle(s);
}

static void denied() {
    HINTERNET c = InternetConnectA(session, "127.0.0.1", (INTERNET_PORT)ports["http"], nullptr, nullptr, INTERNET_SERVICE_HTTP, 0, 0);
    HINTERNET r = HttpOpenRequestA(c, "GET", "/plain", nullptr, nullptr, nullptr, 0, 0);
    CHECK(c && r);
    DWORD t = GetTickCount();
    FAILS(HttpSendRequestA(r, nullptr, 0, nullptr, 0), ERROR_INTERNET_CANNOT_CONNECT);
    CHECK(GetTickCount() - t < 5000);
    CHECK(InternetCloseHandle(r) && InternetCloseHandle(c));
}

int main(int argc, char **argv) {
    session = InternetOpenA(AGENT, INTERNET_OPEN_TYPE_DIRECT, nullptr, nullptr, 0);
    static const Test tests[] = { { "first", first }, { "structures", structures }, { "urls", urls }, { "headers", headers }, { "sending", sending }, { "parts", parts }, { "bodies", bodies }, { "redirects", redirects }, { "files", files },
        { "decoding", decoding }, { "logins", logins }, { "cookies", cookies }, { "certificates", certificates }, { "identities", identities }, { "http2", http2 }, { "ftp", ftp }, { "failures", failures_ }, { "options", options }, { "proxies", proxies }, { "async", async }, { "many", many } };
    static const Test alone[] = { { "denied", denied } };
    if (argc > 1 && !strcmp(argv[1], "denied")) return run_tests(alone, 1, argc, argv);
    return run_tests(tests, sizeof tests / sizeof *tests, argc, argv);
}
