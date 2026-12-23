// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// HTTP/2, see http2.hpp. Each connection has a thread that reads it. What is sent goes out frame by frame under the
// connection's lock, and doesn't wait there: only a body waits, for the server's windows and for the Mac's buffers.
#include <algorithm>
#include <list>
#include "handles.hpp"
#include "hpack.hpp"
#include "http2.hpp"

namespace net::http2 {
namespace {

enum : uint8_t { DATA, HEADERS, PRIORITY, RST_STREAM, SETTINGS, PUSH_PROMISE, PING, GOAWAY, WINDOW_UPDATE, CONTINUATION };
enum : uint8_t { END_STREAM = 1, ACK = 1, END_HEADERS = 4, PADDED = 8, WITH_PRIORITY = 32 };
enum : uint32_t { NO_ERROR = 0, PROTOCOL_ERROR = 1, INTERNAL_ERROR = 2, FLOW_CONTROL_ERROR = 3, FRAME_SIZE_ERROR = 6, REFUSED_STREAM = 7, STREAM_CANCEL = 8, COMPRESSION_ERROR = 9, HTTP_1_1_REQUIRED = 13 };
constexpr size_t FRAME = 16384, MOST_FIELDS = 1 << 20, MOST_UNSENT = 1 << 20;
constexpr int64_t MOST_WINDOW = 0x7FFFFFFF;
// How much a server may send of one body before the program takes it, and of all.
constexpr uint32_t WINDOW = 4 << 20, WHOLE_WINDOW = 64 << 20;
constexpr DWORD REST = 60000;
using clock = std::chrono::steady_clock;

std::string big_endian(uint32_t v, int bytes) { std::string o; while (bytes--) o += static_cast<char>(v >> (8 * bytes)); return o; }
uint32_t number(const std::string &t, size_t at, int bytes) { uint32_t v = 0; while (bytes--) v = v << 8 | static_cast<uint8_t>(t[at++]); return v; }
std::string frame(uint8_t type, uint8_t flags, uint32_t stream, const std::string &body) {
    return big_endian(static_cast<uint32_t>(body.size()), 3) + static_cast<char>(type) + static_cast<char>(flags) + big_endian(stream, 4) + body;
}

class Stream;
class Session : public std::enable_shared_from_this<Session> {
public:
    std::shared_ptr<Wire> wire;
    std::mutex lock;                                            // of all that follows, and of the streams' own
    std::condition_variable changed;
    std::map<uint32_t, Stream *> streams;                       // null: one whose rest nobody wants
    uint32_t next = 1, most_streams = 100;
    size_t promised = 0;                                        // places of streams that were given this connection and haven't begun
    int64_t window = 65535, first_window = 65535;               // what we may send, on the whole and at a stream's beginning
    bool closing = false, dead = false, shrink = false, begun = false;
    DWORD error = ABORTED, keep_alive = 0;
    clock::time_point last_use = clock::now();

    void post(std::string frames) { wire->post(std::move(frames)); }
    size_t live() const { return static_cast<size_t>(std::count_if(streams.begin(), streams.end(), [](auto &s) { return s.second != nullptr; })); }
    bool open_to_more() const { return !closing && !dead && next < 0x7FFFFFFF; }
    void begin();
    void read();
    void end(DWORD why, uint32_t code);                         // with the lock
private:
    hpack::Decoder decoder;
    std::string block;                                          // of headers whose frames go on
    uint32_t block_stream = 0;
    bool block_ends = false;
    uint32_t take(uint8_t type, uint8_t flags, uint32_t id, std::string body);      // an error's number
    uint32_t headers();
    void drop(uint32_t id, uint32_t code);
};

class Stream final : public Wire {
public:
    // `holds`: one of the session's promised places is this one's.
    Stream(std::shared_ptr<Session> s, bool holds) : session(std::move(s)), holds(holds) {
        auto &w = *session->wire;
        target = w.target;
        security = w.security;
        remote = w.remote, local = w.local;
        remote_port = w.remote_port, local_port = w.local_port;
        group = w.group;
        is_stream = true;
    }
    ~Stream() override {
        std::lock_guard g(session->lock);
        if (holds) session->promised--;
        auto i = session->streams.find(id);
        if (id && i != session->streams.end()) {
            // One whose answer was as long as it said just ends. Another is told that nobody listens.
            if (left_alone && sent_all) i->second = nullptr;
            else { session->streams.erase(i); if (!session->dead) session->post(frame(RST_STREAM, 0, id, big_endian(STREAM_CANCEL, 4))); }
        }
        session->last_use = clock::now();
        session->changed.notify_all();
    }
    DWORD connect(DWORD) override { return OK; }
    DWORD put(const void *data, size_t n, DWORD timeout) override;
    DWORD fill(DWORD timeout) override;
    void interrupt() override { std::lock_guard g(session->lock); stopped = true; session->changed.notify_all(); }
    bool alive() override { std::lock_guard g(session->lock); return !session->dead && !stopped; }
    bool up() override { return alive(); }
    void rest() override { std::lock_guard g(session->lock); left_alone = !over; }
    void post(std::string) override {}

