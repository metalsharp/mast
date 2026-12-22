// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Cookies, by RFC 6265. Those of wininet.dll that last are in the bridge's cache folder of the program.
#include <algorithm>
#include <cstdio>
#include <ctime>
#include <fcntl.h>
#include <unistd.h>
#include "net.hpp"

namespace net {

static bool domain_matches(const std::string &host, const std::string &domain) {
    return host == domain || (host.size() > domain.size() && host.ends_with(domain) && host[host.size() - domain.size() - 1] == '.' && !isdigit(static_cast<uint8_t>(host.back())));
}
static bool path_matches(const std::string &path, const std::string &of) {
    return path == of || (path.starts_with(of) && (of.back() == '/' || path[of.size()] == '/'));
}
static std::string path_of(const Url &url) { return url.path.substr(0, url.path.find('?')); }

bool Jar::take(const Url &from, const std::string &line, bool from_program) {
    Cookie c;
    size_t semi = std::min(line.find(';'), line.size()), eq = line.find('=');
    if (eq != std::string::npos && eq < semi) { c.name = trim(line.substr(0, eq)); c.value = trim(line.substr(eq + 1, semi - eq - 1)); }
    else c.value = trim(line.substr(0, semi));
    if (c.name.empty() && c.value.empty()) return false;
    auto host = lower(from.host);
    c.domain = host;
    auto path = path_of(from);
    size_t slash = path.rfind('/');
    c.path = slash == std::string::npos || !slash ? "/" : path.substr(0, slash);
    int64_t now = time(nullptr);
    bool has_age = false, gone = false;
    for (auto &part : split(line.substr(semi), ";")) {
        size_t k = part.find('=');
        auto name = lower(trim(part.substr(0, k))), value = k == std::string::npos ? "" : trim(part.substr(k + 1));
        if (name == "domain" && !value.empty()) {
            auto d = lower(value[0] == '.' ? value.substr(1) : value);
            // Not for a whole top-level domain, nor for others.
            if (!domain_matches(host, d) || (d != host && d.find('.') == std::string::npos)) return false;
            c.domain = d;
            c.host_only = false;
        } else if (name == "path" && !value.empty() && value[0] == '/') c.path = value;
        else if (name == "secure") c.secure = true;
        else if (name == "httponly") c.http_only = true;
        else if (name == "max-age") { has_age = true; int64_t s = strtoll(value.c_str(), nullptr, 10); gone = s <= 0; c.expires = now + std::clamp<int64_t>(s, 0, 34560000); }
        else if (name == "expires" && !has_age) { SYSTEMTIME t; if (parse_date(value, t)) { c.expires = std::max<int64_t>(unix_time(t), 1); gone = c.expires <= now; } }
    }
    if (c.secure && !from.secure() && !from_program) return false;
    std::lock_guard g(lock);
    load();
    auto old = std::find_if(all.begin(), all.end(), [&](const Cookie &x) { return x.name == c.name && x.domain == c.domain && x.path == c.path; });
    bool file = c.expires || (old != all.end() && old->expires);
    if (old != all.end()) { if (gone) all.erase(old); else *old = c; }
    else if (!gone) all.push_back(c);
    if (file) save();
    return true;
}
std::vector<Jar::Cookie> Jar::of(const Url &url, bool http_only) {
    std::lock_guard g(lock);
    load();
    int64_t now = time(nullptr);
    std::erase_if(all, [&](const Cookie &c) { return c.expires && c.expires <= now; });
    std::vector<Cookie> out;
    auto host = lower(url.host), path = path_of(url);
    for (auto &c : all) {
        if (c.host_only ? host != c.domain : !domain_matches(host, c.domain)) continue;
        if (!path_matches(path, c.path) || (c.secure && !url.secure()) || (c.http_only && !http_only)) continue;
        out.push_back(c);
    }
    std::stable_sort(out.begin(), out.end(), [](const Cookie &a, const Cookie &b) { return a.path.size() > b.path.size(); });
    return out;
}
std::string Jar::header(const Url &url) {
    std::string t;
    for (auto &c : of(url, true)) t += (t.empty() ? "" : "; ") + (c.name.empty() ? "" : c.name + "=") + c.value;
    return t;
}
void Jar::end_session() { std::lock_guard g(lock); load(); std::erase_if(all, [](const Cookie &c) { return !c.expires; }); }

static std::string file() {
    char t[4096];
    size_t n = host->cache_folder(t, sizeof t);
    return n && n <= sizeof t ? std::string(t) + "/cookies" : "";
}
// One cookie in a line, its parts between tabs.
void Jar::load() {
    if (loaded || !lasting) return;
    loaded = true;
    FILE *f = fopen(file().c_str(), "r");
    if (!f) return;
    char *line = nullptr;
    size_t room = 0;
    for (ssize_t n; (n = getline(&line, &room, f)) > 0; ) {
        std::vector<std::string> p(1);
        for (ssize_t i = 0; i < n && line[i] != '\n'; i++) if (line[i] == '\t') p.emplace_back(); else p.back() += line[i];
        if (p.size() == 6) all.push_back({ p[4], p[5], p[0], p[1], strtoll(p[2].c_str(), nullptr, 10), p[3].find('h') != std::string::npos, p[3].find('s') != std::string::npos, p[3].find('o') != std::string::npos });
    }
    free(line);
    fclose(f);
}
void Jar::save() {
    if (!lasting) return;
    auto to = file(), made = to + "." + std::to_string(getpid());
    if (to.empty()) return;
    int d = open(made.c_str(), O_CREAT | O_WRONLY | O_TRUNC, 0600);
    FILE *f = d < 0 ? nullptr : fdopen(d, "w");
    if (!f) return;
    for (auto &c : all) {
        if (!c.expires || (c.name + c.value + c.path).find_first_of("\t\n") != std::string::npos) continue;
        fprintf(f, "%s\t%s\t%lld\t%s%s%s\t%s\t%s\n", c.domain.c_str(), c.path.c_str(), static_cast<long long>(c.expires), c.host_only ? "h" : "", c.secure ? "s" : "", c.http_only ? "o" : "", c.name.c_str(), c.value.c_str());
    }
    bool good = !ferror(f);
    if (fclose(f) || !good || rename(made.c_str(), to.c_str())) unlink(made.c_str());
}

} // namespace net
