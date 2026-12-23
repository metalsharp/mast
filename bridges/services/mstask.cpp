// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// mstask.dll: the Task Scheduler 1.0, in a small form. Its tasks are the same files as those of 2.0, in the root folder, see
// tasks.cpp; Windows has .job files besides. From Microsoft's documentation of mstask.h.
#include "tasks.hpp"
#include <algorithm>

using namespace tasks;

static int32_t minutes(const Node &at, const char16_t *path) { int64_t s; return read_duration(get(at, path), s) ? int32_t(s / 60) : 0; }

class Trigger1 final : public Object<ITaskTrigger> {
    Node all;
    std::shared_ptr<Node> place_of;         // the trigger's element, which SetTrigger may give another kind
public:
    Trigger1(Node all, Node n) : all(std::move(all)), place_of(std::make_shared<Node>(std::move(n))) {}
    static void read(const Node &g, TASK_TRIGGER &t) {
        t = {};
        t.size = sizeof t;
        SYSTEMTIME b = system_time(std::max<int64_t>(read_time(get(g, u"StartBoundary")), 0));
        t.begin_year = b.year; t.begin_month = b.month; t.begin_day = b.day; t.hour = b.hour; t.minute = b.minute;
        if (int64_t e = read_time(get(g, u"EndBoundary")); e >= 0) { SYSTEMTIME s = system_time(e); t.end_year = s.year; t.end_month = s.month; t.end_day = s.day; t.flags |= 1; }
        t.interval = DWORD(minutes(g, u"Repetition/Interval"));
        t.duration = DWORD(minutes(g, u"Repetition/Duration"));
        if (get(g, u"Repetition/StopAtDurationEnd") == u"true") t.flags |= 2;
        if (get(g, u"Enabled") == u"false") t.flags |= 4;
        auto count = [&](const char16_t *p) { return WORD(std::max(1, atoi(narrow(get(g, p, u"1").c_str()).c_str()))); };
        if (g->name == u"IdleTrigger") t.type = 5; else if (g->name == u"BootTrigger") t.type = 6; else if (g->name == u"LogonTrigger") t.type = 7;
        else if (g->child(u"ScheduleByDay")) { t.type = 1; t.how.daily.interval = count(u"ScheduleByDay/DaysInterval"); }
        else if (g->child(u"ScheduleByWeek")) { t.type = 2; t.how.weekly = { count(u"ScheduleByWeek/WeeksInterval"), WORD(mask(g, u"ScheduleByWeek/DaysOfWeek", u"DaysOfWeek")) }; }
        else if (Node m = g->child(u"ScheduleByMonth")) {
            t.type = 3;
            t.how.monthly = { 0, WORD(mask(m, u"Months", u"Months")) };
            for (auto &d : place(m, u"DaysOfMonth")->children) if (int n = atoi(narrow(d->text.c_str()).c_str()); n > 0 && n < 32) t.how.monthly.days |= 1u << (n - 1);
        } else if (Node w = g->child(u"ScheduleByMonthDayOfWeek")) {
            t.type = 4;
            WORD week = 5;
            if (auto &c = place(w, u"Weeks")->children; !c.empty() && c[0]->text != u"Last") week = WORD(atoi(narrow(c[0]->text.c_str()).c_str()));
            t.how.day_of_week = { week, WORD(mask(w, u"DaysOfWeek", u"DaysOfWeek")), WORD(mask(w, u"Months", u"Months")) };
        }
    }
    HRESULT SetTrigger(const TASK_TRIGGER *t) override {
        if (!t || t->size != sizeof *t || t->type < 0 || t->type > 7) return E_INVALIDARG;
        if (t->begin_month < 1 || t->begin_month > 12 || t->begin_day < 1 || t->begin_day > 31 || t->hour > 23 || t->minute > 59 || (t->interval && t->duration <= t->interval)) return E_INVALIDARG;
        static const char16_t *const names[] = { u"TimeTrigger", u"CalendarTrigger", u"CalendarTrigger", u"CalendarTrigger", u"CalendarTrigger", u"IdleTrigger", u"BootTrigger", u"LogonTrigger" };
        Node g = *place_of;
        g->name = names[t->type];
        g->children.clear();
        set(g, u"StartBoundary", write_time(from_system({ t->begin_year, t->begin_month, 0, t->begin_day, t->hour, t->minute, 0, 0 })));
        if (t->flags & 1) set(g, u"EndBoundary", write_time(from_system({ t->end_year, t->end_month, 0, t->end_day, 23, 59, 59, 0 })));
        set(g, u"Enabled", t->flags & 4 ? u"false" : u"true");
        if (t->interval) { set(g, u"Repetition/Interval", write_duration(int64_t(t->interval) * 60)); set(g, u"Repetition/Duration", write_duration(int64_t(t->duration) * 60)); set(g, u"Repetition/StopAtDurationEnd", t->flags & 2 ? u"true" : u"false"); }
        auto add = [](const Node &to, const char16_t *name, const std::u16string &v) { auto n = std::make_shared<Xml>(); n->name = name; n->text = v; to->children.push_back(n); };
        switch (t->type) {
        case 1: set(g, u"ScheduleByDay/DaysInterval", number(std::max<int>(t->how.daily.interval, 1))); break;
        case 2: set(g, u"ScheduleByWeek/WeeksInterval", number(std::max<int>(t->how.weekly.interval, 1))); set_mask(g, u"ScheduleByWeek/DaysOfWeek", u"DaysOfWeek", t->how.weekly.days); break;
        case 3: {
            Node d = place(g, u"ScheduleByMonth/DaysOfMonth");
            for (int i = 0; i < 31; i++) if (t->how.monthly.days >> i & 1) add(d, u"Day", number(i + 1));
            set_mask(g, u"ScheduleByMonth/Months", u"Months", t->how.monthly.months);
            break;
        }
        case 4:
            add(place(g, u"ScheduleByMonthDayOfWeek/Weeks"), u"Week", t->how.day_of_week.week == 5 ? u"Last" : number(t->how.day_of_week.week));
            set_mask(g, u"ScheduleByMonthDayOfWeek/DaysOfWeek", u"DaysOfWeek", t->how.day_of_week.days);
            set_mask(g, u"ScheduleByMonthDayOfWeek/Months", u"Months", t->how.day_of_week.months);
            break;
        }
        return S_OK;
    }
    HRESULT GetTrigger(TASK_TRIGGER *t) override { if (!t) return E_POINTER; read(*place_of, *t); return S_OK; }
    static std::u16string words(const Node &g) {
        TASK_TRIGGER t;
        read(g, t);
        static const char16_t *const when[] = { u"", u"every day", u"every week", u"every month", u"every month", u"When the computer is idle", u"When the system starts", u"When a user logs on" };
        if (t.type > 4) return when[t.type];
        char at[80];
        snprintf(at, sizeof at, "At %d:%02d %s ", t.hour % 12 ? t.hour % 12 : 12, t.minute, t.hour < 12 ? "AM" : "PM");
        char date[80];
        snprintf(date, sizeof date, "%s%d/%d/%d", t.type ? ", starting " : "on ", t.begin_month, t.begin_day, t.begin_year);
        return widen(at) + when[t.type] + widen(date);
    }
    HRESULT GetTriggerString(mbi::out<WCHAR *> out) override { return give_task(out, words(*place_of)); }
};

