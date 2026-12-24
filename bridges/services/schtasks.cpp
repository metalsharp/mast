// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What schtasks.exe does, which only asks taskschd.dll for it (runtime/src/programs.rt): /create, /delete, /query, /run, /end and
// /change, by Microsoft's pages of the command. The tasks are those of the interfaces.
#include "tasks.hpp"
#include <algorithm>
#include <map>

using namespace tasks;
static void print(const std::u16string &t, bool error = false) {
    std::string n = narrow(t.c_str());
    HANDLE out = program<HANDLE>("kernel32.dll", "GetStdHandle", DWORD(error ? -12 : -11));
    DWORD done = 0;
    program<BOOL>("kernel32.dll", "WriteFile", out, mbi::in<char, mbi::times(2)>{ n.data() }, DWORD(n.size()), mbi::out<DWORD>{ &done }, static_cast<void *>(nullptr));
}
// Whether the answer is yes. What has no input doesn't agree.
static bool agreed(const std::u16string &question) {
    print(question);
    char c = 0;
    DWORD got = 0;
    HANDLE in = program<HANDLE>("kernel32.dll", "GetStdHandle", DWORD(-10));
    bool yes = false;
    for (bool first = true; program<BOOL>("kernel32.dll", "ReadFile", in, mbi::out<char, mbi::times(2)>{ &c }, DWORD(1), mbi::out<DWORD>{ &got }, static_cast<void *>(nullptr)) && got && c != '\n'; first = false) if (first) yes = (c | 32) == 'y';
    return yes;
}
// The words of a command line, as C programs take it apart.
static std::vector<std::u16string> words(const std::u16string &l) {
    std::vector<std::u16string> all;
    for (size_t i = 0; i < l.size();) {
        while (i < l.size() && (l[i] == ' ' || l[i] == '\t')) i++;
        if (i == l.size()) break;
        std::u16string w;
        for (bool quoted = false; i < l.size() && (quoted || (l[i] != ' ' && l[i] != '\t')); i++) {
            size_t slashes = 0;
            while (i < l.size() && l[i] == '\\') { slashes++; i++; }
            if (i < l.size() && l[i] == '"') { w.append(slashes / 2, u'\\'); if (slashes % 2) w += u'"'; else quoted = !quoted; continue; }
            w.append(slashes, u'\\');
            if (i == l.size() || (!quoted && (l[i] == ' ' || l[i] == '\t'))) break;
            w += l[i];
        }
        all.push_back(w);
    }
    return all;
}

struct Wrong { std::u16string text; };
using Options = std::map<std::u16string, std::u16string>;
static int64_t count(const std::u16string &t, int64_t least, int64_t most, const char16_t *what) {
    int64_t n = 0;
    bool good = !t.empty() && t.size() < 9;
    for (char16_t c : t) if (c < '0' || c > '9') good = false; else n = n * 10 + c - '0';
    if (!good || n < least || n > most) throw Wrong{ u"Invalid syntax. Invalid value specified for the '" + std::u16string(what) + u"' option." };
    return n;
}
// HH:mm, in seconds.
static int64_t time_of_day(const std::u16string &t, const char16_t *what, int64_t hours = 23) {
    size_t c = t.find(u':');
    if (c == t.npos) throw Wrong{ u"Invalid syntax. Invalid value specified for the '" + std::u16string(what) + u"' option." };
    return count(t.substr(0, c), 0, hours, what) * 3600 + count(t.substr(c + 1), 0, 59, what) * 60;
}
// MM/DD/YYYY, which is the form of the language that programs run in, or YYYY/MM/DD.
static int64_t day_of(const std::u16string &t, const char16_t *what) {
    std::vector<int64_t> n;
    for (size_t i = 0; i <= t.size();) { size_t e = std::min(t.find_first_of(u"/-", i), t.size()); n.push_back(count(t.substr(i, e - i), 1, 9999, what)); i = e + 1; }
    if (n.size() == 3 && n[0] > 31) n = { n[1], n[2], n[0] };
    if (n.size() != 3 || n[0] > 12 || n[1] > 31 || n[2] < 1601) throw Wrong{ u"Invalid syntax. Invalid value specified for the '" + std::u16string(what) + u"' option." };
    SYSTEMTIME s{ WORD(n[2]), WORD(n[0]), 0, WORD(n[1]), 0, 0, 0, 0 };
    return from_system(s);
}
static uint32_t names(const std::u16string &t, const std::vector<std::u16string> &known, const char16_t *what) {
    if (t == u"*") return (1u << known.size()) - 1;
    uint32_t m = 0;
    for (size_t i = 0; i <= t.size();) {
        size_t e = std::min(t.find(u',', i), t.size()), k = 0;
        while (k < known.size() && !same(known[k], xml_trimmed(t.substr(i, e - i)))) k++;
        if (k == known.size()) throw Wrong{ u"Invalid syntax. Invalid value specified for the '" + std::u16string(what) + u"' option." };
        m |= 1u << k;
        i = e + 1;
    }
    return m;
}
static const std::vector<std::u16string> DAYS = { u"SUN", u"MON", u"TUE", u"WED", u"THU", u"FRI", u"SAT" }, WEEKS = { u"FIRST", u"SECOND", u"THIRD", u"FOURTH", u"LAST" };
static const std::vector<std::u16string> MONTHS = { u"JAN", u"FEB", u"MAR", u"APR", u"MAY", u"JUN", u"JUL", u"AUG", u"SEP", u"OCT", u"NOV", u"DEC" };