    // What the session's thread changes, with its lock.
    uint32_t id = 0;
    int64_t window = 0;
    std::string came;
    size_t owed = 0;                                            // of the body, which the server's window is short of
    bool over = false, failed = false, answered = false;
    DWORD error = 0;
    void end(DWORD why) { if (over) return; over = true; if (why) { failed = true; error = why; } }
    friend class Session;
private:
    std::shared_ptr<Session> session;
    bool holds, stopped = false, left_alone = false;
    std::string head;                                           // of the request, until it is whole
    bool begun = false, sent_all = false, chunked = false;
    uint64_t left = 0;                                          // of the body
    enum { size_line, data, data_end, trailer } part = size_line;
    std::string line;

    template <class F> bool wait(std::unique_lock<std::mutex> &g, DWORD ms, F done) {
        auto ready = [&] { return stopped || over || session->dead || done(); };
        if (ms == FOREVER || !ms) { session->changed.wait(g, ready); return true; }
        return session->changed.wait_for(g, std::chrono::milliseconds(ms), ready);
    }
    DWORD start(DWORD timeout);
    DWORD send(const char *at, size_t n, bool last, DWORD timeout);
};

std::mutex sessions_lock;
std::multimap<std::string, std::weak_ptr<Session>> &sessions() { static auto *s = new std::multimap<std::string, std::weak_ptr<Session>>; return *s; }

// The connection.

void Session::begin() {
    // The preface, with what we want: no pushes, and windows of our own.
    std::string settings = big_endian(2, 2) + big_endian(0, 4) + big_endian(4, 2) + big_endian(WINDOW, 4) + big_endian(6, 2) + big_endian(MOST_FIELDS, 4);
    post("PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n" + frame(SETTINGS, 0, 0, settings) + frame(WINDOW_UPDATE, 0, 0, big_endian(WHOLE_WINDOW - 65535, 4)));
    run([self = shared_from_this()] { self->read(); });
}
void Session::end(DWORD why, uint32_t code) {
    if (dead) return;
    dead = true;
    error = why;
    if (code) post(frame(GOAWAY, 0, 0, big_endian(0, 4) + big_endian(code, 4)));
    for (auto &[id, s] : streams) if (s) s->end(why);
    changed.notify_all();
}
void Session::read() {
    bool asked = false;
    auto last_word = clock::now();
    auto since = [](clock::time_point t) { return std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - t).count(); };
    auto &w = *wire;
    for (;;) {
        // A whole frame, or more of it.
        bool whole = w.have() >= 9;
        uint32_t n = 0;
        if (whole) {
            n = number(w.in, w.at, 3);
            if (n > FRAME) { std::lock_guard g(lock); end(INVALID_RESPONSE, FRAME_SIZE_ERROR); break; }
            whole = w.have() >= 9 + n;
        }
        if (whole) {
            auto type = static_cast<uint8_t>(w.in[w.at + 3]), flags = static_cast<uint8_t>(w.in[w.at + 4]);
            uint32_t id = number(w.in, w.at + 5, 4) & 0x7FFFFFFF;
            auto body = w.in.substr(w.at + 9, n);
            w.at += 9 + n;
            // A server that asks and asks, and doesn't take the answers, isn't read for so long.
            DWORD full = w.sent(4 * MOST_UNSENT, REST);
            std::lock_guard g(lock);
            if (full) { end(ABORTED, NO_ERROR); break; }
            // The first is the server's settings, or it speaks something else.
            uint32_t e = !begun && (type != SETTINGS || flags & ACK) ? static_cast<uint32_t>(PROTOCOL_ERROR) : take(type, flags, id, std::move(body));
            begun = true;
            if (e) { end(INVALID_RESPONSE, e); break; }
            changed.notify_all();
            continue;
        }
        DWORD wait = keep_alive ? std::min(keep_alive, REST) : REST;
        DWORD e = w.fill(wait);
        std::lock_guard g(lock);
        if (dead) break;
        if (!e && w.ended) { end(ABORTED, 0); break; }
        if (!e) { last_word = clock::now(); asked = false; continue; }
        if (e != TIMEOUT) { end(e, 0); break; }
        if (!live() && (closing || since(last_use) >= REST)) { end(ABORTED, NO_ERROR); break; }
        if (keep_alive && since(last_word) >= keep_alive) {
            if (asked) { end(ABORTED, NO_ERROR); break; }
            asked = true;
            post(frame(PING, 0, 0, std::string(8, 'm')));
        }
    }
    {
        std::lock_guard g(sessions_lock);
        std::erase_if(sessions(), [&](auto &s) { auto one = s.second.lock(); return !one || one.get() == this; });
    }
    // What was said last goes out before the connection does.
    wire->sent(0, 1000);
    wire->interrupt();
}
// A stream that breaks the rules, while the others go on.
void Session::drop(uint32_t id, uint32_t code) {
    auto i = streams.find(id);
    if (i == streams.end()) return;
    post(frame(RST_STREAM, 0, id, big_endian(code, 4)));
    if (i->second) i->second->end(INVALID_RESPONSE);
    streams.erase(i);
}
uint32_t Session::take(uint8_t type, uint8_t flags, uint32_t id, std::string body) {
    if (block_stream && (type != CONTINUATION || id != block_stream)) return PROTOCOL_ERROR;
    // Frames of a stream that was never there are wrong; those of one that is gone are late.
    bool idle = id && (id >= next || !(id & 1));
    auto found = streams.find(id);
    Stream *s = found == streams.end() ? nullptr : found->second;
    if (flags & PADDED && (type == DATA || type == HEADERS)) {
        size_t pad = body.empty() ? 1 : static_cast<uint8_t>(body[0]);
        if (pad >= body.size()) return PROTOCOL_ERROR;
        if (type == DATA) post(frame(WINDOW_UPDATE, 0, 0, big_endian(static_cast<uint32_t>(pad + 1), 4)) + (s ? frame(WINDOW_UPDATE, 0, id, big_endian(static_cast<uint32_t>(pad + 1), 4)) : ""));
        body = body.substr(1, body.size() - 1 - pad);
    }
    switch (type) {
        case DATA: {
            if (!id || idle) return PROTOCOL_ERROR;
            // The whole's window opens at once, so that one body that nobody reads doesn't hold the others.
            if (!body.empty()) post(frame(WINDOW_UPDATE, 0, 0, big_endian(static_cast<uint32_t>(body.size()), 4)));
            if (s) {
                if (!s->answered) { drop(id, PROTOCOL_ERROR); return 0; }
                if ((s->owed += body.size()) > WINDOW) { drop(id, FLOW_CONTROL_ERROR); return 0; }
                s->came += body;
            }
            if (flags & END_STREAM && found != streams.end()) { if (s) s->end(OK); if (!s || s->sent_all) streams.erase(found); }
            return 0;
        }
        case HEADERS:
            if (!id || idle) return PROTOCOL_ERROR;
            if (flags & WITH_PRIORITY) { if (body.size() < 5) return FRAME_SIZE_ERROR; body.erase(0, 5); }
            block = std::move(body);
            block_stream = id;
            block_ends = flags & END_STREAM;
            return flags & END_HEADERS ? headers() : 0;
        case CONTINUATION:
            if (!block_stream) return PROTOCOL_ERROR;
            block += body;
            if (block.size() > MOST_FIELDS) return PROTOCOL_ERROR;
            return flags & END_HEADERS ? headers() : 0;
        case PRIORITY: return !id ? PROTOCOL_ERROR : 0;
        case RST_STREAM: {
            if (body.size() != 4) return FRAME_SIZE_ERROR;
            if (!id || idle) return PROTOCOL_ERROR;
            uint32_t code = number(body, 0, 4);
            if (s && !s->over) {
                s->reset_code = code;
                if (code == REFUSED_STREAM) s->advice = Wire::once_more;
                if (code == HTTP_1_1_REQUIRED) s->advice = Wire::older;
                s->end(RESET);
            }
            if (found != streams.end()) streams.erase(found);
            return 0;
        }
        case SETTINGS:
            if (id) return PROTOCOL_ERROR;
            if (flags & ACK) return body.empty() ? 0 : FRAME_SIZE_ERROR;
            if (body.size() % 6) return FRAME_SIZE_ERROR;
            for (size_t i = 0; i < body.size(); i += 6) {
                uint32_t v = number(body, i + 2, 4);
                switch (number(body, i, 2)) {
                    case 1: if (v < 4096) shrink = true; break;
                    case 3: most_streams = v; break;
                    case 4:
                        if (v > MOST_WINDOW) return FLOW_CONTROL_ERROR;
                        for (auto &[k, one] : streams) if (one && (one->window += v - first_window) > MOST_WINDOW) return FLOW_CONTROL_ERROR;
                        first_window = v;
                        break;
                    case 5: if (v < FRAME || v > 0xFFFFFF) return PROTOCOL_ERROR; break;       // ours are never longer than the least
                    default: break;
                }
            }
            post(frame(SETTINGS, ACK, 0, ""));
            return 0;
        case PUSH_PROMISE: return PROTOCOL_ERROR;               // it was told not to
        case PING:
            if (id) return PROTOCOL_ERROR;
            if (body.size() != 8) return FRAME_SIZE_ERROR;
            if (!(flags & ACK)) post(frame(PING, ACK, 0, body));
            return 0;
        case GOAWAY: {
            if (id) return PROTOCOL_ERROR;
            if (body.size() < 8) return FRAME_SIZE_ERROR;
            closing = true;
            // Those after the last that it saw can go elsewhere, as nothing was done for them.
            uint32_t last = number(body, 0, 4) & 0x7FFFFFFF, code = number(body, 4, 4);
            for (auto i = streams.upper_bound(last); i != streams.end(); i = streams.erase(i))
                if (i->second) { i->second->advice = code == HTTP_1_1_REQUIRED ? Wire::older : Wire::once_more; i->second->end(RESET); }
            return 0;
        }
        case WINDOW_UPDATE: {
            if (body.size() != 4) return FRAME_SIZE_ERROR;
            if (idle) return PROTOCOL_ERROR;
            uint32_t v = number(body, 0, 4) & 0x7FFFFFFF;
            if (!id) return !v ? PROTOCOL_ERROR : (window += v) > MOST_WINDOW ? FLOW_CONTROL_ERROR : 0;
            if (s && (!v || (s->window += v) > MOST_WINDOW)) drop(id, v ? FLOW_CONTROL_ERROR : PROTOCOL_ERROR);
            return 0;
        }
        default: return 0;                                      // kinds that we don't know are passed over
    }
}
uint32_t Session::headers() {
    uint32_t id = block_stream;
    block_stream = 0;
    std::vector<hpack::Field> fields;
    // Also those of a stream that is gone, as they change the table.
    if (!decoder.decode(block, fields, MOST_FIELDS)) return COMPRESSION_ERROR;
    block.clear();
    auto found = streams.find(id);
    if (found == streams.end()) return 0;
    auto *s = found->second;
    if (s && !s->answered) {
        std::string status, lines;
        bool good = true;
        for (auto &[name, value] : fields) {
            // Nothing that would be more than one line.
            for (char c : value) good = good && c != '\r' && c != '\n' && c;
            for (char c : name) good = good && static_cast<uint8_t>(c) > 32 && c != 127 && !(c >= 'A' && c <= 'Z');
            if (name.empty() || name.find(':', 1) != std::string::npos) good = false;
            else if (name[0] == ':') { good = good && name == ":status" && status.empty() && lines.empty() && value.size() == 3; status = value; }
            // The body's end is the stream's.
            else if (name != "connection" && name != "transfer-encoding" && name != "keep-alive" && name != "proxy-connection" && name != "upgrade") lines += name + ": " + value + "\r\n";
        }
        for (char c : status) good = good && c >= '0' && c <= '9';
        bool early = status[0] == '1';
        if (!good || status.empty() || status == "101" || (early && block_ends)) { drop(id, PROTOCOL_ERROR); return 0; }
        s->came += "HTTP/2.0 " + status + "\r\n" + lines + "\r\n";
        s->answered = !early;
    } else if (s && !block_ends) { drop(id, PROTOCOL_ERROR); return 0; }     // what comes after the body ends it
    if (block_ends) { if (s) s->end(OK); if (!s || s->sent_all) streams.erase(found); }
    return 0;
}

// A stream.

DWORD Stream::start(DWORD timeout) {
    // The request's head becomes fields.
    std::vector<hpack::Field> fields(4), others;
    size_t end = head.find("\r\n"), a = head.find(' '), b = head.rfind(' ', end);
    fields[0] = { ":method", head.substr(0, a) };
    fields[1] = { ":scheme", "https" };
    fields[3] = { ":path", head.substr(a + 1, b - a - 1) };
    if (fields[3].second.empty()) fields[3].second = "/";
    Headers given;
    parse(head.substr(end + 2), given);
    bool ended = true;
    for (auto &h : given) {
        auto name = lower(h.name);
        if (name == "host") { fields[2] = { ":authority", h.value }; continue; }
        if (name == "transfer-encoding") { chunked = lower(h.value).find("chunked") != std::string::npos; ended = ended && !chunked; continue; }
        if (name == "connection" || name == "keep-alive" || name == "proxy-connection" || name == "upgrade" || name == "http2-settings" || (name == "te" && lower(h.value) != "trailers")) continue;
        if (name == "content-length") { left = strtoull(h.value.c_str(), nullptr, 10); if (left) ended = false; }
        others.push_back({ name, h.value });
    }
    if (chunked) std::erase_if(others, [](auto &f) { return f.first == "content-length"; });
    fields.insert(fields.end(), others.begin(), others.end());

    std::unique_lock g(session->lock);
    // It waits until the server lets another one begin.
    if (!wait(g, timeout, [&] { return session->closing || session->streams.size() + (holds ? 0 : session->promised) < session->most_streams; })) return TIMEOUT;
    if (stopped) return CANCELLED;
    if (!session->open_to_more()) { advice = once_more; return RESET; }
    id = session->next;
    session->next += 2;
    session->streams[id] = this;
    if (std::exchange(holds, false)) session->promised--;
    window = session->first_window;
    auto block = hpack::encode(fields, session->shrink);
    session->shrink = false;
    std::string frames;
    for (size_t i = 0; !i || i < block.size(); i += FRAME) {
        uint8_t flags = i + FRAME >= block.size() ? END_HEADERS : 0;
        if (!i && ended) flags |= END_STREAM;
        frames += frame(i ? CONTINUATION : HEADERS, flags, id, block.substr(i, FRAME));
    }
    session->post(std::move(frames));
    sent_all = ended;
    begun = true;
    return OK;
}
DWORD Stream::send(const char *at, size_t n, bool last, DWORD timeout) {
    while (n || last) {
        std::unique_lock g(session->lock);
        bool in_time = wait(g, timeout, [&] { return !n || (window > 0 && session->window > 0); });
        if (stopped) return CANCELLED;
        // The server may answer without the rest of the body.
        if (over && !failed) { sent_all = true; return OK; }
        if (over || session->dead) return failed ? error : session->error;
        if (!in_time) return TIMEOUT;
        size_t k = n ? std::min({ n, FRAME, static_cast<size_t>(window), static_cast<size_t>(session->window) }) : 0;
        bool ends = last && k == n;
        window -= static_cast<int64_t>(k);
        session->window -= static_cast<int64_t>(k);
        session->post(frame(DATA, ends ? END_STREAM : 0, id, std::string(at, k)));
        at += k;
        n -= k;
        if (ends) { sent_all = true; last = false; }
        g.unlock();
        if (DWORD e = session->wire->sent(MOST_UNSENT, timeout)) return e;
    }
    return OK;
}
DWORD Stream::put(const void *from, size_t n, DWORD timeout) {
    auto *at = static_cast<const char *>(from);
    auto *end = at + n;
    if (!begun) {
        head.append(at, n);
        size_t e = head.find("\r\n\r\n");
        if (e == std::string::npos) return OK;
        auto rest = head.substr(e + 4);
        head.resize(e + 2);
        if (DWORD error = start(timeout)) return error;
        return rest.empty() ? OK : put(rest.data(), rest.size(), timeout);
    }
    if (sent_all) return OK;
    if (!chunked) {
        n = std::min<uint64_t>(n, left);
        left -= n;
        return send(at, n, !left, timeout);
    }
    // The program made chunks for HTTP/1.1. Their bytes alone go on.
    while (at < end && !sent_all) {
        if (part == data) {
            size_t k = std::min<uint64_t>(static_cast<size_t>(end - at), left);
            if (DWORD e = send(at, k, false, timeout)) return e;
            at += k;
            if (!(left -= k)) part = data_end;
            continue;
        }
        char c = *at++;
        if (c != '\n') { line += c; if (line.size() > 16384) return INVALID_HEADER; continue; }
        auto l = trim(line);
        line.clear();
        if (part == data_end) part = size_line;
        else if (part == trailer) { if (l.empty()) if (DWORD e = send(nullptr, 0, true, timeout)) return e; }
        else { left = strtoull(l.c_str(), nullptr, 16); part = left ? data : trailer; }
    }
    return OK;
}
DWORD Stream::fill(DWORD timeout) {
    if (at) { in.erase(0, at); at = 0; }
    std::unique_lock g(session->lock);
    bool in_time = wait(g, timeout, [&] { return !came.empty(); });
    if (stopped) return CANCELLED;
    if (!came.empty()) {
        if (owed && !over && !session->dead) session->post(frame(WINDOW_UPDATE, 0, id, big_endian(static_cast<uint32_t>(owed), 4)));
        owed = 0;
        in += came;
        came.clear();
        return OK;
    }
    if (over && !failed) { ended = true; return OK; }
    if (over || session->dead) return failed ? error : session->error;
    if (!in_time) extended_error = 10060;
    return in_time ? OK : TIMEOUT;
}

} // namespace

