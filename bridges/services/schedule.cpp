// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// taskschd.dll: the objects of the Task Scheduler 2.0. Each object of a definition is a place in its XML, see tasks.cpp. From
// Microsoft's documentation of each interface.
#include "tasks.hpp"
#include <algorithm>
#include <unistd.h>

using namespace tasks;

// Which place an object of ours is, for the properties that take one.
static std::mutex pieces_lock;
static std::map<const void *, Node> &pieces() { static auto *p = new std::map<const void *, Node>; return *p; }
static Node node_of(const void *p) { std::lock_guard g(pieces_lock); auto at = pieces().find(p); return at == pieces().end() ? nullptr : at->second; }
template <class I, class... More> class Piece : public Automation<I, More...> {
protected:
    Node at;
    explicit Piece(Node n) : at(std::move(n)) { std::lock_guard g(pieces_lock); pieces()[static_cast<I *>(this)] = at; }
    ~Piece() override { std::lock_guard g(pieces_lock); pieces().erase(static_cast<I *>(this)); }
    HRESULT text(mbi::out<WCHAR *> out, const char16_t *path, const char16_t *otherwise = u"") {
        if (!out) return E_POINTER;
        std::u16string v = get(at, path, otherwise);
        if (v.empty()) { *out = nullptr; return S_OK; }
        return give(out, v);
    }
    HRESULT put(const char16_t *path, const std::u16string &v) { set(at, path, v); return S_OK; }
    HRESULT attribute(mbi::out<WCHAR *> out, const char16_t *name) { if (!out) return E_POINTER; auto v = at->attribute(name); *out = v ? new_bstr(*v) : nullptr; return S_OK; }
    HRESULT put_attribute(const char16_t *name, const WCHAR *v) {
        if (v && *v) at->set_attribute(name, v); else std::erase_if(at->attributes, [&](auto &a) { return a.first == name; });
        return S_OK;
    }
    HRESULT flag(VARIANT_BOOL *out, const char16_t *path, bool otherwise) { if (!out) return E_POINTER; auto v = get(at, path, otherwise ? u"true" : u"false"); *out = truth(v == u"true" || v == u"1"); return S_OK; }
    template <class T> HRESULT count(T *out, const char16_t *path, int otherwise) { if (!out) return E_POINTER; *out = T(atoi(narrow(get(at, path, number(otherwise)).c_str()).c_str())); return S_OK; }
    // One of several words, by its number.
    HRESULT word(int32_t *out, const char16_t *path, std::initializer_list<const char16_t *> words, int32_t otherwise) {
        if (!out) return E_POINTER;
        *out = otherwise;
        auto v = get(at, path);
        int32_t i = 0;
        for (auto w : words) { if (v == w) *out = i; i++; }
        return S_OK;
    }
    HRESULT put_word(const char16_t *path, std::initializer_list<const char16_t *> words, int32_t i) { if (i < 0 || size_t(i) >= words.size()) return E_INVALIDARG; return put(path, words.begin()[i]); }
};
// Puts a copy of what another object is in the place of one of these.
static HRESULT take_over(const Node &to, const void *object) {
    Node from = node_of(object);
    if (!from) return E_INVALIDARG;
    if (from == to) return S_OK;
    Node c = xml_copy(from);
    to->text = c->text; to->children = c->children;
    if (!c->attributes.empty()) to->attributes = c->attributes;
    return S_OK;
}
static HRESULT take_text(const Node &to, const WCHAR *text) {
    Node n = xml_read(text_of(text));
    if (!n) return MALFORMED;
    if (n->name != to->name) return UNEXPECTED_NODE;
    to->text = n->text; to->children = n->children;
    return S_OK;
}
#define TEXT(name, path) HRESULT get_##name(mbi::out<WCHAR *> out) override { return this->text(out, path); } HRESULT put_##name(const WCHAR *v) override { return this->put(path, text_of(v)); }
#define TEXT_OR(name, path, otherwise) HRESULT get_##name(mbi::out<WCHAR *> out) override { return this->text(out, path, otherwise); } HRESULT put_##name(const WCHAR *v) override { return this->put(path, text_of(v)); }
#define FLAG(name, path, otherwise) HRESULT get_##name(VARIANT_BOOL *out) override { return this->flag(out, path, otherwise); } HRESULT put_##name(VARIANT_BOOL v) override { return this->put(path, v ? u"true" : u"false"); }
#define COUNT(type, name, path, otherwise) HRESULT get_##name(type *out) override { return this->count(out, path, otherwise); } HRESULT put_##name(type v) override { return this->put(path, number(v)); }
#define PLACE(type, name, path, Class) HRESULT get_##name(type **out) override { if (!out) return E_POINTER; *out = new Class(place(this->at, path)); return S_OK; } \
    HRESULT put_##name(type *v) override { if (!v) return E_POINTER; return take_over(place(this->at, path), v); }
#define XML_TEXT HRESULT get_XmlText(mbi::out<WCHAR *> out) override { return give(out, xml_text(this->at, false)); } HRESULT put_XmlText(const WCHAR *v) override { return take_text(this->at, v); }

class RegistrationInfo final : public Piece<IRegistrationInfo> {
public:
    explicit RegistrationInfo(Node n) : Piece(std::move(n)) {}
    TEXT(Description, u"Description") TEXT(Author, u"Author") TEXT(Version, u"Version") TEXT(Date, u"Date") TEXT(Documentation, u"Documentation") TEXT(URI, u"URI") TEXT(Source, u"Source") XML_TEXT
    HRESULT get_SecurityDescriptor(mbi::out<VARIANT> out) override { if (!out) return E_POINTER; auto v = get(at, u"SecurityDescriptor"); *out = v.empty() ? VARIANT() : of_text(v); return S_OK; }
    HRESULT put_SecurityDescriptor(VARIANT v) override { return put(u"SecurityDescriptor", missing(v) ? u"" : as_text(v)); }
};
class Repetition final : public Piece<IRepetitionPattern> {
public:
    explicit Repetition(Node n) : Piece(std::move(n)) {}
    TEXT(Interval, u"Interval") TEXT(Duration, u"Duration") FLAG(StopAtDurationEnd, u"StopAtDurationEnd", false)
};

