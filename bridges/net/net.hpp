// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What wininet.dll and winhttp.dll have in common: URLs, headers, cookies, proxies, and a client of HTTP/1.1 and HTTP/2.
//
// Connections, TLS, certificates and names are the Mac's Network framework's. HTTP itself is spoken here, as
// NSURLSession always decompresses, joins and sorts headers, drops the status line's text and adds headers of its own.
// WebSockets begin with such a request, see socket.hpp, and HTTP/2 is below it, see http2.hpp.
//
// Everything here blocks the thread that calls it, and `cancel` ends that from another. Asynchronous functions of the
// two DLLs run on threads of handles.hpp.
#pragma once
#include <atomic>
#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>
#include "../common/windows.hpp"

namespace net {

// Errors that both DLLs have under the same numbers, and some of Windows' own.
enum : DWORD {
    OK = 0, FILE_NOT_FOUND = 2, BAD_HANDLE = 6, NO_MEMORY = 8, NOT_SUPPORTED = 50, BAD_PARAMETER = 87, NOT_IMPLEMENTED = 120, SMALL = 122,
    NO_MORE_ITEMS = 259, IO_PENDING = 997, CANCELLED_BY_USER = 1223, INVALID_OPERATION = 4317,
    TIMEOUT = 12002, INTERNAL = 12004, INVALID_URL = 12005, BAD_SCHEME = 12006, NOT_RESOLVED = 12007, INVALID_OPTION = 12009, BAD_OPTION_LENGTH = 12010,
    NOT_SETTABLE = 12011, LOGIN_FAILURE = 12015, WRONG_OPERATION = 12016, CANCELLED = 12017, WRONG_TYPE = 12018, WRONG_STATE = 12019, CANNOT_CONNECT = 12029,
    ABORTED = 12030, RESET = 12031, RESEND = 12032, CERT_DATE = 12037, CERT_NAME = 12038, SECURE_TO_PLAIN = 12040, CLIENT_CERT_NEEDED = 12044, NO_PRIVATE_KEY = 12185, PROTOCOL_MISMATCH = 12190, CERT_AUTHORITY = 12045,
    HEADER_NOT_FOUND = 12150, INVALID_RESPONSE = 12152, INVALID_HEADER = 12153, INVALID_QUERY = 12154, HEADER_EXISTS = 12155,
    REDIRECT_FAILED = 12156, CHANNEL_ERROR = 12157, DISCONNECTED = 12163, BAD_PROXY_SCRIPT = 12166, NO_PROXY_SCRIPT = 12167, INVALID_CERT = 12169, CERT_REVOKED = 12170,
    DECODING_FAILED = 12175, SECURE_FAILURE = 12175, HEAD_TOO_LARGE = 12182,
};
inline BOOL fail(DWORD e) { host->set_last_error(e); return 0; }
inline BOOL answer(DWORD e) { return e ? fail(e) : 1; }

// Text. Inside, all of it is bytes: UTF-8, or what a server or an A function gave.
template <class C> using Text = std::basic_string<C>;
template <class C> size_t length(const C *t) { return t ? std::char_traits<C>::length(t) : 0; }
std::string bytes(const char *t, size_t n);
std::string bytes(const WCHAR *t, size_t n);
template <class C> std::string bytes(const C *t) { return bytes(t, length(t)); }
template <class C> Text<C> as(const std::string &t);
bool same(const std::string &a, const std::string &b);          // whatever the case
std::string lower(std::string t);
std::string trim(const std::string &t);
std::vector<std::string> split(const std::string &t, const char *at);
bool matches(const std::string &pattern, const std::string &text);  // with *

struct SYSTEMTIME { WORD year, month, weekday, day, hour, minute, second, ms; };
struct FILETIME { DWORD low, high; };
std::string http_date(const SYSTEMTIME &t);
bool parse_date(const std::string &t, SYSTEMTIME &out);
int64_t unix_time(const SYSTEMTIME &t);
FILETIME file_time(int64_t unix_seconds);
DWORD socket_address(const std::string &ip, uint16_t port, uint8_t *to);    // a SOCKADDR_IN or SOCKADDR_IN6, gives its size

// URL_COMPONENTS, the same for both DLLs but for the scheme's number.
template <class C> struct Components {
    DWORD size;
    C *scheme; DWORD scheme_n; int32_t number;
    C *host; DWORD host_n; WORD port;
    C *user; DWORD user_n;
    C *pass; DWORD pass_n;
    C *path; DWORD path_n;
    C *extra; DWORD extra_n;
};
using ComponentsA = Components<char>;
using ComponentsW = Components<WCHAR>;
#define PARTS_OF_A_URL "size:self scheme:ptr scheme_n:u32 number:i32 host:ptr host_n:u32 port:u16 user:ptr user_n:u32 pass:ptr pass_n:u32 path:ptr path_n:u32 extra:ptr extra_n:u32"
} // namespace net
using net::ComponentsA; using net::ComponentsW;
MBI_STRUCTURE(ComponentsA, PARTS_OF_A_URL)
MBI_STRUCTURE(ComponentsW, PARTS_OF_A_URL)
namespace net {
static_assert(sizeof(Components<char>) == 104);
enum : DWORD { ICU_ESCAPE = 0x80000000, ICU_BROWSER = 0x02000000, ICU_NO_ENCODE = 0x20000000, ICU_DECODE = 0x10000000, ICU_NO_META = 0x08000000, ICU_ENCODE_SPACES_ONLY = 0x04000000, ICU_ENCODE_PERCENT = 0x1000, ICU_REJECT_USERPWD = 0x4000 };
template <class C> DWORD crack(const C *url, DWORD n, DWORD flags, Components<C> *out, bool winhttp);
template <class C> DWORD create(const Components<C> *from, DWORD flags, C *to, DWORD *n, bool winhttp);
template <class C> Text<C> canonical(const Text<C> &url, DWORD flags);
template <class C> Text<C> combine(const Text<C> &base, const Text<C> &relative);
std::string escape(const std::string &t, bool percent);         // what a request line can't have

struct Url {
    std::string scheme, user, pass, host, path;                 // the path with its query
    uint16_t port = 0;
    bool secure() const { return scheme == "https"; }
    std::string text() const;                                   // without the user
    std::string authority() const;                              // the host, and the port if it isn't the scheme's own
};
bool parse(const std::string &text, Url &out);                  // http and https

struct Header { std::string name, value; };
using Headers = std::vector<Header>;
const std::string *find(const Headers &h, const std::string &name, size_t index = 0);
void remove(Headers &h, const std::string &name);
void set(Headers &h, const std::string &name, const std::string &value);
bool has_token(const Headers &h, const std::string &name, const std::string &token);
// Headers in lines, as programs give them. False if one isn't a header.
bool parse(const std::string &lines, Headers &out);
// HttpAddRequestHeaders' and WinHttpAddRequestHeaders' flags.
enum : DWORD { ADD_IF_NEW = 0x10000000, ADD = 0x20000000, COALESCE = 0x40000000, COALESCE_SEMICOLON = 0x01000000, REPLACE = 0x80000000 };
DWORD change(Headers &h, const Headers &by, DWORD flags);

struct Response {
    int status = 0;
    std::string version, reason;
    Headers headers;
    std::string line() const { return version + " " + std::to_string(status) + (reason.empty() ? "" : " " + reason); }
};
// HttpQueryInfo and WinHttpQueryHeaders: gives an error's number. `name` is the custom header's.
std::string header_name(DWORD query);                           // of HTTP_QUERY_..., or ""
struct Asked { std::string method, target, version; Headers headers; };
template <class C> DWORD query(const Asked &request, const Response *response, DWORD level, const std::string &name, void *to, DWORD *size, DWORD *index);
// Text into a program's buffer whose size is in bytes: *size is without the zero if it fits, else what is needed.
template <class C> DWORD give(const std::string &text, void *to, DWORD *size);

// Cookies. A jar that has a file keeps those that last there.
class Jar {
public:
    struct Cookie { std::string name, value, domain, path; int64_t expires = 0; bool host_only = true, secure = false, http_only = false; };
    explicit Jar(bool lasting) : lasting(lasting) {}
    // A Set-Cookie line, or InternetSetCookie's data. False if the URL's host may not set it.
    bool take(const Url &from, const std::string &line, bool from_program = false);
    std::vector<Cookie> of(const Url &url, bool http_only);
    std::string header(const Url &url);
    void end_session();
private:
    std::mutex lock;
    std::vector<Cookie> all;
    bool lasting, loaded = false;
    void load();
    void save();
};

// Where a request goes first.
struct ProxyChoice { enum How { system, direct, named } how = system; std::string servers, bypass; };
struct Hop { enum Kind { direct, http, socks } kind = direct; std::string host; uint16_t port = 0; };
std::vector<Hop> hops(const ProxyChoice &choice, const Url &url);
struct SystemProxy { bool detect = false; std::string script, servers, bypass; };
SystemProxy system_proxy();
// What a server asks for in WWW-Authenticate or Proxy-Authenticate. A scheme's data without a name is the value "".
struct Challenge { std::string scheme; std::map<std::string, std::string> values; };
enum : DWORD { BASIC = 1, NTLM = 2, PASSPORT = 4, DIGEST = 8, NEGOTIATE = 16 };
std::vector<Challenge> challenges(const Headers &h, bool proxy);
DWORD scheme_number(const std::string &name);
std::string base64(const std::string &t);
// The login of an exchange at a server or a proxy: Basic, Digest, NTLM or Negotiate, whichever is the best of those that are
// asked for, or `only` one. NTLM's and Negotiate's log a connection in, by two requests on it.
struct Login {
    bool proxy = false, given = false;                          // whether the program gave a name and a password
    DWORD only = 0;
    std::string user, pass;
    std::string header;                                         // for the requests that follow, or ""
    bool more = false;                                          // the server has something to say to it: no body goes with it
    // Takes an answer of 401 or 407. False if there is nothing (more) to say.
    bool next(const Headers &answer, const std::string &method, const std::string &target, const std::string &service, const std::string &certificate);
    // The connection has to stay the same.
    bool bound() const { return round > 0; }
    // An answer came that asks for no login.
    void done();
    std::string owner() const;                                  // tells connections of one name from another's
private:
    int round = 0;                                              // of NTLM's and Negotiate's
    DWORD scheme = 0, refused = 0;
    bool tried = false;
    std::string first;                                          // NTLM's first message
};
DWORD run_proxy_script(const std::string &script, const Url &url, std::vector<Hop> &out);
bool connected();                                               // whether the Mac has a network

// SECURITY_FLAG_IGNORE_..., the same in both.
enum : DWORD { IGNORE_REVOCATION = 0x80, IGNORE_CA = 0x100, IGNORE_USAGE = 0x200, IGNORE_NAME = 0x1000, IGNORE_DATE = 0x2000, IGNORE_ALL = 0x3380 };
// What is wrong with a certificate, WinHTTP's numbers.
enum : DWORD { WRONG_REVOCATION = 1, WRONG_CERT = 2, WRONG_REVOKED = 4, WRONG_CA = 8, WRONG_NAME = 0x10, WRONG_DATE = 0x20, WRONG_USAGE = 0x40, WRONG_CHANNEL = 0x80000000 };
struct Certificate { std::string der, subject, issuer; int64_t from = 0, until = 0; };
// The program's own certificate, for servers that ask for one.
struct ClientCertificate {
    std::shared_ptr<void> identity;                             // a sec_identity_t
    std::string key;                                            // tells one from another
    bool none = false, no_key = false;                          // the program says that it has none; it gave one without its private key
};
// From certificates in DER, the first being the program's, and its private key, a SecKeyRef.
ClientCertificate client_certificate(const std::vector<std::string> &chain, void *key);
struct Security { DWORD wrong = 0; bool client_cert_asked = false; std::vector<std::string> issuers; int tls = 0, cipher = 0, bits = 0; Certificate certificate; };
// Checks a server's certificate as the Mac does. `trust` is a SecTrustRef.
DWORD check_trust(void *trust, const std::string &host, bool revocation, Certificate &out);
DWORD not_ignored(DWORD wrong, DWORD ignore);

constexpr DWORD FOREVER = 0xFFFFFFFF;
struct Target {
    bool secure = false;
    std::string host;
    uint16_t port = 0;
    Hop hop;
    // The login at the proxy that CONNECT goes to, which goes on there as long as the connection does.
    std::shared_ptr<Login> login;
    std::string owner, proxy_owner;                             // who the connection is logged in for, or ""
    std::string agent;
    bool tunnel = false;                                        // by CONNECT, if the hop is an HTTP proxy
    DWORD ignore = 0, protocols = 0;                            // protocols: SP_PROT_..., 0 for the Mac's own choice
    bool revocation = false;
    ClientCertificate client;
    bool http2 = false;                                         // the server may choose it
    std::string key() const;                                    // connections with the same may serve each other's requests
};
// A connection.
class Wire {
public:
    virtual ~Wire() = default;
    virtual DWORD connect(DWORD timeout) = 0;
    virtual DWORD put(const void *data, size_t n, DWORD timeout) = 0;
    virtual DWORD fill(DWORD timeout) = 0;                      // waits for more of `in`, or `ended`
    virtual void interrupt() = 0;                               // ends what waits, now and later
    virtual bool alive() = 0;                                   // and nothing came
    virtual bool up() = 0;                                      // connected, and in use or not
    virtual void rest() = 0;                                    // before it goes to the pool
    virtual void post(std::string data) = 0;                    // sends without waiting
    virtual DWORD sent(size_t, DWORD) { return OK; }            // waits until no more than so many bytes of that are left
    std::string in;                                             // what came and nobody took: from `at` on
    size_t at = 0;
    bool ended = false, used = false;
    Target target;
    Security security;
    std::string remote, local;                                  // addresses
    uint16_t remote_port = 0, local_port = 0;
    std::string group;                                          // the GUID that WinHTTP's requests mark it with, or ""
    Response refusal;                                           // of a proxy that didn't connect
    int system_error = 0;
    bool http2 = false, is_stream = false;                      // the server chose it; this is one of its streams, see http2.hpp
    // What a stream's end says of the request: nothing, that the server did nothing with it, or that it wants HTTP/1.1.
    enum { nothing, once_more, older } advice = nothing;
    std::optional<DWORD> reset_code;                            // of RST_STREAM
    size_t have() const { return in.size() - at; }
};
std::shared_ptr<Wire> make_wire(const Target &target);
// `group`: only a connection marked with it, or one that isn't marked unless `marked`.
std::shared_ptr<Wire> pooled(const std::string &key, const std::string &group = "", bool marked = false);
// How many connections to a server there are, resting or not, by the group that they are marked with.
std::map<std::string, DWORD> groups(const std::string &host, uint16_t port, bool secure);
void to_pool(std::shared_ptr<Wire> wire);
void close_idle();
int winsock_error(int posix);
extern thread_local DWORD extended_error;                       // INTERNET_OPTION_EXTENDED_ERROR

// What an exchange tells while it runs, on the thread that runs it.
struct Events {
    virtual ~Events() = default;
    virtual void resolving(const std::string &) {}
    virtual void resolved(const std::string &, const std::string &) {}
    virtual void connecting(const std::string &, uint16_t) {}
    virtual void connected(const std::string &, uint16_t) {}
    virtual void sending() {}
    virtual void sent(DWORD) {}
    virtual void receiving() {}
    virtual void received(DWORD) {}
    virtual void closing() {}
    virtual void closed() {}
    virtual void redirect(const std::string &) {}
    virtual void intermediate(DWORD) {}
    virtual void insecure(DWORD) {}
    virtual void cookies_sent(DWORD) {}
    virtual void cookies_received(DWORD) {}
};

struct Settings {
    DWORD connect_timeout = 60000, send_timeout = 30000, receive_timeout = 30000, response_timeout = FOREVER;
    DWORD ignore = 0, protocols = 0;
    bool revocation = false;
    ProxyChoice proxy;
    bool follow = true, secure_to_plain = false, keep_alive = true;
    int most_redirects = 5;
    enum { no, wininet, winhttp } decode = no;                  // wininet: only what the program's Accept-Encoding has
    DWORD decode_kinds = 3;                                     // 1 gzip, 2 deflate
    std::shared_ptr<Jar> jar;                                   // none: no cookies
    bool authenticate = true, authenticate_proxy = true;
    std::string user, pass, proxy_user, proxy_pass;
    bool has_user = false, has_proxy_user = false;
    bool port_in_service = false;                               // in the name of a server that NTLM's login is for
    DWORD scheme = 0, proxy_scheme = 0;                         // which login alone, BASIC without being asked; 0: any
    ClientCertificate client;
    std::string agent, group, match;                            // the GUID to mark a connection with, and that to look for
    bool marked = false;                                        // and no connection without one
    size_t most_head = 65536;
    bool http2 = false, http2_required = false, http2_with_certificate = false, http2_queue = true, http2_to_end = false;
    DWORD http2_keep_alive = 0;
    bool of_winhttp = false;
};

// One request and its answer, with the redirects and logins between.
class Exchange {
public:
    static constexpr uint64_t UNKNOWN = ~0ull;                  // a body whose length the program's own headers tell
    Exchange(Events &events, Settings settings) : settings(std::move(settings)), events(events) {}
    ~Exchange();
    Settings settings;
    std::string method = "GET", version = "HTTP/1.1";
    Url url;
    Headers headers;                                            // the program's, in its order
    std::string upgrade;                                        // the key, if it asks for a WebSocket
    std::shared_ptr<Wire> take_wire();                          // of a WebSocket, after the answer 101

