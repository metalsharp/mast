// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// FTP, see ftp.hpp.
#include <algorithm>
#include <cstring>
#include <ctime>
#include "ftp.hpp"

namespace net {

constexpr size_t LONGEST_ANSWER = 1 << 16, LONGEST_LIST = 64 << 20;

Ftp::~Ftp() {
    // A word of parting, whose answer nobody waits for.
    if (control && control->up()) { control->post("QUIT\r\n"); control->sent(0, 500); }
}
void Ftp::cancel() {
    std::lock_guard g(lock);
    stopped = true;
    if (control) control->interrupt();
    if (busy) busy->interrupt();
}
void Ftp::drop_data() { std::lock_guard g(lock); if (busy) busy->interrupt(); }
std::shared_ptr<Wire> Ftp::make(const std::string &host, uint16_t port) {
    Target t;
    t.host = host;
    t.port = port;
    return make_wire(t);
}

DWORD Ftp::answer() {
    // Lines up to one that begins with the number of the first and a space.
    text.clear();
    code = 0;
    std::string first;
    for (;;) {
        size_t end;
        while ((end = control->in.find('\n', control->at)) == std::string::npos) {
            if (control->ended) return FTP_DROPPED;
            if (control->have() > LONGEST_ANSWER) return INVALID_RESPONSE;
            if (DWORD e = control->fill(settings.receive_timeout)) return e;
        }
        auto line = control->in.substr(control->at, end - control->at);
        control->at = end + 1;
        while (!line.empty() && line.back() == '\r') line.pop_back();
        text += line + "\r\n";
        if (text.size() > LONGEST_ANSWER) return INVALID_RESPONSE;
        bool number = line.size() >= 3 && std::all_of(line.begin(), line.begin() + 3, [](char c) { return c >= '0' && c <= '9'; });
        if (first.empty()) { if (!number) return INVALID_RESPONSE; first = line.substr(0, 3); }
        if (number && line.substr(0, 3) == first && (line.size() == 3 || line[3] != '-')) break;
    }
    code = atoi(first.c_str());
    events.received(static_cast<DWORD>(text.size()));
    return OK;
}
DWORD Ftp::say(const std::string &line) {
    // More than one line would be more than one command.
    if (line.empty() || line.find_first_of(std::string("\r\n\0", 3)) != std::string::npos) return BAD_PARAMETER;
    if (!control) return WRONG_STATE;
    events.sending();
    auto all = line + "\r\n";
    if (DWORD e = control->put(all.data(), all.size(), settings.send_timeout)) return e;
    events.sent(static_cast<DWORD>(all.size()));
    events.receiving();
    return answer();
}
DWORD Ftp::command(const std::string &line) {
    if (lower(line.substr(0, 4)) == "type") type = 0;
    DWORD e = say(line);
    return e ? e : judge();
}
DWORD Ftp::open(const std::string &host, uint16_t port, const std::string &user, const std::string &pass) {
    auto w = make(host, port ? port : 21);
    { std::lock_guard g(lock); if (stopped) return CANCELLED; control = w; }
    events.resolving(host);
    if (DWORD e = w->connect(settings.connect_timeout)) return e;
    events.resolved(host, w->remote);
    events.connecting(w->remote, w->remote_port);
    events.connected(w->remote, w->remote_port);
    // 120: it will be ready soon.
    do if (DWORD e = answer()) return e; while (code == 120);
    if (code != 220) return SERVER_SAYS_NO;
    if (DWORD e = say("USER " + user)) return e;
    if (code == 331) {
        if (DWORD e = say("PASS " + pass)) return e;
        if (code >= 400) return WRONG_PASSWORD;
    } else if (code >= 400) return WRONG_USER;
    // 332 wants an account, which there is none to give for.
    return code / 100 == 2 ? static_cast<DWORD>(OK) : LOGIN_FAILURE;
}
DWORD Ftp::transfer(const std::string &line, bool as_text, std::shared_ptr<Wire> &data) {
    char wanted = as_text ? 'A' : 'I';
    if (type != wanted) {
        if (DWORD e = command(std::string("TYPE ") + wanted)) return e;
        type = wanted;
    }
    unsigned port = 0;
    bool six = control->remote.find(':') != std::string::npos;
    if (!six) {
        if (DWORD e = say("PASV")) return e;
        unsigned v[6];
        auto at = code == 227 ? text.find_first_of("0123456789", 4) : std::string::npos;
        if (at != std::string::npos && sscanf(text.c_str() + at, "%u,%u,%u,%u,%u,%u", v, v + 1, v + 2, v + 3, v + 4, v + 5) == 6 && v[4] < 256 && v[5] < 256) port = v[4] << 8 | v[5];
    }
    if (!port) {
        if (DWORD e = say("EPSV")) return e;
        // 229 Entering Extended Passive Mode (|||6446|)
        auto at = code == 229 ? text.find("|||") : std::string::npos;
        if (at != std::string::npos) port = static_cast<unsigned>(strtoul(text.c_str() + at + 3, nullptr, 10));
    }
    if (!port || port > 65535) return FTP_NOT_PASSIVE;
    auto w = make(control->remote, static_cast<uint16_t>(port));
    { std::lock_guard g(lock); if (stopped) return CANCELLED; busy = w; }
    DWORD e = w->connect(settings.connect_timeout);
    if (!e) e = say(line);
    if (!e && code >= 300) e = SERVER_SAYS_NO;
    if (e) { w->interrupt(); std::lock_guard g(lock); busy.reset(); return e; }
    data = w;
    return OK;
}
DWORD Ftp::read(Wire &data, void *to, DWORD n, DWORD *got, bool fill) {
    while (*got < n) {
        if (!data.have()) {
            if (data.ended || (*got && !fill)) break;
            if (DWORD e = data.fill(settings.receive_timeout)) return e;
            continue;
        }
        auto k = std::min<size_t>(data.have(), n - *got);
        memcpy(static_cast<char *>(to) + *got, data.in.data() + data.at, k);
        data.at += k;
        *got += static_cast<DWORD>(k);
    }
    return OK;
}
DWORD Ftp::done(Wire &data) {
    data.interrupt();
    { std::lock_guard g(lock); busy.reset(); }
    // The word may have come with the first already.
    if (code / 100 == 2) return OK;
    DWORD e = answer();
    return e ? e : judge();
}
DWORD Ftp::list(const std::string &what, std::vector<File> &out) {
    std::shared_ptr<Wire> data;
    if (DWORD e = transfer(what.empty() ? "LIST" : "LIST " + what, true, data)) return e;
    std::string all;
    DWORD error = OK;
    while (!error) {
        char piece[16384];
        DWORD got = 0;
        error = read(*data, piece, sizeof piece, &got, false);
        if (!got) break;
        all.append(piece, got);
        if (all.size() > LONGEST_LIST) error = INVALID_RESPONSE;
    }
    if (DWORD e = done(*data); !error) error = e;
    if (error) return error;
    time_t now = time(nullptr);
    tm here;
    localtime_r(&now, &here);
    for (auto &line : split(all, "\n")) { File f; if (list_line(line, timegm(&here), f)) out.push_back(f); }
    return OK;
}
uint64_t Ftp::size_of(const std::string &name) {
    // As it is said of the bytes, not of text.
    if (type != 'I' && !command("TYPE I")) type = 'I';
    if (command("SIZE " + name) || code != 213) return UNKNOWN;
    char *end;
    auto n = strtoull(text.c_str() + 4, &end, 10);
    return end == text.c_str() + 4 ? UNKNOWN : n;
}

bool list_line(const std::string &given, int64_t now, Ftp::File &out) {
    auto line = given;
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
    // Words, and where the next begins.
    size_t at = 0;
    auto word = [&] { while (at < line.size() && line[at] == ' ') at++; size_t b = at; while (at < line.size() && line[at] != ' ') at++; return line.substr(b, at - b); };
    auto number = [](const std::string &t) { return !t.empty() && std::all_of(t.begin(), t.end(), [](char c) { return c >= '0' && c <= '9'; }); };
    SYSTEMTIME t{};
    char half = 0;
    int a, b, c, h, m, used = 0;
    if (line.empty()) return false;
    if (line[0] >= '0' && line[0] <= '9') {
        // 01-31-26  03:04PM       <DIR>          name
        if (sscanf(line.c_str(), "%d-%d-%d%n", &a, &b, &c, &used) != 3 || !used) return false;
        at = static_cast<size_t>(used);
        auto hour = word(), size = word();
        if (sscanf(hour.c_str(), "%d:%d%c", &h, &m, &half) < 2) return false;
        if (half == 'P' || half == 'p') h = h % 12 + 12; else if (half) h %= 12;
        if (c < 100) c += c < 70 ? 2000 : 1900;
        t.year = static_cast<WORD>(c), t.month = static_cast<WORD>(a), t.day = static_cast<WORD>(b);
        out.folder = lower(size) == "<dir>";
        if (!out.folder) { if (!number(size)) return false; out.size = strtoull(size.c_str(), nullptr, 10); }
        while (at < line.size() && line[at] == ' ') at++;
    } else {
        // drwxr-xr-x   2 owner group  4096 Jan 31 12:34 name, with a year for the hour of what is old.
        if (!strchr("-dlbcps", line[0]) || line.find(' ') < 10) return false;
        static const char *const MONTHS[] = { "jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec" };
        out.folder = line[0] == 'd';
        std::string last;
        for (int month = 0; !month;) {
            auto w = word();
            if (w.empty()) return false;
            if (number(last)) {
                for (int i = 0; i < 12; i++) if (lower(w) == MONTHS[i]) month = i + 1;
                size_t back = at;
                auto day = month ? word() : "", when = month ? word() : "";
                if (month && (!number(day) || (!number(when) && when.find(':') == std::string::npos))) { month = 0; at = back; }
                else if (month) {
                    t.month = static_cast<WORD>(month), t.day = static_cast<WORD>(atoi(day.c_str()));
                    if (sscanf(when.c_str(), "%d:%d", &h, &m) != 2) { t.year = static_cast<WORD>(atoi(when.c_str())); h = m = 0; }
                } else if (sscanf(w.c_str(), "%d-%d-%d", &a, &b, &c) == 3 && a > 999 && sscanf(word().c_str(), "%d:%d", &h, &m) == 2) {
                    month = b;
                    t.year = static_cast<WORD>(a), t.month = static_cast<WORD>(b), t.day = static_cast<WORD>(c);
                }
                if (month) out.size = out.folder ? 0 : strtoull(last.c_str(), nullptr, 10);
            }
            last = w;
        }
        // One space, as the name may begin with others.
        if (at < line.size()) at++;
    }
    if (h < 0 || h > 23 || m < 0 || m > 59 || t.month < 1 || t.month > 12 || t.day < 1 || t.day > 31) return false;
    t.hour = static_cast<WORD>(h), t.minute = static_cast<WORD>(m);
    if (!t.year) {
        // The last such day, though the server's clock may be a day ahead.
        time_t n = now;
        tm y;
        gmtime_r(&n, &y);
        t.year = static_cast<WORD>(y.tm_year + 1900);
        if (unix_time(t) > now + 86400) t.year--;
    }
    out.time = unix_time(t);
    out.name = line.substr(at);
    if (line[0] == 'l') if (auto to = out.name.find(" -> "); to != std::string::npos) out.name.resize(to);
    // A listing of one file may name it with its folder.
    if (auto slash = out.name.find_last_of('/'); slash != std::string::npos) out.name = out.name.substr(slash + 1);
    return !out.name.empty() && out.name != "." && out.name != "..";
}
bool file_matches(const std::string &pattern, const std::string &name) {
    if (pattern == "*.*") return true;
    auto p = lower(pattern), n = lower(name);
    size_t i = 0, k = 0, star = std::string::npos, from = 0;
    while (k < n.size()) {
        if (i < p.size() && p[i] == '*') { star = i++; from = k; }
        else if (i < p.size() && (p[i] == '?' || p[i] == n[k])) { i++; k++; }
        else if (star != std::string::npos) { i = star + 1; k = ++from; }
        else return false;
    }
    while (i < p.size() && p[i] == '*') i++;
    return i == p.size();
}

} // namespace net