class Task1 final : public Object<ITask, IPersistFile> {
    std::u16string path;
    Node t;
    Node exec() { return place(t, u"Actions/Exec"); }
    Node triggers() { return place(t, u"Triggers"); }
    HRESULT say_text(mbi::out<WCHAR *> out, const Node &at, const char16_t *p) { return give_task(out, get(at, p)); }
    HRESULT put(const Node &at, const char16_t *p, const WCHAR *v) { if (!v) return E_INVALIDARG; set(at, p, v); return S_OK; }
public:
    Task1(std::u16string path, Node t) : path(std::move(path)), t(std::move(t)) {}
    const std::u16string &name() const { return path; }
    const Node &definition() const { return t; }
    HRESULT CreateTrigger(WORD *index, ITaskTrigger **out) override {
        if (!index || !out) return E_POINTER;
        Node all = triggers(), g = std::make_shared<Xml>();
        g->name = u"TimeTrigger";
        set(g, u"StartBoundary", write_time(now()));
        all->children.push_back(g);
        *index = WORD(all->children.size() - 1);
        *out = new Trigger1(all, g);
        return S_OK;
    }
    HRESULT DeleteTrigger(WORD i) override { auto &c = triggers()->children; if (i >= c.size()) return hr(0x80041309); c.erase(c.begin() + i); return S_OK; }
    HRESULT GetTriggerCount(WORD *n) override { if (!n) return E_POINTER; *n = WORD(triggers()->children.size()); return S_OK; }
    HRESULT GetTrigger(WORD i, ITaskTrigger **out) override { if (!out) return E_POINTER; *out = nullptr; auto &c = triggers()->children; if (i >= c.size()) return hr(0x80041309); *out = new Trigger1(triggers(), c[i]); return S_OK; }
    HRESULT GetTriggerString(WORD i, mbi::out<WCHAR *> out) override { auto &c = triggers()->children; return i >= c.size() ? hr(0x80041309) : give_task(out, Trigger1::words(c[i])); }
    HRESULT GetRunTimes(const SYSTEMTIME *begin, const SYSTEMTIME *end, WORD *count, mbi::out<SYSTEMTIME *> times) override {
        if (!begin || !count || !times) return E_POINTER;
        *times = nullptr;
        WORD most = std::min<WORD>(*count, 1440);
        *count = 0;
        int64_t at = from_system(*begin) - 1, until = end ? from_system(*end) : INT64_MAX;
        std::vector<SYSTEMTIME> all;
        while (all.size() < most && (at = next(t, at)) >= 0 && at < until) all.push_back(system_time(at));
        if (all.empty()) return triggers()->children.empty() ? NO_TRIGGERS : NO_MORE_RUNS;
        *times = static_cast<SYSTEMTIME *>(task_memory(all.size() * sizeof(SYSTEMTIME)));
        if (!*times) return E_OUTOFMEMORY;
        memcpy(*times, all.data(), all.size() * sizeof(SYSTEMTIME));
        *count = WORD(all.size());
        return all.size() == most ? S_OK : S_FALSE;
    }
    HRESULT GetNextRunTime(SYSTEMTIME *out) override {
        if (!out) return E_POINTER;
        *out = {};
        if (get(t, u"Settings/Enabled") == u"false") return tasks::DISABLED;
        int64_t at = next(t, now());
        if (at < 0) return triggers()->children.empty() ? NO_TRIGGERS : NO_MORE_RUNS;
        *out = system_time(at);
        return S_OK;
    }
    HRESULT SetIdleWait(WORD idle, WORD deadline) override { set(t, u"Settings/IdleSettings/Duration", write_duration(idle * 60)); set(t, u"Settings/IdleSettings/WaitTimeout", write_duration(deadline * 60)); return S_OK; }
    HRESULT GetIdleWait(WORD *idle, WORD *deadline) override {
        if (!idle || !deadline) return E_POINTER;
        *idle = WORD(minutes(t, u"Settings/IdleSettings/Duration"));
        *deadline = WORD(minutes(t, u"Settings/IdleSettings/WaitTimeout"));
        return S_OK;
    }
    HRESULT Run() override { Instance i; return run(path, {}, i); }
    HRESULT Terminate() override { return stop(path, u""); }
    HRESULT EditWorkItem(HANDLE, DWORD) override { return E_NOTIMPL; }
    HRESULT GetMostRecentRunTime(SYSTEMTIME *out) override {
        if (!out) return E_POINTER;
        *out = {};
        uint64_t last = state(path).last_run;
        if (!last) return HAS_NOT_RUN;
        *out = system_time(now() - int64_t((file_time() - last) / 10000000));
        return S_OK;
    }
    HRESULT GetStatus(HRESULT *out) override {
        if (!out) return E_POINTER;
        State s = state(path);
        *out = !s.running.empty() ? tasks::RUNNING : get(t, u"Settings/Enabled") == u"false" ? tasks::DISABLED : triggers()->children.empty() ? NOT_SCHEDULED : !s.last_run ? HAS_NOT_RUN : next(t, now()) < 0 ? NO_MORE_RUNS : tasks::READY;
        return S_OK;
    }
    HRESULT GetExitCode(DWORD *out) override {
        if (!out) return E_POINTER;
        State s = state(path);
        *out = s.last_run && s.result != uint32_t(tasks::RUNNING) ? s.result : 0;
        return s.last_run ? S_OK : HAS_NOT_RUN;
    }
    HRESULT SetComment(const WCHAR *v) override { return put(t, u"RegistrationInfo/Description", v); }
    HRESULT GetComment(mbi::out<WCHAR *> out) override { return say_text(out, t, u"RegistrationInfo/Description"); }
    HRESULT SetCreator(const WCHAR *v) override { return put(t, u"RegistrationInfo/Author", v); }
    HRESULT GetCreator(mbi::out<WCHAR *> out) override { return say_text(out, t, u"RegistrationInfo/Author"); }
    HRESULT SetWorkItemData(WORD size, const BYTE *data) override {
        if (size && !data) return E_INVALIDARG;
        std::u16string hex;
        for (WORD i = 0; i < size; i++) { hex += u"0123456789ABCDEF"[data[i] >> 4]; hex += u"0123456789ABCDEF"[data[i] & 15]; }
        set(t, u"Data", hex);
        return S_OK;
    }
    HRESULT GetWorkItemData(WORD *size, mbi::out<BYTE *> data) override {
        if (!size || !data) return E_POINTER;
        std::string hex = narrow(get(t, u"Data").c_str());
        *size = WORD(hex.size() / 2);
        *data = nullptr;
        if (!*size) return S_OK;
        *data = static_cast<BYTE *>(task_memory(*size));
        if (!*data) return E_OUTOFMEMORY;
        for (WORD i = 0; i < *size; i++) (*data)[i] = BYTE(strtoul(hex.substr(i * 2u, 2).c_str(), nullptr, 16));
        return S_OK;
    }
    HRESULT SetErrorRetryCount(WORD) override { return E_NOTIMPL; }         // as the documentation has it
    HRESULT GetErrorRetryCount(WORD *) override { return E_NOTIMPL; }
    HRESULT SetErrorRetryInterval(WORD) override { return E_NOTIMPL; }
    HRESULT GetErrorRetryInterval(WORD *) override { return E_NOTIMPL; }
    // The flags that a definition has a word for: disabled, only if idle, stop when that ends, batteries, hidden.
    struct Flag { DWORD bit; const char16_t *path; bool otherwise; };
    static constexpr Flag flags_[] = { { 0x10, u"Settings/RunOnlyIfIdle", false }, { 0x20, u"Settings/IdleSettings/StopOnIdleEnd", true }, { 0x40, u"Settings/DisallowStartIfOnBatteries", true }, { 0x80, u"Settings/StopIfGoingOnBatteries", true },
        { 0x200, u"Settings/Hidden", false }, { 0x400, u"Settings/RunOnlyIfNetworkAvailable", false }, { 0x800, u"Settings/IdleSettings/RestartOnIdle", false }, { 0x1000, u"Settings/WakeToRun", false } };
    HRESULT SetFlags(DWORD v) override { set(t, u"Settings/Enabled", v & 4 ? u"false" : u"true"); for (auto &f : flags_) set(t, f.path, v & f.bit ? u"true" : u"false"); return S_OK; }
    HRESULT GetFlags(DWORD *v) override { if (!v) return E_POINTER; *v = get(t, u"Settings/Enabled") == u"false" ? 4 : 0; for (auto &f : flags_) if (get(t, f.path, u"false") == u"true") *v |= f.bit; return S_OK; }
    HRESULT SetAccountInformation(const WCHAR *name, const WCHAR *) override { if (!name) return E_INVALIDARG; set(t, u"Principals/Principal/UserId", *name ? name : u"S-1-5-18"); return S_OK; }
    HRESULT GetAccountInformation(mbi::out<WCHAR *> out) override {
        std::u16string who = get(t, u"Principals/Principal/UserId");
        if (who.empty()) return hr(0x8004130F);
        return give_task(out, who == u"S-1-5-18" ? u"" : who == user_sid() ? user_name() : who);
    }
    HRESULT SetApplicationName(const WCHAR *v) override { return put(exec(), u"Command", v); }
    HRESULT GetApplicationName(mbi::out<WCHAR *> out) override { return say_text(out, exec(), u"Command"); }
    HRESULT SetParameters(const WCHAR *v) override { return put(exec(), u"Arguments", v); }
    HRESULT GetParameters(mbi::out<WCHAR *> out) override { return say_text(out, exec(), u"Arguments"); }
    HRESULT SetWorkingDirectory(const WCHAR *v) override { return put(exec(), u"WorkingDirectory", v); }
    HRESULT GetWorkingDirectory(mbi::out<WCHAR *> out) override { return say_text(out, exec(), u"WorkingDirectory"); }
    // REALTIME, HIGH, NORMAL and IDLE_PRIORITY_CLASS are priorities 0, 1, 5 and 9.
    HRESULT SetPriority(DWORD c) override { if (c != 0x20 && c != 0x40 && c != 0x80 && c != 0x100) return E_INVALIDARG; set(t, u"Settings/Priority", c == 0x100 ? u"0" : c == 0x80 ? u"1" : c == 0x20 ? u"5" : u"9"); return S_OK; }
    HRESULT GetPriority(DWORD *c) override { if (!c) return E_POINTER; int p = atoi(narrow(get(t, u"Settings/Priority", u"5").c_str()).c_str()); *c = p < 1 ? 0x100 : p < 4 ? 0x80 : p < 9 ? 0x20 : 0x40; return S_OK; }
    HRESULT SetTaskFlags(DWORD) override { return S_OK; }
    HRESULT GetTaskFlags(DWORD *v) override { if (!v) return E_POINTER; *v = 0; return S_OK; }
    HRESULT SetMaxRunTime(DWORD ms) override { set(t, u"Settings/ExecutionTimeLimit", ms == ~0u ? u"PT0S" : write_duration(ms / 1000)); return S_OK; }
    HRESULT GetMaxRunTime(DWORD *ms) override { if (!ms) return E_POINTER; int64_t s = 0; read_duration(get(t, u"Settings/ExecutionTimeLimit", u"PT72H"), s); *ms = s ? DWORD(s * 1000) : ~0u; return S_OK; }
    // IPersistFile, whose Save makes the task one of the container's.
    HRESULT GetClassID(GUID *out) override { if (!out) return E_POINTER; *out = mbi::guid_of("148BD520-A2AB-11CE-B11F-00AA00530503"); return S_OK; }
    HRESULT IsDirty() override { return S_FALSE; }
    HRESULT Load(const WCHAR *, DWORD) override { return E_NOTIMPL; }
    HRESULT Save(const WCHAR *file, BOOL) override {
        if (file && *file) return E_NOTIMPL;
        Node p = place(t, u"Principals/Principal");
        if (!p->attribute(u"id")) p->set_attribute(u"id", u"Author");
        if (get(p, u"UserId").empty()) set(p, u"UserId", user_sid());
        if (get(p, u"LogonType").empty()) set(p, u"LogonType", u"InteractiveToken");
        set(t, u"RegistrationInfo/URI", path);
        HRESULT r = save(path, t, 6);
        if (r >= 0) begin();
        return r;
    }
    HRESULT SaveCompleted(const WCHAR *) override { return S_OK; }
    HRESULT GetCurFile(mbi::out<WCHAR *> out) override { return give_task(out, u"C:\\Windows\\Tasks" + path + u".job"); }
};