    DWORD send(const void *body, DWORD n, uint64_t total);
    DWORD write(const void *data, DWORD n);
    DWORD receive();
    // `fill`: waits until n bytes are there or the body ends; else gives what is there, at least one byte.
    DWORD read(void *to, DWORD n, DWORD *got, bool fill);
    DWORD available(DWORD *n);
    bool ready(DWORD n);                                        // whether read(n) needn't wait
    // Goes on where one ended with RESEND, as the program sends its request again.
    void go_on(Exchange &from);
    void cancel();
    bool cancelled() const { return stopped; }
    void finish();                                              // gives the connection back or closes it

    std::mutex lock;                                            // of what follows, for queries while it runs
    std::shared_ptr<const Response> response;
    Asked asked;                                                // as it was sent
    Security security;
    std::string remote, local, service, proxy_service;          // the last two: whom a login by NTLM or Negotiate was for
    uint16_t remote_port = 0, local_port = 0;
    bool via_proxy = false, decoded = false, http2 = false;
    DWORD reset_code = 0;                                       // of an HTTP/2 stream that the server ended
    uint64_t encoded_length = 0;                                // Content-Length of what was decoded, or 0

private:
    Events &events;
    std::mutex wire_lock;
    std::shared_ptr<Wire> wire;
    std::atomic<bool> stopped{false};
    Hop hop;
    const void *body = nullptr;
    DWORD body_n = 0;
    uint64_t total = 0, written = 0;
    int redirects = 0;
    bool head_sent = false, goes_on = false, again = false, older = false;      // older: not by HTTP/2
    int moved = 0;                                              // how often it went elsewhere
    Login server, proxy;
    std::unique_ptr<Response> early;                            // an answer to a request whose body hasn't gone
    enum Framing { none, sized, chunked, open } framing = none;
    uint64_t left = 0;
    enum { chunk_size, chunk_data, chunk_end, trailer } chunk = chunk_size;
    bool body_done = true, keep = false;
    std::string ready_bytes;                                    // decoded or looked at, not given yet: from ready_at on
    size_t ready_at = 0;
    void *inflater = nullptr;
    bool inflated_any = false;

    DWORD open_wire(bool fresh);
    DWORD transmit(bool fresh);
    std::string make_head(bool with_body);
    DWORD read_answer(Response &out);                           // the head of one that isn't informational
    DWORD read_head(Response &out);
    DWORD more(DWORD timeout);
    DWORD raw(void *to, size_t n, size_t *got);                 // of the body as it came, at least one byte or its end
    DWORD decode_more();
    DWORD drain();
    void body_begins(Response &r);
    void body_ends();
    bool wants_auth(const Response &r, bool proxy);
    void drop_wire();
    bool elsewhere();                                           // whether what an HTTP/2 stream didn't do can be sent again
    void end_inflater();
};

} // namespace net
