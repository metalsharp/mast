// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The tasks of a container. A task is an XML file in C:\Windows\System32\Tasks, by the Task Scheduler's schema, and a folder of
// tasks is a folder there. What became of a task's runs is in C:\ProgramData\Microsoft\Windows\Schedule. Windows has a service
// that starts tasks at their times. Here a process that uses the Task Scheduler does it, one of the container's at a time: no
// task starts while no such process runs. From Microsoft's documentation of the schema and of each trigger.
#include "tasks.hpp"
#include <algorithm>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

namespace tasks {

// The elements that each has, in the order in which they are written.
static const std::map<std::u16string, std::vector<const char16_t *>> &schema() {
#define TRIGGER u"Repetition", u"StartBoundary", u"EndBoundary", u"ExecutionTimeLimit", u"Enabled"
    static const std::map<std::u16string, std::vector<const char16_t *>> s = {
        { u"Task", { u"RegistrationInfo", u"Triggers", u"Principals", u"Settings", u"Data", u"Actions" } },
        { u"RegistrationInfo", { u"SecurityDescriptor", u"Date", u"Author", u"Version", u"Description", u"Documentation", u"URI", u"Source" } },
        { u"Triggers", { u"BootTrigger", u"RegistrationTrigger", u"IdleTrigger", u"TimeTrigger", u"EventTrigger", u"LogonTrigger", u"SessionStateChangeTrigger", u"CalendarTrigger", u"WnfStateChangeTrigger" } },
        { u"BootTrigger", { TRIGGER, u"Delay" } }, { u"RegistrationTrigger", { TRIGGER, u"Delay" } }, { u"IdleTrigger", { TRIGGER } }, { u"TimeTrigger", { TRIGGER, u"RandomDelay" } },
        { u"EventTrigger", { TRIGGER, u"Subscription", u"Delay", u"PeriodOfOccurrence", u"NumberOfOccurrences", u"MatchingElement", u"ValueQueries" } }, { u"LogonTrigger", { TRIGGER, u"UserId", u"Delay" } },
        { u"SessionStateChangeTrigger", { TRIGGER, u"StateChange", u"UserId", u"Delay" } },
        { u"CalendarTrigger", { TRIGGER, u"RandomDelay", u"ScheduleByDay", u"ScheduleByWeek", u"ScheduleByMonth", u"ScheduleByMonthDayOfWeek" } },
        { u"Repetition", { u"Interval", u"Duration", u"StopAtDurationEnd" } }, { u"ValueQueries", { u"Value" } },
        { u"ScheduleByDay", { u"DaysInterval" } }, { u"ScheduleByWeek", { u"WeeksInterval", u"DaysOfWeek" } }, { u"ScheduleByMonth", { u"DaysOfMonth", u"Months" } }, { u"ScheduleByMonthDayOfWeek", { u"Weeks", u"DaysOfWeek", u"Months" } },
        { u"DaysOfMonth", { u"Day" } }, { u"Weeks", { u"Week" } },
        { u"DaysOfWeek", { u"Sunday", u"Monday", u"Tuesday", u"Wednesday", u"Thursday", u"Friday", u"Saturday" } },
        { u"Months", { u"January", u"February", u"March", u"April", u"May", u"June", u"July", u"August", u"September", u"October", u"November", u"December" } },
        { u"Principals", { u"Principal" } }, { u"Principal", { u"UserId", u"LogonType", u"GroupId", u"DisplayName", u"RunLevel", u"ProcessTokenSidType", u"RequiredPrivileges" } }, { u"RequiredPrivileges", { u"Privilege" } },
        { u"Settings", { u"AllowStartOnDemand", u"RestartOnFailure", u"MultipleInstancesPolicy", u"DisallowStartIfOnBatteries", u"StopIfGoingOnBatteries", u"AllowHardTerminate", u"StartWhenAvailable", u"NetworkProfileName",
            u"RunOnlyIfNetworkAvailable", u"WakeToRun", u"Enabled", u"Hidden", u"DeleteExpiredTaskAfter", u"IdleSettings", u"NetworkSettings", u"ExecutionTimeLimit", u"Priority", u"RunOnlyIfIdle", u"UseUnifiedSchedulingEngine",
            u"DisallowStartOnRemoteAppSession", u"MaintenanceSettings", u"Volatile" } },
        { u"RestartOnFailure", { u"Interval", u"Count" } }, { u"IdleSettings", { u"Duration", u"WaitTimeout", u"StopOnIdleEnd", u"RestartOnIdle" } }, { u"NetworkSettings", { u"Name", u"Id" } },
        { u"MaintenanceSettings", { u"Period", u"Deadline", u"Exclusive" } },
        { u"Actions", { u"Exec", u"ComHandler", u"SendEmail", u"ShowMessage" } }, { u"Exec", { u"Command", u"Arguments", u"WorkingDirectory", u"HideAppWindow" } }, { u"ComHandler", { u"ClassId", u"Data" } },
        { u"SendEmail", { u"Server", u"Subject", u"To", u"Cc", u"Bcc", u"ReplyTo", u"From", u"HeaderFields", u"Body", u"Attachments" } }, { u"ShowMessage", { u"Title", u"Body" } },
    };
#undef TRIGGER
    return s;
}
// Those whose children are written in the order in which they came.
static bool sequence(const std::u16string &n) { return n == u"Triggers" || n == u"Actions" || n == u"DaysOfMonth" || n == u"Weeks" || n == u"ValueQueries" || n == u"RequiredPrivileges"; }
static const char16_t *const SPACE = u"http://schemas.microsoft.com/windows/2004/02/mit/task";

static Node add(const Node &parent, const std::u16string &name) {
    auto n = std::make_shared<Xml>();
    n->name = name;
    auto s = schema().find(parent->name);
    size_t at = parent->children.size();
    if (s != schema().end() && !sequence(parent->name)) {
        auto rank = [&](const std::u16string &c) { size_t i = 0; while (i < s->second.size() && s->second[i] != c) i++; return i; };
        size_t mine = rank(name);
        at = 0;
        while (at < parent->children.size() && rank(parent->children[at]->name) <= mine) at++;
    }
    parent->children.insert(parent->children.begin() + long(at), n);
    parent->text.clear();
    return n;
}
static Node walk(Node at, const char16_t *path, bool make) {
    std::u16string p = path;
    while (at && !p.empty()) {
        size_t slash = p.find(u'/');
        std::u16string n = p.substr(0, slash);
        p = slash == p.npos ? u"" : p.substr(slash + 1);
        Node c = at->child(n);
        at = c || !make ? c : add(at, n);
    }
    return at;
}
Node place(const Node &at, const char16_t *path) { return walk(at, path, true); }
std::u16string get(const Node &at, const char16_t *path, const std::u16string &otherwise) { Node n = walk(at, path, false); return n ? xml_trimmed(n->text) : otherwise; }
void set(const Node &at, const char16_t *path, const std::u16string &value) {
    if (!value.empty()) { place(at, path)->text = value; return; }
    std::u16string p = path;
    size_t slash = p.rfind(u'/');
    Node parent = slash == p.npos ? at : walk(at, p.substr(0, slash).c_str(), false);
    std::u16string n = slash == p.npos ? p : p.substr(slash + 1);
    if (parent) std::erase_if(parent->children, [&](const Node &c) { return c->name == n; });
}

Node blank() {
    auto t = std::make_shared<Xml>();
    t->name = u"Task";
    t->attributes = { { u"version", u"1.2" }, { u"xmlns", SPACE } };
    for (auto n : { u"RegistrationInfo", u"Triggers", u"Settings", u"Actions" }) add(t, n);
    return t;
}

// Times.

static int64_t days_of(int64_t y, int64_t m, int64_t d) {      // since 1970, in the Gregorian calendar
    y -= m <= 2;
    int64_t era = (y >= 0 ? y : y - 399) / 400, of_era = y - era * 400, of_year = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + of_era * 365 + of_era / 4 - of_era / 100 + of_year - 719468;
}
static void date_of(int64_t days, int64_t &y, int64_t &m, int64_t &d) {
    days += 719468;
    int64_t era = (days >= 0 ? days : days - 146096) / 146097, e = days - era * 146097, yoe = (e - e / 1460 + e / 36524 - e / 146096) / 365, doy = e - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp + (mp < 10 ? 3 : -9);
    y = yoe + era * 400 + (m <= 2);
}
static int64_t length_of_month(int64_t y, int64_t m) { return days_of(m == 12 ? y + 1 : y, m == 12 ? 1 : m + 1, 1) - days_of(y, m, 1); }
static int64_t zone(time_t t) { struct tm l; localtime_r(&t, &l); return l.tm_gmtoff; }
int64_t now() { time_t t = time(nullptr); return t + zone(t); }
int64_t read_time(const std::u16string &text) {
    std::string t = narrow(text.c_str());
    int y, m, d, h, i, n = 0;
    double s = 0;
    if (sscanf(t.c_str(), "%4d-%2d-%2dT%2d:%2d%n", &y, &m, &d, &h, &i, &n) != 5 || n < 14) return -1;
    if (y < 1601 || m < 1 || m > 12 || d < 1 || d > length_of_month(y, m) || h < 0 || h > 23 || i < 0 || i > 59) return -1;
    std::string rest = t.substr(size_t(n));
    if (!rest.empty() && rest[0] == ':') { int k = 0; if (sscanf(rest.c_str(), ":%lf%n", &s, &k) != 1 || s < 0 || s >= 61) return -1; rest = rest.substr(size_t(k)); }
    int64_t at = days_of(y, m, d) * 86400 + h * 3600 + i * 60 + int64_t(s);
    if (rest.empty()) return at;
    int zh = 0, zm = 0, k = 0;
    if (rest != "Z" && !(sscanf(rest.c_str() + 1, "%2d:%2d%n", &zh, &zm, &k) == 2 && size_t(k + 1) == rest.size() && (rest[0] == '+' || rest[0] == '-'))) return -1;
    at -= (rest[0] == '-' ? -1 : 1) * (zh * 3600 + zm * 60);
    return at + zone(at);
}
std::u16string write_time(int64_t t) {
    int64_t days = (t >= 0 ? t : t - 86399) / 86400, s = t - days * 86400, y, m, d;
    date_of(days, y, m, d);
    char out[40];
    snprintf(out, sizeof out, "%04lld-%02lld-%02lldT%02lld:%02lld:%02lld", y, m, d, s / 3600, s / 60 % 60, s % 60);
    return widen(out);
}
bool read_duration(const std::u16string &text, int64_t &seconds) {
    std::string t = narrow(text.c_str());
    if (t.size() < 3 || t[0] != 'P') return false;
    seconds = 0;
    bool time = false;
    for (size_t i = 1; i < t.size();) {
        if (t[i] == 'T' && !time) { time = true; if (++i == t.size()) return false; continue; }
        char *end;
        double n = strtod(t.c_str() + i, &end);
        if (end == t.c_str() + i || n < 0 || n > 1e9) return false;
        i = size_t(end - t.c_str());
        double unit = 0;
        if (i < t.size()) switch (t[i]) { case 'Y': unit = 365 * 86400; break; case 'M': unit = time ? 60 : 30 * 86400; break; case 'D': unit = 86400; break; case 'H': unit = 3600; break; case 'S': unit = 1; break; default: break; }
        if (unit == 0 || (time != (t[i] == 'H' || t[i] == 'S' || (t[i] == 'M' && time)))) return false;
        seconds += int64_t(n * unit);
        i++;
    }
    return true;
}
std::u16string write_duration(int64_t s) {
    std::u16string t = u"P";
    if (s >= 86400) t += number(s / 86400) + u"D";
    if (s % 86400 || !s) {
        t += u"T";
        if (s % 86400 / 3600) t += number(s % 86400 / 3600) + u"H";
        if (s / 60 % 60) t += number(s / 60 % 60) + u"M";
        if (s % 60 || !s) t += number(s % 60) + u"S";
    }
    return t;
}
DATE date(int64_t t) { return { t > 0 ? double(t) / 86400.0 + 25569.0 : 0.0 }; }
SYSTEMTIME system_time(int64_t t) {
    int64_t days = t / 86400, s = t % 86400, y, m, d;
    date_of(days, y, m, d);
    return { WORD(y), WORD(m), WORD((days + 4) % 7), WORD(d), WORD(s / 3600), WORD(s / 60 % 60), WORD(s % 60), 0 };
}
int64_t from_system(const SYSTEMTIME &t) { return days_of(t.year, t.month, t.day) * 86400 + t.hour * 3600 + t.minute * 60 + t.second; }

// What the schema says of a definition, as far as it matters here.
static HRESULT check_below(const Node &n, const std::u16string &parent) {
    static const std::vector<const char16_t *> times = { u"StartBoundary", u"EndBoundary", u"Date" }, durations = { u"ExecutionTimeLimit", u"Interval", u"Duration", u"Delay", u"RandomDelay", u"WaitTimeout", u"DeleteExpiredTaskAfter", u"Period", u"Deadline" },
        truths = { u"Enabled", u"StopAtDurationEnd", u"AllowStartOnDemand", u"DisallowStartIfOnBatteries", u"StopIfGoingOnBatteries", u"AllowHardTerminate", u"StartWhenAvailable", u"RunOnlyIfNetworkAvailable", u"WakeToRun", u"Hidden",
            u"RunOnlyIfIdle", u"StopOnIdleEnd", u"RestartOnIdle", u"UseUnifiedSchedulingEngine", u"DisallowStartOnRemoteAppSession", u"Volatile", u"Exclusive", u"HideAppWindow" };
    auto among = [&](const std::vector<const char16_t *> &all) { return std::any_of(all.begin(), all.end(), [&](auto x) { return n->name == x; }); };
    std::u16string v = xml_trimmed(n->text);
    int64_t seconds;
    if (among(times) && read_time(v) < 0) return INVALID_VALUE;
    if (among(durations) && parent != u"Task" && !read_duration(v, seconds)) return INVALID_VALUE;
    if (among(truths) && v != u"true" && v != u"false" && v != u"1" && v != u"0") return INVALID_VALUE;
    if (n->name == u"Priority" && (v.empty() || v.size() > 2 || v[0] < '0' || v[0] > '9' || atoi(narrow(v.c_str()).c_str()) > 10)) return INVALID_VALUE;
    if (n->name == u"Data" || n->name == u"Subscription" || n->name == u"HeaderFields" || n->name == u"Attachments") return S_OK;      // anything
    auto s = schema().find(n->name);
    for (auto &c : n->children) {
        if (s == schema().end() || std::none_of(s->second.begin(), s->second.end(), [&](auto x) { return c->name == x; })) return UNEXPECTED_NODE;
        HRESULT r = check_below(c, n->name);
        if (r < 0) return r;
    }
    return S_OK;
}
HRESULT check(const Node &t) {
    if (!t || t->name != u"Task") return UNEXPECTED_NODE;
    auto space = t->attribute(u"xmlns");
    if (!space || *space != SPACE) return BAD_NAMESPACE;
    HRESULT r = check_below(t, u"");
    if (r < 0) return r;
    Node actions = t->child(u"Actions");
    if (!actions || actions->children.empty()) return MISSING_NODE;
    for (auto &a : actions->children) if ((a->name == u"Exec" && get(a, u"Command").empty()) || (a->name == u"ComHandler" && get(a, u"ClassId").empty())) return MISSING_NODE;
    if (Node all = t->child(u"Triggers")) for (auto &g : all->children) if ((g->name == u"TimeTrigger" || g->name == u"CalendarTrigger") && !g->child(u"StartBoundary")) return MISSING_NODE;
    return S_OK;
}
Node read(const std::u16string &xml, HRESULT &error) {
    Node t = xml_read(xml);
    error = t ? check(t) : MALFORMED;
    return error < 0 ? nullptr : t;
}

// When a trigger comes.

static int index_in(const char16_t *list, const std::u16string &name) {
    auto &all = schema().at(list);
    for (size_t i = 0; i < all.size(); i++) if (name == all[i]) return int(i);
    return -1;
}
uint32_t mask(const Node &at, const char16_t *path, const char16_t *list) {
    Node n = walk(at, path, false);
    uint32_t m = 0;
    if (n) for (auto &c : n->children) if (int i = index_in(list, c->name); i >= 0) m |= 1u << i;
    return m;
}
void set_mask(const Node &at, const char16_t *path, const char16_t *list, uint32_t m) {
    Node n = place(at, path);
    n->children.clear();
    auto &all = schema().at(list);
    for (size_t i = 0; i < all.size(); i++) if (m >> i & 1) add(n, all[i]);
}
struct Schedule {
    int64_t start = -1, end = -1, every = 0, during = 0;       // the repetition; `during` 0 is without an end
    int kind = 0, interval = 1;                                 // 0 once, 1 days, 2 weeks, 3 days of months, 4 weekdays of months
    uint32_t days = 0, weeks = 0, months = 0;
    bool last = false;
    explicit Schedule(const Node &g) {
        if (get(g, u"Enabled", u"true") == u"false" || get(g, u"Enabled", u"true") == u"0") return;
        start = read_time(get(g, u"StartBoundary"));
        std::u16string e = get(g, u"EndBoundary");
        if (!e.empty()) end = read_time(e);
        if (!read_duration(get(g, u"Repetition/Interval"), every)) every = 0;
        if (!read_duration(get(g, u"Repetition/Duration"), during)) during = 0;
        auto count = [&](const char16_t *path) { return std::max(1, atoi(narrow(get(g, path, u"1").c_str()).c_str())); };
        if (g->name == u"TimeTrigger") return;
        if (g->name != u"CalendarTrigger") { start = -1; return; }
        if (g->child(u"ScheduleByDay")) { kind = 1; interval = count(u"ScheduleByDay/DaysInterval"); }
        else if (g->child(u"ScheduleByWeek")) { kind = 2; interval = count(u"ScheduleByWeek/WeeksInterval"); days = mask(g, u"ScheduleByWeek/DaysOfWeek", u"DaysOfWeek"); if (!days) days = 1u << weekday(start / 86400); }
        else if (Node m = g->child(u"ScheduleByMonth")) {
            kind = 3;
            if (Node d = m->child(u"DaysOfMonth")) for (auto &c : d->children) { auto v = xml_trimmed(c->text); if (v == u"Last") last = true; else { int n = atoi(narrow(v.c_str()).c_str()); if (n > 0 && n < 32) days |= 1u << n; } }
            months = mask(m, u"Months", u"Months");
        } else if (Node w = g->child(u"ScheduleByMonthDayOfWeek")) {
            kind = 4;
            days = mask(w, u"DaysOfWeek", u"DaysOfWeek");
            if (Node k = w->child(u"Weeks")) for (auto &c : k->children) { auto v = xml_trimmed(c->text); if (v == u"Last") last = true; else { int n = atoi(narrow(v.c_str()).c_str()); if (n > 0 && n < 5) weeks |= 1u << n; } }
            months = mask(w, u"Months", u"Months");
        } else start = -1;
        if (kind > 2 && !months) months = 0xFFF;
    }
    static int weekday(int64_t day) { return int(((day + 4) % 7 + 7) % 7); }       // Sunday is 0
    bool on(int64_t day) const {
        int64_t first = start / 86400, y, m, d;
        if (day < first) return false;
        switch (kind) {
        case 0: return day == first;
        case 1: return (day - first) % interval == 0;
        case 2: return days >> weekday(day) & 1 && ((day - weekday(day)) - (first - weekday(first))) / 7 % interval == 0;
        }
        date_of(day, y, m, d);
        if (!(months >> (m - 1) & 1)) return false;
        bool at_end = kind == 3 ? d == length_of_month(y, m) : d + 7 > length_of_month(y, m);
        if (kind == 3) return days >> d & 1 || (last && at_end);
        return days >> weekday(day) & 1 && (weeks >> ((d - 1) / 7 + 1) & 1 || (last && at_end));
    }
    int64_t after(int64_t t) const {
        if (start < 0) return -1;
        int64_t clock = start % 86400, best = -1, day = std::max(t, start) / 86400;
        // A repetition of the start before.
        if (every > 0) for (int64_t d = day, n = 0; d >= start / 86400 && n < 800; d = kind ? d - 1 : start / 86400, n++) {
            if (on(d) && d * 86400 + clock <= t) {
                int64_t base = d * 86400 + clock, k = (t - base) / every + 1, at = base + k * every;
                if (!during || at < base + during) best = at;
                break;
            }
            if (!kind && d == start / 86400) break;
        }
        for (int64_t d = day, n = 0; n < 366 * 9; d++, n++) {
            if (on(d) && d * 86400 + clock > t) { if (best < 0 || d * 86400 + clock < best) best = d * 86400 + clock; break; }
            if (!kind && d > start / 86400) break;
        }
        return best < 0 || (end >= 0 && best > end) ? -1 : best;
    }
};
int64_t next(const Node &task, int64_t after) {
    int64_t best = -1;
    if (Node all = task->child(u"Triggers")) for (auto &g : all->children) { int64_t t = Schedule(g).after(after); if (t >= 0 && (best < 0 || t < best)) best = t; }
    return best;
}

// Files.

static std::u16string tasks_folder() { return system_folder() + u"\\Tasks"; }
static std::u16string file_of(const std::u16string &path) { return tasks_folder() + (path == u"\\" ? u"" : path); }
static const std::u16string &state_folder() { static const std::u16string at = u"C:\\ProgramData\\Microsoft\\Windows\\Schedule"; return at; }
static std::string state_file(const std::u16string &path, bool make) {
    // One file for each, by its path in lower case.
    std::string n;
    for (char c : narrow(lower(path).substr(1).c_str())) { if (isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_') n += c; else { char h[8]; snprintf(h, sizeof h, "%%%02X", static_cast<unsigned char>(c)); n += h; } }
    if (n.size() > 200) n = n.substr(0, 180) + std::to_string(std::hash<std::string>()(n));
    std::u16string at = state_folder() + u"\\" + widen(n) + u".state";
    return make ? writable(at) : mac_path(at);
}
static std::string lock_file(const char16_t *name) {
    static std::mutex m;
    static std::map<std::u16string, std::string> known;
    std::lock_guard g(m);
    auto &at = known[name];
    if (at.empty() && make_folders(state_folder())) at = writable(state_folder() + u"\\" + name);
    return at;
}
struct Lock {
    int f;
    Lock() : f(open(lock_file(u"tasks.lock").c_str(), O_RDWR | O_CLOEXEC)) { if (f >= 0) while (flock(f, LOCK_EX) && errno == EINTR); }
    ~Lock() { if (f >= 0) close(f); }
};

std::u16string clean(const std::u16string &folder, const std::u16string &path, HRESULT &error) {
    error = hr(0x8007007B);                                     // ERROR_INVALID_NAME
    std::u16string all = path.starts_with(u"\\") ? path : folder + (folder.ends_with(u"\\") ? u"" : u"\\") + path, out;
    for (size_t i = 0; i < all.size();) {
        size_t e = std::min(all.find(u'\\', i), all.size());
        std::u16string n = all.substr(i, e - i);
        i = e + 1;
        if (n.empty()) continue;
        if (n == u"." || n == u".." || n.front() == ' ' || n.back() == ' ' || n.back() == '.' || n.size() > 238 || n.find_first_of(u"<>:\"/|?*") != n.npos) return {};
        for (char16_t c : n) if (c < 32) return {};
        out += u"\\" + n;
    }
    error = S_OK;
    return out.empty() ? u"\\" : out;
}
struct FOUND { DWORD attributes; uint32_t times[6]; DWORD size_high, size_low, reserved[2]; WCHAR name[260], short_name[14]; };
static_assert(sizeof(FOUND) == 592);
std::vector<Entry> list(const std::u16string &folder, HRESULT &error) {
    std::vector<Entry> all;
    FOUND f{};
    error = S_OK;
    HANDLE h = program<HANDLE>("kernel32.dll", "FindFirstFileW", (file_of(folder) + u"\\*").c_str(), mbi::out<BYTE, mbi::fixed(592)>{ reinterpret_cast<BYTE *>(&f) });
    if (uint32_t(h.value) == 0xFFFFFFFF) { if (folder != u"\\") error = hr(0x80070002); return all; }
    do {
        std::u16string n = f.name;
        if (n != u"." && n != u"..") all.push_back({ n, (f.attributes & 16) != 0 });
        f = {};                                                 // in a 32-bit process only what isn't zero comes back from a call
    } while (program<BOOL>("kernel32.dll", "FindNextFileW", h, mbi::out<BYTE, mbi::fixed(592)>{ reinterpret_cast<BYTE *>(&f) }));
    program<BOOL>("kernel32.dll", "FindClose", h);
    std::sort(all.begin(), all.end(), [](const Entry &a, const Entry &b) { return lower(a.name) < lower(b.name); });
    return all;
}
static DWORD attributes(const std::u16string &path) { return program<DWORD>("kernel32.dll", "GetFileAttributesW", file_of(path).c_str()); }
bool is_folder(const std::u16string &path) { DWORD a = attributes(path); return path == u"\\" || (a != 0xFFFFFFFF && a & 16); }
HRESULT load(const std::u16string &path, Node &out) {
    DWORD a = attributes(path);
    std::string data;
    if (a == 0xFFFFFFFF || a & 16 || !read_file(mac_path(file_of(path)), data)) return hr(0x80070002);
    std::u16string text;
    if (data.size() >= 2 && uint8_t(data[0]) == 0xFF && uint8_t(data[1]) == 0xFE) { text.resize(data.size() / 2 - 1); memcpy(text.data(), data.data() + 2, text.size() * 2); } else text = widen(data);
    HRESULT r;
    out = read(text, r);
    return r;
}
static HRESULT put(const std::u16string &path, const Node &task) {
    std::u16string text = u"\xFEFF" + xml_text(task) + u"\r\n";
    DWORD e = 0;
    std::string at = writable(file_of(path), &e);
    if (at.empty()) return hr(0x80070000 | (e ? e : 5));
    return write_file(at, { reinterpret_cast<const char *>(text.data()), text.size() * 2 }) ? S_OK : E_ACCESSDENIED;
}
static State read_state(const std::u16string &path) {
    State s;
    std::string data;
    if (!read_file(state_file(path, false), data)) return s;
    for (size_t i = 0; i < data.size();) {
        size_t e = std::min(data.find('\n', i), data.size());
        std::string line = data.substr(i, e - i);
        i = e + 1;
        unsigned long long a = 0;
        char id[64] = {};
        unsigned pid = 0;
        int n = 0;
        if (sscanf(line.c_str(), "ran %llu", &a) == 1) s.last_run = a;
        else if (sscanf(line.c_str(), "result %llu", &a) == 1) s.result = uint32_t(a);
        else if (sscanf(line.c_str(), "missed %llu", &a) == 1) s.missed = uint32_t(a);
        else if (sscanf(line.c_str(), "runs %63s %u %llu %n", id, &pid, &a, &n) == 3) s.running.push_back({ widen(id), n ? widen(line.substr(size_t(n))) : u"", pid, a });
    }
    return s;
}
static void write_state(const std::u16string &path, const State &s) {
    std::string t = "ran " + std::to_string(s.last_run) + "\nresult " + std::to_string(s.result) + "\nmissed " + std::to_string(s.missed) + "\n";
    for (auto &r : s.running) t += "runs " + narrow(r.id.c_str()) + " " + std::to_string(r.process) + " " + std::to_string(r.started) + " " + narrow(r.action.c_str()) + "\n";
    write_file(state_file(path, true), t);
}
static void change(const std::u16string &path, const std::function<void(State &)> &what) { Lock l; State s = read_state(path); what(s); write_state(path, s); }

static bool alive(DWORD process) {
    HANDLE h = program<HANDLE>("kernel32.dll", "OpenProcess", DWORD(0x100000), BOOL(0), process);
    if (!h.value) return false;
    DWORD r = program<DWORD>("kernel32.dll", "WaitForSingleObject", h, DWORD(0));
    program<BOOL>("kernel32.dll", "CloseHandle", h);
    return r == 258;
}
State state(const std::u16string &path) {
    State s;
    auto ended = [](const Instance &i) { return i.process && !alive(i.process); };
    { Lock l; s = read_state(path); }
    // Whoever started it writes down what it gave, a moment after its end. Unless that one is gone too.
    for (int i = 0; i < 50 && std::any_of(s.running.begin(), s.running.end(), ended); i++) { usleep(10000); Lock l; s = read_state(path); }
    if (std::any_of(s.running.begin(), s.running.end(), ended)) { change(path, [&](State &now) { std::erase_if(now.running, ended); s = now; }); }
    return s;
}

HRESULT save(const std::u16string &path, const Node &task, int32_t flags) {
    HRESULT r = check(task);
    if (r < 0) return r;
    DWORD there = attributes(path);
    if (there != 0xFFFFFFFF && there & 16) return hr(0x800700B7);
    if (there != 0xFFFFFFFF && !(flags & 4)) return hr(0x800700B7);
    if (there == 0xFFFFFFFF && !(flags & 2)) return hr(0x80070002);
    if (flags & 1) return S_OK;
    if (!make_folders(file_of(path.substr(0, std::max<size_t>(path.rfind(u'\\'), 0))))) return hr(0x80070003);
    r = put(path, task);
    if (r >= 0 && there == 0xFFFFFFFF) { Lock l; write_state(path, State()); }
    return r;
}
HRESULT remove(const std::u16string &path) {
    DWORD a = attributes(path);
    if (a == 0xFFFFFFFF || a & 16) return hr(0x80070002);
    if (!delete_file(file_of(path))) return hr(0x80070000 | host->get_last_error());
    Lock l;
    std::string s = state_file(path, false);
    if (!s.empty()) unlink(s.c_str());
    return S_OK;
}
HRESULT make_folder(const std::u16string &path) {
    if (attributes(path) != 0xFFFFFFFF) return hr(0x800700B7);
    return make_folders(file_of(path)) ? S_OK : E_ACCESSDENIED;
}
HRESULT remove_folder(const std::u16string &path) {
    if (path == u"\\" || !is_folder(path)) return path == u"\\" ? E_ACCESSDENIED : hr(0x80070002);
    return program<BOOL>("kernel32.dll", "RemoveDirectoryW", file_of(path).c_str()) ? S_OK : hr(0x80070000 | host->get_last_error());
}

// Runs.

static std::u16string filled(std::u16string t, const std::vector<std::u16string> &arguments) {
    // $(Arg0) to $(Arg31)
    for (size_t i = 0; i < 32; i++) {
        std::u16string n = u"$(Arg" + number(int64_t(i)) + u")";
        for (size_t at = 0; (at = t.find(n, at)) != t.npos;) { std::u16string v = i < arguments.size() ? arguments[i] : u""; t.replace(at, n.size(), v); at += v.size(); }
    }
    return t;
}
static DWORD start(const Node &action, const std::vector<std::u16string> &arguments, bool hidden, Instance &one, HANDLE &process) {
    std::u16string command = expanded(get(action, u"Command")), rest = filled(expanded(get(action, u"Arguments")), arguments), folder = expanded(get(action, u"WorkingDirectory"));
    if (command.size() > 1 && command.front() == '"' && command.back() == '"') command = command.substr(1, command.size() - 2);
    if (folder.size() > 1 && folder.front() == '"' && folder.back() == '"') folder = folder.substr(1, folder.size() - 2);
    std::u16string line = u"\"" + command + u"\"" + (rest.empty() ? u"" : u" " + rest);
    one.action = command;
    return start_program(u"", line, folder.empty() ? system_folder() : folder, &one.process, &process, hidden ? 0 : -1);
}
HRESULT stop(const std::u16string &path, const std::u16string &instance) {
    State s = state(path);
    bool any = false;
    for (auto &i : s.running) if (instance.empty() || i.id == instance) {
        any = true;
        HANDLE h = program<HANDLE>("kernel32.dll", "OpenProcess", DWORD(1), BOOL(0), i.process);
        if (!h.value) continue;
        program<BOOL>("kernel32.dll", "TerminateProcess", h, uint32_t(TERMINATED));
        program<BOOL>("kernel32.dll", "CloseHandle", h);
    }
    if (any) change(path, [&](State &n) { std::erase_if(n.running, [&](const Instance &i) { return instance.empty() || i.id == instance; }); n.result = uint32_t(TERMINATED); });
    return any ? S_OK : NOT_RUNNING;
}
static HRESULT start_actions(const std::u16string &path, const Node &task, const std::vector<std::u16string> &arguments, Instance &one) {
    GUID id;
    arc4random_buf(&id, sizeof id);
    one.id = guid_text(id);
    one.started = file_time();
    std::vector<Node> actions;
    if (Node a = task->child(u"Actions")) actions = a->children;
    // One that isn't a program is neither run nor waited for.
    std::erase_if(actions, [](const Node &a) { return a->name != u"Exec"; });
    if (actions.empty()) { change(path, [&](State &s) { s.last_run = one.started; s.result = 0x80070032; }); return hr(0x80070032); }
    HANDLE process{0};
    DWORD e = start(actions[0], arguments, get(actions[0], u"HideAppWindow") == u"true", one, process);
    change(path, [&](State &s) { s.last_run = one.started; s.result = e ? 0x80070000 | e : uint32_t(RUNNING); if (!e) s.running.push_back(one); });
    if (e) return S_OK;                                         // as on Windows the result tells of it
    int64_t limit = 72 * 3600;
    if (!read_duration(get(task, u"Settings/ExecutionTimeLimit", u"PT72H"), limit)) limit = 0;
    start_thread([=] {
        Instance now = one;
        HANDLE p = process;
        uint64_t end = limit ? file_time() + uint64_t(limit) * 10000000 : ~0ull;
        for (size_t i = 0;; ) {
            DWORD code = 0;
            for (;;) {
                if (program<DWORD>("kernel32.dll", "WaitForSingleObject", p, DWORD(500)) != 258) break;
                if (leaving) return;
                if (file_time() >= end) { program<BOOL>("kernel32.dll", "TerminateProcess", p, uint32_t(TERMINATED)); end = ~0ull; }
            }
            program<BOOL>("kernel32.dll", "GetExitCodeProcess", p, mbi::out<DWORD>{ &code });
            program<BOOL>("kernel32.dll", "CloseHandle", p);
            bool goes_on = ++i < actions.size(), there = false;
            DWORD wrong = 0;
            change(path, [&](State &s) { for (auto &r : s.running) there |= r.id == now.id; });
            if (goes_on && there) wrong = start(actions[i], arguments, get(actions[i], u"HideAppWindow") == u"true", now, p);
            // One that was stopped is no longer there, and its result stays.
            change(path, [&](State &s) {
                if (!there) return;
                std::erase_if(s.running, [&](const Instance &r) { return r.id == now.id; });
                if (goes_on && !wrong) s.running.push_back(now); else s.result = wrong ? 0x80070000 | wrong : code;
            });
            if (!goes_on || !there || wrong) return;
        }
    });
    return S_OK;
}
HRESULT run(const std::u16string &path, const std::vector<std::u16string> &arguments, Instance &out) {
    Node task;
    HRESULT r = load(path, task);
    if (r < 0) return r;
    State s = state(path);
    if (!s.running.empty()) {
        std::u16string policy = get(task, u"Settings/MultipleInstancesPolicy", u"IgnoreNew");
        if (policy == u"IgnoreNew") { out = s.running.front(); return S_OK; }
        if (policy == u"StopExisting") stop(path, u"");
        if (policy == u"Queue") {
            out = {};
            start_thread([=] { while (!leaving && !state(path).running.empty()) usleep(300000); Instance i; if (!leaving) start_actions(path, task, arguments, i); });
            return hr(0x00041325);                              // SCHED_S_TASK_QUEUED
        }
    }
    return start_actions(path, task, arguments, out);
}

// The clock. One process of the container has its lock, and the time of its file says until when the triggers were looked at.
static void all_tasks(const std::u16string &folder, std::vector<std::u16string> &out, int depth = 0) {
    HRESULT r;
    if (depth < 16) for (auto &e : list(folder, r)) { std::u16string at = (folder == u"\\" ? u"" : folder) + u"\\" + e.name; if (e.folder) all_tasks(at, out, depth + 1); else out.push_back(at); }
}
static bool is_true(const Node &t, const char16_t *path, bool otherwise) { auto v = get(t, path, otherwise ? u"true" : u"false"); return v == u"true" || v == u"1"; }
static void clock_thread() {
    std::string at = lock_file(u"clock");
    int f = at.empty() ? -1 : open(at.c_str(), O_RDWR | O_CLOEXEC);
    if (f < 0) { say(MBI_LOG_ERROR, "the Task Scheduler has no place for its clock"); return; }
    while (!leaving && flock(f, LOCK_EX | LOCK_NB)) usleep(1000000);
    // What came while nobody looked is for tasks that start when they can.
    int64_t seen = now(), before = seen;
    char known[24] = {};
    if (pread(f, known, sizeof known - 1, 0) > 0) before = std::min(seen, int64_t(atoll(known)));
    bool first = true;
    while (!leaving) {
        int64_t t = now();
        if (t > seen || first) {
            std::vector<std::u16string> all;
            all_tasks(u"\\", all);
            for (auto &path : all) {
                Node task;
                if (load(path, task) < 0 || !is_true(task, u"Settings/Enabled", true)) continue;
                int64_t due = next(task, seen);
                bool fires = due >= 0 && due <= t;
                if (first && !fires) {
                    // Only what came since the task was last changed was missed.
                    struct stat was;
                    int64_t from = before;
                    if (!stat(mac_path(file_of(path)).c_str(), &was)) from = std::max(from, int64_t(was.st_mtime) + zone(was.st_mtime));
                    int64_t missed = from < seen ? next(task, from) : -1;
                    if (missed >= 0 && missed <= seen) { if (is_true(task, u"Settings/StartWhenAvailable", false)) fires = true; else change(path, [](State &n) { n.missed++; }); }
                }
                Instance i;
                if (fires) { say(MBI_LOG_INFO, "the task %s starts by its trigger", narrow(path.c_str()).c_str()); run(path, {}, i); }
            }
            seen = t;
            first = false;
            int n = snprintf(known, sizeof known, "%020lld", t);
            pwrite(f, known, size_t(n), 0);
        }
        usleep(500000);
    }
}
void begin() { static std::once_flag once; std::call_once(once, [] { start_thread(clock_thread); }); }

} // namespace tasks