// The kinds of triggers, TASK_TRIGGER_TYPE2.
static int32_t type_of(const Node &n) {
    static const std::map<std::u16string, int32_t> all = { { u"EventTrigger", 0 }, { u"TimeTrigger", 1 }, { u"IdleTrigger", 6 }, { u"RegistrationTrigger", 7 }, { u"BootTrigger", 8 }, { u"LogonTrigger", 9 }, { u"SessionStateChangeTrigger", 11 } };
    if (n->name == u"CalendarTrigger") return n->child(u"ScheduleByWeek") ? 3 : n->child(u"ScheduleByMonth") ? 4 : n->child(u"ScheduleByMonthDayOfWeek") ? 5 : 2;
    auto i = all.find(n->name);
    return i == all.end() ? 12 : i->second;
}
template <class I> class Trigger : public Piece<I> {
public:
    explicit Trigger(Node n) : Piece<I>(std::move(n)) {}
    HRESULT get_Type(int32_t *out) override { if (!out) return E_POINTER; *out = type_of(this->at); return S_OK; }
    HRESULT get_Id(mbi::out<WCHAR *> out) override { return this->attribute(out, u"id"); }
    HRESULT put_Id(const WCHAR *v) override { return this->put_attribute(u"id", v); }
    // One without an interval isn't written.
    HRESULT get_Repetition(IRepetitionPattern **out) override { if (!out) return E_POINTER; *out = new Repetition(place(this->at, u"Repetition")); return S_OK; }
    HRESULT put_Repetition(IRepetitionPattern *v) override { return v ? take_over(place(this->at, u"Repetition"), v) : this->put(u"Repetition", u""); }
    TEXT(ExecutionTimeLimit, u"ExecutionTimeLimit") TEXT(StartBoundary, u"StartBoundary") TEXT(EndBoundary, u"EndBoundary") FLAG(Enabled, u"Enabled", true)
};
class LogonTrigger final : public Trigger<ILogonTrigger> { public: using Trigger::Trigger; TEXT(Delay, u"Delay") TEXT(UserId, u"UserId") };
class SessionTrigger final : public Trigger<ISessionStateChangeTrigger> {
public:
    using Trigger::Trigger;
    TEXT(Delay, u"Delay") TEXT(UserId, u"UserId")
    // TASK_SESSION_STATE_CHANGE_TYPE: 1 to 4, 7 and 8
    HRESULT get_StateChange(int32_t *out) override { return word(out, u"StateChange", { u"", u"ConsoleConnect", u"ConsoleDisconnect", u"RemoteConnect", u"RemoteDisconnect", u"-", u"-", u"SessionLock", u"SessionUnlock" }, 0); }
    HRESULT put_StateChange(int32_t v) override { if (v == 0 || v == 5 || v == 6) return E_INVALIDARG; return put_word(u"StateChange", { u"", u"ConsoleConnect", u"ConsoleDisconnect", u"RemoteConnect", u"RemoteDisconnect", u"-", u"-", u"SessionLock", u"SessionUnlock" }, v); }
};
class NamedValue final : public Piece<ITaskNamedValuePair> {
public:
    explicit NamedValue(Node n) : Piece(std::move(n)) {}
    HRESULT get_Name(mbi::out<WCHAR *> out) override { return attribute(out, u"name"); }
    HRESULT put_Name(const WCHAR *v) override { return put_attribute(u"name", v); }
    HRESULT get_Value(mbi::out<WCHAR *> out) override { return give(out, at->text); }
    HRESULT put_Value(const WCHAR *v) override { at->text = text_of(v); return S_OK; }
};
// A collection whose elements are children of a place, counted from 1.
template <class I, class E, E *(*make)(const Node &)> class Children : public Piece<I> {
public:
    explicit Children(Node n) : Piece<I>(std::move(n)) {}
    HRESULT get_Count(int32_t *out) override { if (!out) return E_POINTER; *out = int32_t(this->at->children.size()); return S_OK; }
    HRESULT get_Item(int32_t i, E **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (i < 1 || size_t(i) > this->at->children.size()) return E_INVALIDARG;
        *out = make(this->at->children[size_t(i) - 1]);
        return S_OK;
    }
    HRESULT get__NewEnum(IUnknown **out) override { std::vector<Ref<E>> all; for (auto &c : this->at->children) all.push_back(Ref<E>(make(c))); return enumerate(all, out); }
    HRESULT Clear() override { this->at->children.clear(); return S_OK; }
    HRESULT erase(int64_t i) { auto &c = this->at->children; if (i < 1 || size_t(i) > c.size()) return E_INVALIDARG; c.erase(c.begin() + long(i) - 1); return S_OK; }
    Node append(const char16_t *name) { auto n = std::make_shared<Xml>(); n->name = name; this->at->children.push_back(n); return n; }
};
static ITaskNamedValuePair *make_value(const Node &n) { return new NamedValue(n); }
class NamedValues final : public Children<ITaskNamedValueCollection, ITaskNamedValuePair, make_value> {
public:
    using Children::Children;
    HRESULT Create(const WCHAR *name, const WCHAR *value, ITaskNamedValuePair **out) override { Node n = append(u"Value"); n->set_attribute(u"name", text_of(name)); n->text = text_of(value); if (out) *out = new NamedValue(n); return S_OK; }
    HRESULT Remove(int32_t i) override { return erase(i); }
};
class EventTrigger final : public Trigger<IEventTrigger> { public: using Trigger::Trigger; TEXT(Subscription, u"Subscription") TEXT(Delay, u"Delay") PLACE(ITaskNamedValueCollection, ValueQueries, u"ValueQueries", NamedValues) };
class TimeTrigger final : public Trigger<ITimeTrigger> { public: using Trigger::Trigger; TEXT(RandomDelay, u"RandomDelay") };
#define MASK(name, path, list) HRESULT get_##name(int16_t *out) override { if (!out) return E_POINTER; *out = int16_t(mask(at, path, list)); return S_OK; } HRESULT put_##name(int16_t v) override { set_mask(at, path, list, uint16_t(v)); return S_OK; }
class DailyTrigger final : public Trigger<IDailyTrigger> { public: using Trigger::Trigger; TEXT(RandomDelay, u"RandomDelay") COUNT(int16_t, DaysInterval, u"ScheduleByDay/DaysInterval", 1) };
class WeeklyTrigger final : public Trigger<IWeeklyTrigger> { public: using Trigger::Trigger; TEXT(RandomDelay, u"RandomDelay") COUNT(int16_t, WeeksInterval, u"ScheduleByWeek/WeeksInterval", 1) MASK(DaysOfWeek, u"ScheduleByWeek/DaysOfWeek", u"DaysOfWeek") };
// Numbers from 1 and the word Last, each in an element of its own.
static uint32_t numbers(const Node &list, bool &last) {
    uint32_t m = 0;
    last = false;
    for (auto &c : list->children) { auto v = xml_trimmed(c->text); if (v == u"Last") last = true; else { int n = atoi(narrow(v.c_str()).c_str()); if (n > 0 && n < 32) m |= 1u << (n - 1); } }
    return m;
}
static void put_numbers(const Node &list, const char16_t *each, uint32_t m, bool last) {
    list->children.clear();
    auto one = [&](const std::u16string &v) { auto n = std::make_shared<Xml>(); n->name = each; n->text = v; list->children.push_back(n); };
    for (int i = 0; i < 31; i++) if (m >> i & 1) one(number(i + 1));
    if (last) one(u"Last");
}
class MonthlyTrigger final : public Trigger<IMonthlyTrigger> {
    Node days() { return place(at, u"ScheduleByMonth/DaysOfMonth"); }
public:
    using Trigger::Trigger;
    TEXT(RandomDelay, u"RandomDelay") MASK(MonthsOfYear, u"ScheduleByMonth/Months", u"Months")
    HRESULT get_DaysOfMonth(int32_t *out) override { if (!out) return E_POINTER; bool l; *out = int32_t(numbers(days(), l)); return S_OK; }
    HRESULT put_DaysOfMonth(int32_t v) override { bool l; numbers(days(), l); put_numbers(days(), u"Day", uint32_t(v), l || v < 0); return S_OK; }
    HRESULT get_RunOnLastDayOfMonth(VARIANT_BOOL *out) override { if (!out) return E_POINTER; bool l; numbers(days(), l); *out = truth(l); return S_OK; }
    HRESULT put_RunOnLastDayOfMonth(VARIANT_BOOL v) override { bool l; uint32_t m = numbers(days(), l); put_numbers(days(), u"Day", m, v != 0); return S_OK; }
};
class MonthlyDOWTrigger final : public Trigger<IMonthlyDOWTrigger> {
    Node weeks() { return place(at, u"ScheduleByMonthDayOfWeek/Weeks"); }
public:
    using Trigger::Trigger;
    TEXT(RandomDelay, u"RandomDelay") MASK(MonthsOfYear, u"ScheduleByMonthDayOfWeek/Months", u"Months") MASK(DaysOfWeek, u"ScheduleByMonthDayOfWeek/DaysOfWeek", u"DaysOfWeek")
    HRESULT get_WeeksOfMonth(int16_t *out) override { if (!out) return E_POINTER; bool l; *out = int16_t(numbers(weeks(), l)); return S_OK; }
    HRESULT put_WeeksOfMonth(int16_t v) override { bool l; numbers(weeks(), l); put_numbers(weeks(), u"Week", v & 15, l || v & 16); return S_OK; }
    HRESULT get_RunOnLastWeekOfMonth(VARIANT_BOOL *out) override { if (!out) return E_POINTER; bool l; numbers(weeks(), l); *out = truth(l); return S_OK; }
    HRESULT put_RunOnLastWeekOfMonth(VARIANT_BOOL v) override { bool l; uint32_t m = numbers(weeks(), l); put_numbers(weeks(), u"Week", m, v != 0); return S_OK; }
};
class BootTrigger final : public Trigger<IBootTrigger> { public: using Trigger::Trigger; TEXT(Delay, u"Delay") };
class RegistrationTrigger final : public Trigger<IRegistrationTrigger> { public: using Trigger::Trigger; TEXT(Delay, u"Delay") };
static ITrigger *make_trigger(const Node &n) {
    switch (type_of(n)) {
    case 0: return new EventTrigger(n);
    case 1: return new TimeTrigger(n);
    case 2: return new DailyTrigger(n);
    case 3: return new WeeklyTrigger(n);
    case 4: return new MonthlyTrigger(n);
    case 5: return new MonthlyDOWTrigger(n);
    case 6: return new Trigger<IIdleTrigger>(n);
    case 7: return new RegistrationTrigger(n);
    case 8: return new BootTrigger(n);
    case 9: return new LogonTrigger(n);
    case 11: return new SessionTrigger(n);
    }
    return new Trigger<ITrigger>(n);
}
class Triggers final : public Children<ITriggerCollection, ITrigger, make_trigger> {
public:
    using Children::Children;
    HRESULT Create(int32_t type, ITrigger **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        static const char16_t *const names[] = { u"EventTrigger", u"TimeTrigger", u"CalendarTrigger", u"CalendarTrigger", u"CalendarTrigger", u"CalendarTrigger", u"IdleTrigger", u"RegistrationTrigger", u"BootTrigger", u"LogonTrigger", nullptr, u"SessionStateChangeTrigger" };
        if (type < 0 || type > 11 || !names[type]) return E_INVALIDARG;
        Node n = append(names[type]);
        if (type == 2) set(n, u"ScheduleByDay/DaysInterval", u"1");
        if (type == 3) set(n, u"ScheduleByWeek/WeeksInterval", u"1");
        if (type == 4) { set_mask(n, u"ScheduleByMonth/Months", u"Months", 0xFFF); place(n, u"ScheduleByMonth/DaysOfMonth"); }
        if (type == 5) { set_mask(n, u"ScheduleByMonthDayOfWeek/Months", u"Months", 0xFFF); place(n, u"ScheduleByMonthDayOfWeek/Weeks"); }
        *out = make_trigger(n);
        return S_OK;
    }
    HRESULT Remove(VARIANT i) override { return erase(as_number(i)); }
};