// The names of the tasks, as an array of the program's own addresses.
class Names final : public Object<IEnumWorkItems> {
    std::vector<std::u16string> all;
    size_t next = 0;
public:
    explicit Names(std::vector<std::u16string> all, size_t next = 0) : all(std::move(all)), next(next) {}
    HRESULT Next(ULONG count, mbi::out<BYTE *> names, ULONG *got) override {
        if (!names || !count) return E_INVALIDARG;
        *names = nullptr;
        ULONG n = ULONG(std::min<size_t>(count, all.size() - next));
        if (got) *got = n;
        if (!n) return S_FALSE;
        size_t word = host->narrow ? 4 : 8;
        BYTE *a = static_cast<BYTE *>(task_memory(n * word));
        if (!a) return E_OUTOFMEMORY;
        for (ULONG i = 0; i < n; i++) { uint64_t t = uint64_t(task_text(all[next++])); memcpy(a + i * word, &t, word); }
        *names = a;
        return n == count ? S_OK : S_FALSE;
    }
    HRESULT Skip(ULONG count) override { size_t n = std::min<size_t>(count, all.size() - next); next += n; return n == count ? S_OK : S_FALSE; }
    HRESULT Reset() override { next = 0; return S_OK; }
    HRESULT Clone(IEnumWorkItems **out) override { if (!out) return E_POINTER; *out = new Names(all, next); return S_OK; }
};