static void put_program(const Node &t, std::u16string run) {
    run = xml_trimmed(run);
    std::u16string command = run, rest;
    if (!run.empty() && (run[0] == '"' || run[0] == '\'')) { size_t e = run.find(run[0], 1); command = run.substr(1, e == run.npos ? run.npos : e - 1); if (e != run.npos) rest = xml_trimmed(run.substr(e + 1)); }
    else if (size_t e = run.find(u' '); e != run.npos) { command = run.substr(0, e); rest = xml_trimmed(run.substr(e)); }
    if (command.empty()) throw Wrong{ u"Invalid syntax. Value expected for '/tr'." };
    place(t, u"Actions")->children.clear();
    set(t, u"Actions/Exec/Command", command);
    set(t, u"Actions/Exec/Arguments", rest);
}
static void put_user(const Node &t, const Options &o) {
    if (auto u = o.find(u"ru"); u != o.end()) {
        bool system = u->second.empty() || same(u->second, u"SYSTEM") || same(u->second, u"NT AUTHORITY\\SYSTEM");
        set(t, u"Principals/Principal/UserId", system ? u"S-1-5-18" : u->second);
        if (!system) set(t, u"Principals/Principal/LogonType", o.count(u"rp") ? u"Password" : u"InteractiveToken");
    }
    if (auto l = o.find(u"rl"); l != o.end()) {
        if (!same(l->second, u"HIGHEST") && !same(l->second, u"LIMITED")) throw Wrong{ u"Invalid syntax. Invalid value specified for the '/RL' option." };
        set(t, u"Principals/Principal/RunLevel", same(l->second, u"HIGHEST") ? u"HighestAvailable" : u"LeastPrivilege");
    }
    if (Node p = place(t, u"Principals/Principal"); !p->children.empty()) { p->set_attribute(u"id", u"Author"); place(t, u"Actions")->set_attribute(u"Context", u"Author"); } else std::erase_if(t->children, [](const Node &c) { return c->name == u"Principals"; });
}
// How often it starts again within its time.
static void put_repetition(const Node &g, const Options &o, int64_t every, int64_t start) {
    int64_t during = 0;
    if (auto d = o.find(u"du"); d != o.end()) during = time_of_day(d->second, u"/DU", 9999);
    else if (auto e = o.find(u"et"); e != o.end()) { during = time_of_day(e->second, u"/ET") - start % 86400; if (during <= 0) during += 86400; }
    if (auto r = o.find(u"ri"); r != o.end()) every = count(r->second, 1, 599940, u"/RI") * 60;
    else if (during && !every) every = 600;
    if (!every) return;
    set(g, u"Repetition/Interval", write_duration(every));
    if (during) set(g, u"Repetition/Duration", write_duration(during));
    set(g, u"Repetition/StopAtDurationEnd", o.count(u"k") ? u"true" : u"false");
}
static Node made(const Options &o) {
    Node t = blank();
    auto has = [&](const char16_t *n) -> const std::u16string * { auto i = o.find(n); return i == o.end() ? nullptr : &i->second; };
    const std::u16string *sc = has(u"sc"), *mo = has(u"mo"), *d = has(u"d"), *m = has(u"m");
    if (!sc) throw Wrong{ u"Invalid syntax. Mandatory option '/sc' is missing." };
    if (!has(u"tr")) throw Wrong{ u"Invalid syntax. Mandatory option '/tr' is missing." };
    set(t, u"RegistrationInfo/Date", write_time(now()));
    set(t, u"RegistrationInfo/URI", *has(u"tn"));
    std::u16string kind = lower(*sc);
    static const std::map<std::u16string, const char16_t *> kinds = { { u"minute", u"TimeTrigger" }, { u"hourly", u"TimeTrigger" }, { u"once", u"TimeTrigger" }, { u"daily", u"CalendarTrigger" }, { u"weekly", u"CalendarTrigger" }, { u"monthly", u"CalendarTrigger" },
        { u"onstart", u"BootTrigger" }, { u"onlogon", u"LogonTrigger" }, { u"onidle", u"IdleTrigger" }, { u"onevent", u"EventTrigger" } };
    auto k = kinds.find(kind);
    if (k == kinds.end()) throw Wrong{ u"Invalid syntax. Invalid Schedule Type specified." };
    if (kind == u"once" && !has(u"st")) throw Wrong{ u"Invalid syntax. Mandatory option '/st' is missing." };
    Node g = place(place(t, u"Triggers"), k->second);
    int64_t start = has(u"st") ? time_of_day(*has(u"st"), u"/ST") : now() % 86400 / 60 * 60;
    start += has(u"sd") ? day_of(*has(u"sd"), u"/SD") : now() / 86400 * 86400;
    if (kind == u"minute" || kind == u"hourly") put_repetition(g, o, kind == u"minute" ? count(mo ? *mo : u"1", 1, 1439, u"/MO") * 60 : count(mo ? *mo : u"1", 1, 23, u"/MO") * 3600, start);
    else put_repetition(g, o, 0, start);
    bool timed = std::u16string(k->second) == u"TimeTrigger" || std::u16string(k->second) == u"CalendarTrigger";
    if (timed || has(u"sd")) set(g, u"StartBoundary", write_time(start));
    if (auto e = has(u"ed")) set(g, u"EndBoundary", write_time(day_of(*e, u"/ED") + 86399));
    set(g, u"Enabled", u"true");
    if (kind == u"daily") set(g, u"ScheduleByDay/DaysInterval", number(count(mo ? *mo : u"1", 1, 365, u"/MO")));
    else if (kind == u"weekly") {
        set(g, u"ScheduleByWeek/WeeksInterval", number(count(mo ? *mo : u"1", 1, 52, u"/MO")));
        // Without a day that of the start: Windows' command does so, though its page has Monday.
        set_mask(g, u"ScheduleByWeek/DaysOfWeek", u"DaysOfWeek", d ? names(*d, DAYS, u"/D") : 1u << system_time(start).day_of_week);
    } else if (kind == u"monthly") {
        uint32_t months = m ? names(*m, MONTHS, u"/M") : 0xFFF;
        size_t week = 0;
        while (mo && week < WEEKS.size() && !same(WEEKS[week], *mo)) week++;
        auto leaf = [](const Node &at, const char16_t *n, const std::u16string &v) { auto c = std::make_shared<Xml>(); c->name = n; c->text = v; at->children.push_back(c); };
        if (mo && week < WEEKS.size()) {
            if (!d) throw Wrong{ u"Invalid syntax. Mandatory option '/d' is missing." };
            leaf(place(g, u"ScheduleByMonthDayOfWeek/Weeks"), u"Week", week == 4 ? u"Last" : number(int64_t(week) + 1));
            set_mask(g, u"ScheduleByMonthDayOfWeek/DaysOfWeek", u"DaysOfWeek", names(*d, DAYS, u"/D"));
            set_mask(g, u"ScheduleByMonthDayOfWeek/Months", u"Months", months);
        } else {
            bool last = mo && same(*mo, u"LASTDAY");
            if (mo && !last && !m) { int64_t every = count(*mo, 1, 12, u"/MO"); months = 0; for (int64_t i = system_time(start).month - 1, n = 0; n < 12; n += every) months |= 1u << (i + n) % 12; }
            leaf(place(g, u"ScheduleByMonth/DaysOfMonth"), u"Day", last ? u"Last" : number(d ? count(*d, 1, 31, u"/D") : 1));
            set_mask(g, u"ScheduleByMonth/Months", u"Months", months);
        }
    } else if (kind == u"onidle") {
        if (!has(u"i")) throw Wrong{ u"Invalid syntax. Mandatory option '/i' is missing." };
        set(t, u"Settings/RunOnlyIfIdle", u"true");
        set(t, u"Settings/IdleSettings/Duration", write_duration(count(*has(u"i"), 1, 999, u"/I") * 60));
    } else if (kind == u"onevent") {
        if (!has(u"ec") || !mo) throw Wrong{ u"Invalid syntax. Mandatory option '/ec' is missing." };
        set(g, u"Subscription", u"<QueryList><Query Id=\"0\" Path=\"" + *has(u"ec") + u"\"><Select Path=\"" + *has(u"ec") + u"\">" + *mo + u"</Select></Query></QueryList>");
    }
    if (auto l = has(u"delay")) set(g, u"Delay", write_duration([&] { size_t c = l->find(u':'); if (c == l->npos) throw Wrong{ u"Invalid syntax. Invalid value specified for the '/DELAY' option." }; return count(l->substr(0, c), 0, 9999, u"/DELAY") * 60 + count(l->substr(c + 1), 0, 59, u"/DELAY"); }()));
    if (o.count(u"z")) set(t, u"Settings/DeleteExpiredTaskAfter", u"PT0S");
    put_user(t, o);
    put_program(t, *has(u"tr"));
    return t;
}