template <class I> class Action : public Piece<I> {
public:
    explicit Action(Node n) : Piece<I>(std::move(n)) {}
    HRESULT get_Id(mbi::out<WCHAR *> out) override { return this->attribute(out, u"id"); }
    HRESULT put_Id(const WCHAR *v) override { return this->put_attribute(u"id", v); }
    HRESULT get_Type(int32_t *out) override { if (!out) return E_POINTER; auto &n = this->at->name; *out = n == u"Exec" ? 0 : n == u"ComHandler" ? 5 : n == u"SendEmail" ? 6 : 7; return S_OK; }
};
class ExecAction final : public Action<IExecAction2> { public: using Action::Action; TEXT(Path, u"Command") TEXT(Arguments, u"Arguments") TEXT(WorkingDirectory, u"WorkingDirectory") FLAG(HideAppWindow, u"HideAppWindow", false) };
class ComHandlerAction final : public Action<IComHandlerAction> { public: using Action::Action; TEXT(ClassId, u"ClassId") TEXT(Data, u"Data") };
static IAction *make_action(const Node &n) { if (n->name == u"Exec") return new ExecAction(n); if (n->name == u"ComHandler") return new ComHandlerAction(n); return new Action<IAction>(n); }
class Actions final : public Children<IActionCollection, IAction, make_action> {
public:
    using Children::Children;
    XML_TEXT
    HRESULT Create(int32_t type, IAction **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        // Mail and messages are no longer supported on Windows either.
        if (type != 0 && type != 5) return type == 6 || type == 7 ? hr(0x80070032) : E_INVALIDARG;
        *out = make_action(append(type ? u"ComHandler" : u"Exec"));
        return S_OK;
    }
    HRESULT Remove(VARIANT i) override { return erase(as_number(i)); }
    HRESULT get_Context(mbi::out<WCHAR *> out) override { return attribute(out, u"Context"); }
    HRESULT put_Context(const WCHAR *v) override { return put_attribute(u"Context", v); }
};