class Scheduler1 final : public Object<ITaskScheduler> {
    static std::u16string path_of(const WCHAR *name, HRESULT &r) {
        std::u16string n = text_of(name);
        if (n.empty() || n.find_first_of(u"\\/") != n.npos) { r = E_INVALIDARG; return {}; }
        if (n.size() > 4 && same(n.substr(n.size() - 4), u".job")) n.resize(n.size() - 4);
        return clean(u"\\", n, r);
    }
public:
    HRESULT SetTargetComputer(const WCHAR *name) override {
        std::u16string s = text_of(name);
        while (s.starts_with(u"\\")) s = s.substr(1);
        return s.empty() || same(s, computer_name()) ? S_OK : hr(0x80070035);
    }
    HRESULT GetTargetComputer(mbi::out<WCHAR *> out) override { return give_task(out, u"\\\\" + computer_name()); }
    HRESULT Enum(IEnumWorkItems **out) override {
        if (!out) return E_POINTER;
        HRESULT r;
        std::vector<std::u16string> all;
        for (auto &e : list(u"\\", r)) if (!e.folder) all.push_back(e.name + u".job");
        *out = new Names(std::move(all));
        return S_OK;
    }
    HRESULT Activate(const WCHAR *name, const GUID &iid, mbi::any out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        HRESULT r;
        std::u16string p = path_of(name, r);
        Node t;
        if (r >= 0) r = load(p, t);
        return r < 0 ? r : answer(new Task1(p, t), iid, out);
    }
    HRESULT Delete(const WCHAR *name) override { HRESULT r; std::u16string p = path_of(name, r); return r < 0 ? r : remove(p); }
    HRESULT NewWorkItem(const WCHAR *name, const GUID &clsid, const GUID &iid, mbi::any out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (clsid != mbi::guid_of("148BD520-A2AB-11CE-B11F-00AA00530503")) return CLASS_E_CLASSNOTAVAILABLE;
        HRESULT r;
        std::u16string p = path_of(name, r);
        Node t;
        if (r < 0) return r;
        if (load(p, t) != hr(0x80070002)) return hr(0x80070050);        // ERROR_FILE_EXISTS
        t = blank();
        t->set_attribute(u"version", u"1.1");
        return answer(new Task1(p, t), iid, out);
    }
    HRESULT AddWorkItem(const WCHAR *, IScheduledWorkItem *) override { return E_NOTIMPL; }
    HRESULT IsOfType(const WCHAR *name, const GUID &iid) override { HRESULT r; std::u16string p = path_of(name, r); Node t; if (r >= 0) r = load(p, t); return r < 0 ? r : iid == mbi::iid<ITask> || iid == mbi::iid<IScheduledWorkItem> ? S_OK : S_FALSE; }
};

HRESULT mstask_class(const GUID &clsid, const GUID &iid, mbi::any out) {
    if (clsid != mbi::guid_of("148BD52A-A2AB-11CE-B11F-00AA00530503")) return CLASS_E_CLASSNOTAVAILABLE;
    return answer(new Factory([](const GUID &i, mbi::any o) { begin(); return answer(new Scheduler1, i, o); }), iid, out);
}