static void find_all(const std::u16string &folder, std::vector<std::u16string> &out) {
    HRESULT r;
    for (auto &e : list(folder, r)) { std::u16string at = (folder == u"\\" ? u"" : folder) + u"\\" + e.name; if (e.folder) find_all(at, out); else out.push_back(at); }
}
static std::u16string shown(int64_t t) {
    if (t < 0) return u"N/A";
    SYSTEMTIME s = system_time(t);
    char b[48];
    snprintf(b, sizeof b, "%u/%u/%u %u:%02u:%02u %s", s.month, s.day, s.year, s.hour % 12 ? s.hour % 12 : 12, s.minute, s.second, s.hour < 12 ? "AM" : "PM");
    return widen(b);
}
static std::u16string filled(std::u16string t, size_t width) { if (t.size() < width) t.append(width - t.size(), u' '); return t.substr(0, width); }
static void query(const Options &o) {
    std::vector<std::u16string> all;
    auto tn = o.find(u"tn");
    HRESULT r = S_OK;
    if (tn != o.end()) { std::u16string p = clean(u"\\", tn->second, r); Node t; if (r < 0 || (r = load(p, t)) < 0) throw r; all = { p }; } else find_all(u"\\", all);
    auto fo = o.find(u"fo");
    std::u16string form = fo == o.end() ? u"table" : lower(fo->second), out;
    if (form != u"table" && form != u"list" && form != u"csv") throw Wrong{ u"Invalid syntax. Invalid value specified for the '/FO' option." };
    if (o.count(u"xml")) {
        if (tn == o.end()) out = u"<?xml version=\"1.0\" encoding=\"UTF-16\" standalone=\"yes\"?>\r\n<Tasks>\r\n";
        for (auto &p : all) { Node t; if (load(p, t) < 0) continue; if (tn == o.end()) out += u"<!-- " + p + u" -->\r\n" + xml_text(t, false); else out += xml_text(t); out += u"\r\n"; }
        if (tn == o.end()) out += u"</Tasks>\r\n";
        print(out);
        return;
    }
    WCHAR computer[64] = {};
    DWORD room = 63;
    program<BOOL>("kernel32.dll", "GetComputerNameW", mbi::out<WCHAR, mbi::fixed(64)>{ computer }, mbi::io<DWORD>{ &room });
    std::u16string folder;
    bool heads = !o.count(u"nh"), first = true;
    for (auto &p : all) {
        Node t;
        if (load(p, t) < 0) continue;
        State s = state(p);
        bool on = get(t, u"Settings/Enabled", u"true") != u"false";
        std::u16string status = !on ? u"Disabled" : s.running.empty() ? u"Ready" : u"Running", when = on ? shown(next(t, now())) : u"N/A", in = p.substr(0, std::max<size_t>(p.rfind(u'\\'), 1));
        std::vector<std::pair<std::u16string, std::u16string>> f = { { u"HostName", computer }, { u"TaskName", p }, { u"Next Run Time", when }, { u"Status", status }, { u"Logon Mode", u"Interactive only" } };
        if (o.count(u"v")) {
            Node a = place(t, u"Actions");
            Node g = place(t, u"Triggers");
            std::u16string run = a->children.empty() ? u"N/A" : a->children[0]->name == u"Exec" ? get(a->children[0], u"Command") + (get(a->children[0], u"Arguments").empty() ? u"" : u" " + get(a->children[0], u"Arguments")) : u"COM handler";
            auto either = [](std::u16string v) { return v.empty() ? std::u16string(u"N/A") : v; };
            for (auto &x : std::vector<std::pair<std::u16string, std::u16string>>{ { u"Last Run Time", s.last_run ? shown(int64_t(s.last_run / 10000000) - 11644473600 + (now() - int64_t(time(nullptr)))) : u"N/A" }, { u"Last Result", number(int64_t(int32_t(s.result))) }, { u"Author", either(get(t, u"RegistrationInfo/Author")) },
                { u"Task To Run", run }, { u"Start In", a->children.empty() ? u"N/A" : either(get(a->children[0], u"WorkingDirectory")) }, { u"Comment", either(get(t, u"RegistrationInfo/Description")) }, { u"Scheduled Task State", on ? u"Enabled" : u"Disabled" },
                { u"Run As User", either(get(t, u"Principals/Principal/UserId")) }, { u"Schedule Type", g->children.empty() ? u"On demand only" : g->children[0]->name }, { u"Start Time", g->children.empty() ? u"N/A" : either(get(g->children[0], u"StartBoundary")) } }) f.push_back(x);
        }
        if (form == u"csv") {
            if (!o.count(u"v")) f = { f[1], f[2], f[3] };
            auto row = [&](bool head) { for (size_t i = 0; i < f.size(); i++) { std::u16string c = head ? f[i].first : f[i].second; for (size_t q = 0; (q = c.find(u'"', q)) != c.npos; q += 2) c.insert(q, 1, u'"'); out += (i ? u",\"" : u"\"") + c + u"\""; } out += u"\r\n"; };
            if (heads && first) row(true);
            row(false);
        } else if (form == u"list") {
            if (in != folder) out += u"\r\nFolder: " + in + u"\r\n"; else out += u"\r\n";
            for (auto &x : f) out += filled(x.first + u":", o.count(u"v") ? 38 : 15) + x.second + u"\r\n";
        } else {
            if (in != folder && heads) out += u"\r\nFolder: " + in + u"\r\n" + filled(u"TaskName", 40) + u" " + filled(u"Next Run Time", 22) + u" Status         \r\n" + std::u16string(40, u'=') + u" " + std::u16string(22, u'=') + u" " + std::u16string(15, u'=') + u"\r\n";
            out += filled(p.substr(p.rfind(u'\\') + 1), 40) + u" " + filled(when, 22) + u" " + filled(status, 15) + u"\r\n";
        }
        folder = in;
        first = false;
    }
    print(all.empty() ? u"\r\nFolder: \\\r\nINFO: There are no scheduled tasks presently available at your access level.\r\n" : out);
}
static void change(const std::u16string &path, const Options &o) {
    Node t;
    if (HRESULT r = load(path, t); r < 0) throw r;
    if (o.count(u"enable")) set(t, u"Settings/Enabled", u"true");
    if (o.count(u"disable")) set(t, u"Settings/Enabled", u"false");
    if (auto r = o.find(u"tr"); r != o.end()) put_program(t, r->second);
    put_user(t, o);
    if (o.count(u"z")) set(t, u"Settings/DeleteExpiredTaskAfter", u"PT0S");
    for (auto &g : place(t, u"Triggers")->children) {
        int64_t start = read_time(get(g, u"StartBoundary"));
        if (start < 0) start = now();
        if (auto x = o.find(u"st"); x != o.end()) start = start / 86400 * 86400 + time_of_day(x->second, u"/ST");
        if (auto x = o.find(u"sd"); x != o.end()) start = start % 86400 + day_of(x->second, u"/SD");
        if (o.count(u"st") || o.count(u"sd")) set(g, u"StartBoundary", write_time(start));
        if (auto x = o.find(u"ed"); x != o.end()) set(g, u"EndBoundary", write_time(day_of(x->second, u"/ED") + 86399));
        if (o.count(u"ri") || o.count(u"du") || o.count(u"et")) { int64_t every = 0; read_duration(get(g, u"Repetition/Interval"), every); put_repetition(g, o, every, start); }
    }
    if (HRESULT r = save(path, t, 4); r < 0) throw r;
}
static int32_t act(const std::vector<std::u16string> &w) {
    static const std::vector<std::u16string> verbs = { u"create", u"delete", u"query", u"change", u"run", u"end", u"showsid" }, alone = { u"f", u"k", u"it", u"np", u"z", u"v1", u"v", u"nh", u"enable", u"disable", u"hresult", u"i", u"?" };
    std::u16string verb = u"query";
    Options o;
    for (size_t i = 1; i < w.size(); i++) {
        if (w[i].empty() || (w[i][0] != '/' && w[i][0] != '-')) throw Wrong{ u"Invalid argument/option - '" + w[i] + u"'." };
        std::u16string n = lower(w[i].substr(1));
        if (i == 1 && std::find(verbs.begin(), verbs.end(), n) != verbs.end()) { verb = n; continue; }
        static const std::vector<std::u16string> known = { u"sc", u"mo", u"d", u"m", u"tn", u"tr", u"st", u"ri", u"et", u"du", u"sd", u"ed", u"ec", u"s", u"u", u"p", u"ru", u"rp", u"rl", u"delay", u"xml", u"fo" };
        bool single = std::find(alone.begin(), alone.end(), n) != alone.end() && !(n == u"i" && verb == u"create");
        if (!single && n != u"i" && std::find(known.begin(), known.end(), n) == known.end()) throw Wrong{ u"Invalid argument/option - '" + w[i] + u"'." };
        // /ru alone is the system's account, /xml alone is /query's.
        bool value = !single && i + 1 < w.size() && !(n == u"xml" && verb == u"query") && !((n == u"ru" || n == u"rp") && w[i + 1].starts_with(u"/"));
        if (!single && !value && n != u"ru" && n != u"rp" && !(n == u"xml" && verb == u"query")) throw Wrong{ u"Invalid syntax. Value expected for '" + w[i] + u"'." };
        o[n] = value ? w[++i] : u"";
    }
    if (o.count(u"?")) { print(u"\r\nSCHTASKS /parameter [arguments]\r\n\r\nParameter List:\r\n    /Create         Creates a new scheduled task.\r\n    /Delete         Deletes the scheduled task(s).\r\n    /Query          Displays all scheduled tasks.\r\n    /Change         Changes the properties of scheduled task.\r\n    /Run            Runs the scheduled task on demand.\r\n    /End            Stops the currently running scheduled task.\r\n"); return 0; }
    if (auto s = o.find(u"s"); s != o.end() && !s->second.empty() && s->second != u"." && !same(s->second, u"localhost") && s->second != u"127.0.0.1") { print(u"ERROR: The network path was not found.\r\n", true); return 1; }
    if (verb == u"query") { query(o); return 0; }
    auto tn = o.find(u"tn");
    if (tn == o.end() || tn->second.empty()) throw Wrong{ u"Invalid syntax. Mandatory option '/tn' is missing." };
    const std::u16string name = tn->second;
    if (verb == u"delete" && name == u"*") {
        std::vector<std::u16string> all;
        find_all(u"\\", all);
        if (!o.count(u"f") && !agreed(u"WARNING: Are you sure you want to remove all the tasks (Y/N)? ")) return 0;
        for (auto &p : all) { if (HRESULT r = tasks::remove(p); r < 0) throw r; print(u"SUCCESS: The scheduled task \"" + p + u"\" was successfully deleted.\r\n"); }
        return 0;
    }
    HRESULT r;
    std::u16string path = clean(u"\\", name, r);
    if (path.empty()) throw r;
    Node t;
    bool there = load(path, t) >= 0;
    if (verb == u"create") {
        if (auto x = o.find(u"xml"); x != o.end()) {
            std::string d;
            if (!read_file(mac_path(x->second), d)) throw hr(0x80070002);
            std::u16string text;
            if (d.size() > 1 && uint8_t(d[0]) == 0xFF && uint8_t(d[1]) == 0xFE) text.assign(reinterpret_cast<const char16_t *>(d.data() + 2), d.size() / 2 - 1); else text = widen(d.starts_with("\xEF\xBB\xBF") ? d.substr(3) : d);
            t = tasks::read(text, r);
            if (!t) throw r;
            put_user(t, o);
        } else t = made(o);
        if (there && !o.count(u"f") && !agreed(u"WARNING: The task name \"" + name + u"\" already exists. Do you want to replace it (Y/N)? ")) return 0;
        if (r = save(path, t, 6); r < 0) throw r;
        if (!o.count(u"xml") && same(o[u"sc"], u"once") && next(t, now()) < 0) print(u"WARNING: Task may not run because /ST is earlier than current time.\r\n");
        print(u"SUCCESS: The scheduled task \"" + name + u"\" has successfully been created.\r\n");
        return 0;
    }
    if (!there) throw hr(0x80070002);
    if (verb == u"delete") {
        if (!o.count(u"f") && !agreed(u"WARNING: Are you sure you want to remove the task \"" + name + u"\" (Y/N)? ")) return 0;
        if (r = tasks::remove(path); r < 0) throw r;
        print(u"SUCCESS: The scheduled task \"" + name + u"\" was successfully deleted.\r\n");
    } else if (verb == u"run") {
        Instance one;
        if (get(t, u"Settings/Enabled") == u"false") throw TASK_DISABLED;
        if (r = tasks::run(path, {}, one); r < 0) throw r;
        print(u"SUCCESS: Attempted to run the scheduled task \"" + name + u"\".\r\n");
    } else if (verb == u"end") {
        if (r = stop(path, u""); r < 0 && r != NOT_RUNNING) throw r;
        print(u"SUCCESS: The scheduled task \"" + name + u"\" has been terminated successfully.\r\n");
    } else if (verb == u"change") {
        change(path, o);
        print(u"SUCCESS: The parameters of scheduled task \"" + name + u"\" have been changed.\r\n");
    } else throw Wrong{ u"Invalid argument/option - '/" + verb + u"'." };
    return 0;
}
int32_t schtasks() {
    const void *line = program<void *>("kernel32.dll", "GetCommandLineW");
    std::vector<std::u16string> w = words(line ? std::u16string(static_cast<const char16_t *>(line)) : u"");
    bool as_hresult = std::any_of(w.begin(), w.end(), [](auto &x) { return same(x, u"/hresult"); });
    HRESULT r;
    try { return act(w); }
    catch (const Wrong &e) { print(u"ERROR: " + e.text + u"\r\nType \"SCHTASKS /?\" for usage.\r\n", true); r = E_INVALIDARG; }
    catch (HRESULT e) {
        r = e;
        WCHAR t[512] = {};
        uint32_t code = uint32_t(e) >> 16 == 0x8007 ? uint32_t(e) & 0xFFFF : uint32_t(e);
        DWORD n = program<DWORD>("kernel32.dll", "FormatMessageW", DWORD(0x1200), static_cast<void *>(nullptr), DWORD(code), DWORD(0), mbi::out<WCHAR, mbi::fixed(512)>{ t }, DWORD(511), static_cast<void *>(nullptr));
        char other[48];
        snprintf(other, sizeof other, "The operation failed: 0x%08x.\r\n", uint32_t(e));
        print(u"ERROR: " + (n ? std::u16string(t) : widen(other)), true);
    }
    return as_hresult ? int32_t(r) : 1;
}