class Principal final : public Piece<IPrincipal, IPrincipal2> {
public:
    explicit Principal(Node n) : Piece(std::move(n)) {}
    HRESULT get_Id(mbi::out<WCHAR *> out) override { return attribute(out, u"id"); }
    HRESULT put_Id(const WCHAR *v) override { return put_attribute(u"id", v); }
    TEXT(DisplayName, u"DisplayName") TEXT(UserId, u"UserId") TEXT(GroupId, u"GroupId")
#define LOGONS { u"", u"Password", u"S4U", u"InteractiveToken", u"Group", u"ServiceAccount", u"InteractiveTokenOrPassword" }
    HRESULT get_LogonType(int32_t *out) override { return word(out, u"LogonType", LOGONS, 0); }
    HRESULT put_LogonType(int32_t v) override { return put_word(u"LogonType", LOGONS, v); }
    HRESULT get_RunLevel(int32_t *out) override { return word(out, u"RunLevel", { u"LeastPrivilege", u"HighestAvailable" }, 0); }
    HRESULT put_RunLevel(int32_t v) override { return put_word(u"RunLevel", { u"LeastPrivilege", u"HighestAvailable" }, v); }
    HRESULT get_ProcessTokenSidType(int32_t *out) override { return word(out, u"ProcessTokenSidType", { u"None", u"Unrestricted", u"Default" }, 2); }
    HRESULT put_ProcessTokenSidType(int32_t v) override { return put_word(u"ProcessTokenSidType", { u"None", u"Unrestricted", u"Default" }, v); }
    HRESULT get_RequiredPrivilegeCount(int32_t *out) override { if (!out) return E_POINTER; Node n = at->child(u"RequiredPrivileges"); *out = n ? int32_t(n->children.size()) : 0; return S_OK; }
    HRESULT get_RequiredPrivilege(int32_t i, mbi::out<WCHAR *> out) override { Node n = at->child(u"RequiredPrivileges"); if (!n || i < 1 || size_t(i) > n->children.size()) return E_INVALIDARG; return give(out, n->children[size_t(i) - 1]->text); }
    HRESULT AddRequiredPrivilege(const WCHAR *name) override { auto n = std::make_shared<Xml>(); n->name = u"Privilege"; n->text = text_of(name); place(at, u"RequiredPrivileges")->children.push_back(n); return S_OK; }
};

class IdleSettings final : public Piece<IIdleSettings> {
public:
    explicit IdleSettings(Node n) : Piece(std::move(n)) {}
    TEXT_OR(IdleDuration, u"Duration", u"PT10M") TEXT_OR(WaitTimeout, u"WaitTimeout", u"PT1H") FLAG(StopOnIdleEnd, u"StopOnIdleEnd", true) FLAG(RestartOnIdle, u"RestartOnIdle", false)
};
class NetworkSettings final : public Piece<INetworkSettings> { public: explicit NetworkSettings(Node n) : Piece(std::move(n)) {} TEXT(Name, u"Name") TEXT(Id, u"Id") };
class MaintenanceSettings final : public Piece<IMaintenanceSettings> { public: explicit MaintenanceSettings(Node n) : Piece(std::move(n)) {} TEXT(Period, u"Period") TEXT(Deadline, u"Deadline") FLAG(Exclusive, u"Exclusive", false) };
class Settings final : public Piece<ITaskSettings3, ITaskSettings2> {
    Node task;
public:
    Settings(Node n, Node task) : Piece(std::move(n)), task(std::move(task)) {}
    FLAG(AllowDemandStart, u"AllowStartOnDemand", true) TEXT(RestartInterval, u"RestartOnFailure/Interval") COUNT(int32_t, RestartCount, u"RestartOnFailure/Count", 0)
#define POLICIES { u"Parallel", u"Queue", u"IgnoreNew", u"StopExisting" }
    HRESULT get_MultipleInstances(int32_t *out) override { return word(out, u"MultipleInstancesPolicy", POLICIES, 2); }
    HRESULT put_MultipleInstances(int32_t v) override { return put_word(u"MultipleInstancesPolicy", POLICIES, v); }
    FLAG(StopIfGoingOnBatteries, u"StopIfGoingOnBatteries", true) FLAG(DisallowStartIfOnBatteries, u"DisallowStartIfOnBatteries", true) FLAG(AllowHardTerminate, u"AllowHardTerminate", true)
    FLAG(StartWhenAvailable, u"StartWhenAvailable", false) XML_TEXT FLAG(RunOnlyIfNetworkAvailable, u"RunOnlyIfNetworkAvailable", false) TEXT_OR(ExecutionTimeLimit, u"ExecutionTimeLimit", u"PT72H")
    FLAG(Enabled, u"Enabled", true) TEXT(DeleteExpiredTaskAfter, u"DeleteExpiredTaskAfter") COUNT(int32_t, Priority, u"Priority", 7)
    FLAG(Hidden, u"Hidden", false) PLACE(IIdleSettings, IdleSettings, u"IdleSettings", ::IdleSettings) FLAG(RunOnlyIfIdle, u"RunOnlyIfIdle", false) FLAG(WakeToRun, u"WakeToRun", false)
    PLACE(INetworkSettings, NetworkSettings, u"NetworkSettings", ::NetworkSettings)
    FLAG(DisallowStartOnRemoteAppSession, u"DisallowStartOnRemoteAppSession", false) FLAG(UseUnifiedSchedulingEngine, u"UseUnifiedSchedulingEngine", false) FLAG(Volatile, u"Volatile", false)
    // TASK_COMPATIBILITY is the version of the definition: 1 is 1.1, 2 is 1.2 and so on.
    HRESULT get_Compatibility(int32_t *out) override { if (!out) return E_POINTER; auto v = task->attribute(u"version"); *out = v && v->size() == 3 ? (*v)[2] - '0' : 2; return S_OK; }
    HRESULT put_Compatibility(int32_t v) override { if (v < 0 || v > 6) return E_INVALIDARG; task->set_attribute(u"version", u"1." + number(std::max(v, 1))); return S_OK; }
    HRESULT get_MaintenanceSettings(IMaintenanceSettings **out) override { if (!out) return E_POINTER; Node n = at->child(u"MaintenanceSettings"); *out = n ? new ::MaintenanceSettings(n) : nullptr; return S_OK; }
    HRESULT put_MaintenanceSettings(IMaintenanceSettings *v) override { return v ? take_over(place(at, u"MaintenanceSettings"), v) : put(u"MaintenanceSettings", u""); }
    HRESULT CreateMaintenanceSettings(IMaintenanceSettings **out) override { if (!out) return E_POINTER; *out = new ::MaintenanceSettings(place(at, u"MaintenanceSettings")); return S_OK; }
};