std::shared_ptr<Wire> on_known(const Target &target, const std::string &group, bool marked, bool queue) {
    std::vector<std::shared_ptr<Session>> kept;                 // let go of without the lock
    std::lock_guard g(sessions_lock);
    std::shared_ptr<Session> best;
    bool room = false;                                          // it is taken at once, so that no two see the same
    auto [i, end] = sessions().equal_range(target.key());
    for (; i != end; ++i) if (auto s = i->second.lock()) {
        kept.push_back(s);
        std::lock_guard h(s->lock);
        if (!s->open_to_more() || !(group.empty() || s->wire->group == group || (!marked && s->wire->group.empty()))) continue;
        room = s->streams.size() + s->promised < s->most_streams;
        if (room) { s->promised++; best = s; break; }
        if (queue && !best) best = s;
    }
    if (!best) return nullptr;
    { std::lock_guard h(best->lock); best->last_use = clock::now(); }
    auto stream = std::make_shared<Stream>(best, room);
    stream->used = true;
    return stream;
}
std::shared_ptr<Wire> on_new(std::shared_ptr<Wire> connection, DWORD keep_alive) {
    auto s = std::make_shared<Session>();
    s->wire = std::move(connection);
    s->keep_alive = keep_alive;
    s->promised = 1;
    s->begin();
    auto stream = std::make_shared<Stream>(s, true);
    std::lock_guard g(sessions_lock);
    sessions().emplace(s->wire->target.key(), s);
    return stream;
}
void close_idle() {
    std::vector<std::shared_ptr<Session>> all;
    { std::lock_guard g(sessions_lock); for (auto &s : sessions()) if (auto one = s.second.lock()) all.push_back(one); }
    for (auto &s : all) {
        std::lock_guard g(s->lock);
        s->closing = true;
        if (!s->live()) s->wire->interrupt();
    }
}

} // namespace net::http2