// What was made only because somebody looked at it isn't written.
static void prune(const Node &n) {
    static const std::vector<std::u16string> optional = { u"Repetition", u"IdleSettings", u"NetworkSettings", u"MaintenanceSettings", u"ValueQueries", u"RequiredPrivileges", u"RestartOnFailure", u"Principals", u"Principal" };
    for (auto &c : n->children) prune(c);
    std::erase_if(n->children, [](const Node &c) { return c->children.empty() && c->text.empty() && std::find(optional.begin(), optional.end(), c->name) != optional.end(); });
}
class Definition final : public Piece<ITaskDefinition> {
public:
    explicit Definition(Node n) : Piece(std::move(n)) {}
    PLACE(IRegistrationInfo, RegistrationInfo, u"RegistrationInfo", ::RegistrationInfo) PLACE(ITriggerCollection, Triggers, u"Triggers", ::Triggers) PLACE(IActionCollection, Actions, u"Actions", ::Actions)
    HRESULT get_Settings(ITaskSettings **out) override { if (!out) return E_POINTER; *out = new ::Settings(place(at, u"Settings"), at); return S_OK; }
    HRESULT put_Settings(ITaskSettings *v) override { return v ? take_over(place(at, u"Settings"), v) : E_POINTER; }
    HRESULT get_Principal(IPrincipal **out) override {
        if (!out) return E_POINTER;
        Node p = place(at, u"Principals/Principal");
        *out = new ::Principal(p);
        return S_OK;
    }
    HRESULT put_Principal(IPrincipal *v) override { return v ? take_over(place(at, u"Principals/Principal"), v) : E_POINTER; }
    HRESULT get_Data(mbi::out<WCHAR *> out) override {
        Node d = at->child(u"Data");
        std::u16string t = d ? d->text : u"";
        if (d) for (auto &c : d->children) t += xml_text(c, false);
        return give(out, t);
    }
    HRESULT put_Data(const WCHAR *v) override { return put(u"Data", text_of(v)); }
    HRESULT get_XmlText(mbi::out<WCHAR *> out) override { Node c = xml_copy(at); prune(c); return give(out, xml_text(c)); }
    HRESULT put_XmlText(const WCHAR *v) override {
        Node n = xml_read(text_of(v));
        if (!n) return MALFORMED;
        if (n->name != u"Task") return UNEXPECTED_NODE;
        at->attributes = n->attributes; at->children = n->children; at->text = n->text;
        return S_OK;
    }
};

template <class C, class E> class Collection final : public Automation<C> {
    std::vector<std::pair<std::u16string, Ref<E>>> all;
public:
    explicit Collection(std::vector<std::pair<std::u16string, Ref<E>>> all) : all(std::move(all)) {}
    HRESULT get_Count(int32_t *out) override { if (!out) return E_POINTER; *out = int32_t(all.size()); return S_OK; }
    // By its number from 1, or by its name.
    HRESULT get_Item(VARIANT which, E **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        VARIANT v = plain(which);
        if (v.vt == VT_BSTR) { for (auto &e : all) if (same(e.first, text_of(v.bstrVal))) { *out = Ref<E>(e.second).give(); return S_OK; } return hr(0x80070002); }
        int64_t i = 0;
        if (to_number(v, i) < 0 || i < 1 || size_t(i) > all.size()) return E_INVALIDARG;
        *out = Ref<E>(all[size_t(i) - 1].second).give();
        return S_OK;
    }
    HRESULT get__NewEnum(IUnknown **out) override { std::vector<Ref<E>> objects; for (auto &e : all) objects.push_back(e.second); return enumerate(objects, out); }
};
static std::u16string last_name(const std::u16string &path) { return path == u"\\" ? path : path.substr(path.rfind(u'\\') + 1); }

class RunningTask final : public Automation<IRunningTask> {
    std::u16string path;
    Instance one;
    bool runs;
public:
    RunningTask(std::u16string path, Instance i) : path(std::move(path)), one(std::move(i)), runs(one.process != 0) {}
    HRESULT get_Name(mbi::out<WCHAR *> out) override { return give(out, last_name(path)); }
    HRESULT get_InstanceGuid(mbi::out<WCHAR *> out) override { return give(out, one.id); }
    HRESULT get_Path(mbi::out<WCHAR *> out) override { return give(out, path); }
    HRESULT get_State(int32_t *out) override { if (!out) return E_POINTER; *out = runs ? 4 : 3; return S_OK; }
    HRESULT get_CurrentAction(mbi::out<WCHAR *> out) override { return give(out, one.action); }
    HRESULT Stop() override { HRESULT r = stop(path, one.id); if (r >= 0) runs = false; return r; }
    HRESULT Refresh() override {
        for (auto &i : state(path).running) if (i.id == one.id) { one = i; runs = true; return S_OK; }
        runs = false;
        return NOT_RUNNING;
    }
    HRESULT get_EnginePID(DWORD *out) override { if (!out) return E_POINTER; *out = one.process; return S_OK; }
};
using RunningTasks = std::vector<std::pair<std::u16string, Ref<IRunningTask>>>;
static void running(const std::u16string &path, RunningTasks &all) { for (auto &i : state(path).running) all.push_back({ last_name(path), Ref<IRunningTask>(new RunningTask(path, i)) }); }

static std::u16string descriptor(const Node &t) { auto s = get(t, u"RegistrationInfo/SecurityDescriptor"); return s.empty() ? u"D:AI(A;;FA;;;BA)(A;;FA;;;SY)(A;;FA;;;" + user_sid() + u")" : s; }

class RegisteredTask final : public Automation<IRegisteredTask> {
    std::u16string path;
    HRESULT with(const std::function<HRESULT(const Node &)> &what) { Node t; HRESULT r = load(path, t); return r < 0 ? r : what(t); }
    static bool enabled(const Node &t) { auto v = get(t, u"Settings/Enabled", u"true"); return v == u"true" || v == u"1"; }
public:
    explicit RegisteredTask(std::u16string path) : path(std::move(path)) {}
    HRESULT get_Name(mbi::out<WCHAR *> out) override { return give(out, last_name(path)); }
    HRESULT get_Path(mbi::out<WCHAR *> out) override { return give(out, path); }
    HRESULT get_State(int32_t *out) override { if (!out) return E_POINTER; return with([&](const Node &t) { *out = !state(path).running.empty() ? 4 : enabled(t) ? 3 : 1; return S_OK; }); }
    HRESULT get_Enabled(VARIANT_BOOL *out) override { if (!out) return E_POINTER; return with([&](const Node &t) { *out = truth(enabled(t)); return S_OK; }); }
    HRESULT put_Enabled(VARIANT_BOOL v) override { return with([&](const Node &t) { set(t, u"Settings/Enabled", v ? u"true" : u"false"); return save(path, t, 4); }); }
    HRESULT Run(VARIANT parameters, IRunningTask **out) override { return RunEx(parameters, 0, 0, nullptr, out); }
    HRESULT RunEx(VARIANT parameters, int32_t flags, int32_t, const WCHAR *, IRunningTask **out) override {
        if (out) *out = nullptr;
        // TASK_RUN_IGNORE_CONSTRAINTS is 2.
        HRESULT r = with([&](const Node &t) { return !enabled(t) ? TASK_DISABLED : !(flags & 2) && get(t, u"Settings/AllowStartOnDemand", u"true") == u"false" ? NOT_ON_DEMAND : S_OK; });
        if (r < 0) return r;
        std::vector<std::u16string> arguments;
        if (!missing(parameters)) {
            std::vector<VARIANT> all;
            if (elements_of(parameters, all)) for (auto &v : all) { arguments.push_back(as_text(v)); clear(v); }
            else arguments.push_back(as_text(parameters));
        }
        Instance one;
        r = run(path, arguments, one);
        if (r >= 0 && out) *out = new RunningTask(path, one);
        return r;
    }
    HRESULT GetInstances(int32_t, IRunningTaskCollection **out) override { if (!out) return E_POINTER; RunningTasks all; running(path, all); *out = new Collection<IRunningTaskCollection, IRunningTask>(std::move(all)); return S_OK; }
    HRESULT get_LastRunTime(DATE *out) override {
        if (!out) return E_POINTER;
        uint64_t t = state(path).last_run;
        *out = t ? date(now() - int64_t((file_time() - t) / 10000000)) : DATE{ 0 };
        return S_OK;
    }
    HRESULT get_LastTaskResult(int32_t *out) override { if (!out) return E_POINTER; *out = int32_t(state(path).result); return S_OK; }
    HRESULT get_NumberOfMissedRuns(int32_t *out) override { if (!out) return E_POINTER; *out = int32_t(state(path).missed); return S_OK; }
    HRESULT get_NextRunTime(DATE *out) override { if (!out) return E_POINTER; return with([&](const Node &t) { *out = date(enabled(t) ? next(t, now()) : -1); return S_OK; }); }
    HRESULT get_Definition(ITaskDefinition **out) override { if (!out) return E_POINTER; *out = nullptr; return with([&](const Node &t) { *out = new Definition(t); return S_OK; }); }
    HRESULT get_Xml(mbi::out<WCHAR *> out) override { return with([&](const Node &t) { return give(out, xml_text(t)); }); }
    HRESULT GetSecurityDescriptor(int32_t, mbi::out<WCHAR *> out) override { return with([&](const Node &t) { return give(out, descriptor(t)); }); }
    HRESULT SetSecurityDescriptor(const WCHAR *sddl, int32_t) override { return with([&](const Node &t) { set(t, u"RegistrationInfo/SecurityDescriptor", text_of(sddl)); return save(path, t, 4); }); }
    HRESULT Stop(int32_t flags) override { if (flags) return E_INVALIDARG; HRESULT r = stop(path, u""); return r == NOT_RUNNING ? S_OK : r; }
    HRESULT GetRunTimes(const SYSTEMTIME *start, const SYSTEMTIME *end, DWORD *count, mbi::out<SYSTEMTIME *> times) override {
        if (!start || !count || !times) return E_POINTER;
        *times = nullptr;
        return with([&](const Node &t) {
            DWORD most = *count ? std::min(*count, 1440u) : 1440;
            *count = 0;
            if (!enabled(t)) return tasks::DISABLED;
            int64_t at = from_system(*start) - 1, until = end ? from_system(*end) : INT64_MAX;
            std::vector<SYSTEMTIME> all;
            while (all.size() < most && (at = next(t, at)) >= 0 && at < until) all.push_back(system_time(at));
            if (all.empty()) return NO_MORE_RUNS;
            *times = static_cast<SYSTEMTIME *>(task_memory(all.size() * sizeof(SYSTEMTIME)));
            if (!*times) return E_OUTOFMEMORY;
            memcpy(*times, all.data(), all.size() * sizeof(SYSTEMTIME));
            *count = DWORD(all.size());
            return all.size() == most ? S_OK : S_FALSE;
        });
    }
};

class Folder final : public Automation<ITaskFolder> {
    std::u16string path;
    std::u16string below(const std::u16string &n) const { return (path == u"\\" ? u"" : path) + u"\\" + n; }
    HRESULT enter(const std::u16string &at, const Node &given, int32_t flags, const VARIANT &user, int32_t logon, const VARIANT &sddl, IRegisteredTask **out) {
        if (out) *out = nullptr;
        Node t = xml_copy(given);
        prune(t);
        HRESULT r = check(t);
        if (r < 0) return r;
        std::u16string who = missing(user) ? u"" : as_text(user);
        if (same(who, user_name()) || same(who, computer_name() + u"\\" + user_name())) who = user_sid();
        Node p = place(t, u"Principals/Principal");
        if (!p->attribute(u"id")) p->set_attribute(u"id", u"Author");
        if (logon == 4 && !who.empty()) set(p, u"GroupId", who); else if (!who.empty()) set(p, u"UserId", who);
        else if (get(p, u"UserId").empty() && get(p, u"GroupId").empty()) set(p, u"UserId", user_sid());
        if (logon < 0 || logon > 6) return E_INVALIDARG;
        if (logon == 1 || logon == 2 || logon == 3 || logon == 6) set(p, u"LogonType", std::initializer_list<const char16_t *>LOGONS.begin()[logon]);
        else if (get(p, u"LogonType").empty() && get(p, u"GroupId").empty()) set(p, u"LogonType", u"InteractiveToken");
        if (Node a = t->child(u"Actions"); a && !a->attribute(u"Context")) a->set_attribute(u"Context", *p->attribute(u"id"));
        set(t, u"RegistrationInfo/URI", at);
        if (!missing(sddl) && !as_text(sddl).empty()) set(t, u"RegistrationInfo/SecurityDescriptor", as_text(sddl));
        if (flags & 8) set(t, u"Settings/Enabled", u"false");
        r = save(at, t, flags);
        if (r < 0 || flags & 1) return r;
        if (out) *out = new RegisteredTask(at);
        // A registration trigger comes now.
        if (!(flags & 0x28)) for (auto &g : place(t, u"Triggers")->children) if (g->name == u"RegistrationTrigger" && get(g, u"Enabled", u"true") != u"false") {
            int64_t delay = 0;
            read_duration(get(g, u"Delay"), delay);
            start_thread([at, delay] { for (int64_t i = 0; i < delay * 2 && !leaving; i++) usleep(500000); Instance one; if (!leaving) run(at, {}, one); });
            break;
        }
        return r;
    }
    std::u16string task_path(const WCHAR *given, HRESULT &r) {
        // One without a name gets a GUID.
        if (!given || !*given) { GUID id; arc4random_buf(&id, sizeof id); r = S_OK; return below(guid_text(id)); }
        return clean(path, given, r);
    }
public:
    explicit Folder(std::u16string path) : path(std::move(path)) {}
    HRESULT get_Name(mbi::out<WCHAR *> out) override { return give(out, last_name(path)); }
    HRESULT get_Path(mbi::out<WCHAR *> out) override { return give(out, path); }
    static HRESULT open(const std::u16string &from, const WCHAR *given, ITaskFolder **out) {
        if (!out) return E_POINTER;
        *out = nullptr;
        HRESULT r;
        std::u16string at = clean(from, text_of(given), r);
        if (r < 0) return r;
        if (!is_folder(at)) return hr(0x80070002);
        *out = new Folder(at);
        return S_OK;
    }
    HRESULT GetFolder(const WCHAR *p, ITaskFolder **out) override { return open(path, p, out); }
    HRESULT GetFolders(int32_t, ITaskFolderCollection **out) override {
        if (!out) return E_POINTER;
        HRESULT r;
        std::vector<std::pair<std::u16string, Ref<ITaskFolder>>> all;
        for (auto &e : list(path, r)) if (e.folder) all.push_back({ e.name, Ref<ITaskFolder>(new Folder(below(e.name))) });
        *out = r < 0 ? nullptr : new Collection<ITaskFolderCollection, ITaskFolder>(std::move(all));
        return r;
    }
    HRESULT CreateFolder(const WCHAR *name, VARIANT, ITaskFolder **out) override {
        if (out) *out = nullptr;
        if (!name || !*name) return E_INVALIDARG;
        HRESULT r;
        std::u16string at = clean(path, name, r);
        if (r >= 0) r = make_folder(at);
        if (r >= 0 && out) *out = new Folder(at);
        return r;
    }
    HRESULT DeleteFolder(const WCHAR *name, int32_t flags) override {
        if (flags) return E_INVALIDARG;
        HRESULT r;
        std::u16string at = clean(path, text_of(name), r);
        return r < 0 ? r : remove_folder(at);
    }
    HRESULT GetTask(const WCHAR *p, IRegisteredTask **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        HRESULT r;
        std::u16string at = clean(path, text_of(p), r);
        Node t;
        if (r >= 0) r = load(at, t);
        if (r >= 0) *out = new RegisteredTask(at);
        return r;
    }
    HRESULT GetTasks(int32_t flags, IRegisteredTaskCollection **out) override {
        if (!out) return E_POINTER;
        HRESULT r;
        std::vector<std::pair<std::u16string, Ref<IRegisteredTask>>> all;
        for (auto &e : list(path, r)) if (!e.folder) {
            Node t;
            if (load(below(e.name), t) < 0 || (!(flags & 1) && get(t, u"Settings/Hidden") == u"true")) continue;      // TASK_ENUM_HIDDEN
            all.push_back({ e.name, Ref<IRegisteredTask>(new RegisteredTask(below(e.name))) });
        }
        *out = r < 0 ? nullptr : new Collection<IRegisteredTaskCollection, IRegisteredTask>(std::move(all));
        return r;
    }
    HRESULT DeleteTask(const WCHAR *name, int32_t flags) override {
        if (flags) return E_INVALIDARG;
        HRESULT r;
        std::u16string at = clean(path, text_of(name), r);
        return r < 0 ? r : remove(at);
    }
    HRESULT RegisterTask(const WCHAR *p, const WCHAR *xml, int32_t flags, VARIANT user, VARIANT, int32_t logon, VARIANT sddl, IRegisteredTask **out) override {
        if (!xml) return E_INVALIDARG;
        HRESULT r;
        Node t = read(xml, r);
        if (r < 0) return r;
        std::u16string at = task_path(p, r);
        return r < 0 ? r : enter(at, t, flags, user, logon, sddl, out);
    }
    HRESULT RegisterTaskDefinition(const WCHAR *p, ITaskDefinition *definition, int32_t flags, VARIANT user, VARIANT, int32_t logon, VARIANT sddl, IRegisteredTask **out) override {
        Node t = definition ? node_of(definition) : nullptr;
        if (!t) return E_INVALIDARG;
        HRESULT r;
        std::u16string at = task_path(p, r);
        return r < 0 ? r : enter(at, t, flags, user, logon, sddl, out);
    }
    HRESULT GetSecurityDescriptor(int32_t, mbi::out<WCHAR *> out) override { return give(out, descriptor(blank())); }
    HRESULT SetSecurityDescriptor(const WCHAR *, int32_t) override { return E_NOTIMPL; }
};

class Service final : public Automation<ITaskService> {
    bool connected = false;
    static constexpr HRESULT NOT_CONNECTED = hr(0x800704E3);        // ERROR_ONLY_IF_CONNECTED
    static void find_running(const std::u16string &folder, RunningTasks &all, int depth = 0) {
        HRESULT r;
        if (depth < 16) for (auto &e : list(folder, r)) { std::u16string at = (folder == u"\\" ? u"" : folder) + u"\\" + e.name; if (e.folder) find_running(at, all, depth + 1); else running(at, all); }
    }
public:
    HRESULT GetFolder(const WCHAR *path, ITaskFolder **out) override { return connected ? Folder::open(u"\\", path, out) : NOT_CONNECTED; }
    HRESULT GetRunningTasks(int32_t, IRunningTaskCollection **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (!connected) return NOT_CONNECTED;
        RunningTasks all;
        find_running(u"\\", all);
        *out = new Collection<IRunningTaskCollection, IRunningTask>(std::move(all));
        return S_OK;
    }
    HRESULT NewTask(DWORD flags, ITaskDefinition **out) override { if (!out) return E_POINTER; *out = nullptr; if (flags) return E_INVALIDARG; *out = new Definition(blank()); return S_OK; }
    HRESULT Connect(VARIANT server, VARIANT, VARIANT, VARIANT) override {
        std::u16string s = missing(server) ? u"" : as_text(server);
        while (s.starts_with(u"\\")) s = s.substr(1);
        if (!s.empty() && s != u"." && !same(s, u"localhost") && !same(s, computer_name())) return hr(0x80070035);      // ERROR_BAD_NETPATH
        connected = true;
        begin();
        return S_OK;
    }
    HRESULT get_Connected(VARIANT_BOOL *out) override { if (!out) return E_POINTER; *out = truth(connected); return S_OK; }
    HRESULT get_TargetServer(mbi::out<WCHAR *> out) override { return connected ? give(out, computer_name()) : NOT_CONNECTED; }
    HRESULT get_ConnectedUser(mbi::out<WCHAR *> out) override { return connected ? give(out, user_name()) : NOT_CONNECTED; }
    HRESULT get_ConnectedDomain(mbi::out<WCHAR *> out) override { return connected ? give(out, computer_name()) : NOT_CONNECTED; }
    HRESULT get_HighestVersion(DWORD *out) override { if (!out) return E_POINTER; *out = 0x00010006; return S_OK; }
};

HRESULT schedule_class(const GUID &clsid, const GUID &iid, mbi::any out) {
    if (clsid != mbi::guid_of("0F87369F-A4E5-4CFC-BD3E-73E6154572DD")) return CLASS_E_CLASSNOTAVAILABLE;
    return answer(new Factory([](const GUID &i, mbi::any o) { return answer(new Service, i, o); }), iid, out);
}
std::vector<mbi_interface> tasks_interfaces() {
    return { mbi::interface<ITaskService>, mbi::interface<ITaskFolder>, mbi::interface<ITaskFolderCollection>, mbi::interface<IRegisteredTask>, mbi::interface<IRegisteredTaskCollection>, mbi::interface<IRunningTask>, mbi::interface<IRunningTaskCollection>,
        mbi::interface<ITaskDefinition>, mbi::interface<IRegistrationInfo>, mbi::interface<ITriggerCollection>, mbi::interface<ITrigger>, mbi::interface<IIdleTrigger>, mbi::interface<ILogonTrigger>, mbi::interface<ISessionStateChangeTrigger>,
        mbi::interface<IEventTrigger>, mbi::interface<ITimeTrigger>, mbi::interface<IDailyTrigger>, mbi::interface<IWeeklyTrigger>, mbi::interface<IMonthlyTrigger>, mbi::interface<IMonthlyDOWTrigger>, mbi::interface<IBootTrigger>,
        mbi::interface<IRegistrationTrigger>, mbi::interface<IRepetitionPattern>, mbi::interface<ITaskNamedValuePair>, mbi::interface<ITaskNamedValueCollection>, mbi::interface<IActionCollection>, mbi::interface<IAction>, mbi::interface<IExecAction>,
        mbi::interface<IExecAction2>, mbi::interface<IComHandlerAction>, mbi::interface<IPrincipal>, mbi::interface<IPrincipal2>, mbi::interface<ITaskSettings>, mbi::interface<ITaskSettings2>, mbi::interface<ITaskSettings3>, mbi::interface<IIdleSettings>,
        mbi::interface<INetworkSettings>, mbi::interface<IMaintenanceSettings>, mbi::interface<ITaskScheduler>, mbi::interface<IEnumWorkItems>, mbi::interface<IScheduledWorkItem>, mbi::interface<ITask>, mbi::interface<ITaskTrigger>,
        mbi::interface<IPersist>, mbi::interface<IPersistFile> };
}
