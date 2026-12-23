// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The Task Scheduler: definitions, their XML and files, runs, times, the clock, late binding, and the 1.0 interface. The program
// starts itself as the tasks' action: `tasks.exe write FILE TEXT` and `tasks.exe sleep`.
#include "check.h"
#include <initguid.h>
#include <mstask.h>
#include <taskschd.h>

// From the documentation's page of the Task Scheduler's codes, as the headers here don't have them.
constexpr HRESULT SCHED_E_UNEXPECTEDNODE_ = (HRESULT)0x80041316, SCHED_E_MISSINGNODE_ = (HRESULT)0x80041319, SCHED_E_MALFORMEDXML_ = (HRESULT)0x8004131A, SCHED_E_TASK_DISABLED_ = (HRESULT)0x80041326;

static std::wstring self, folder;
static std::wstring content(const std::wstring &path) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, 7, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return L"";
    wchar_t t[4096] = {};
    DWORD n = 0;
    ReadFile(f, t, sizeof t - 2, &n, nullptr);
    CloseHandle(f);
    return t;
}
static std::wstring wait_file(const std::wstring &path, int seconds) { for (int i = 0; i < seconds * 10; i++) { std::wstring t = content(path); if (!t.empty()) return t; Sleep(100); } return L""; }
static std::wstring local(int offset) {
    SYSTEMTIME s; FILETIME f;
    GetLocalTime(&s); SystemTimeToFileTime(&s, &f);
    ULONGLONG t = ((ULONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime) + offset * 10000000ll;
    f.dwLowDateTime = (DWORD)t; f.dwHighDateTime = (DWORD)(t >> 32);
    FileTimeToSystemTime(&f, &s);
    wchar_t w[40];
    swprintf(w, 40, L"%04d-%02d-%02dT%02d:%02d:%02d", s.wYear, s.wMonth, s.wDay, s.wHour, s.wMinute, s.wSecond);
    return w;
}

static void times(ITaskFolder *root) {
    // The run times of each kind of trigger, against days that a calendar gives.
    struct { const wchar_t *trigger; const wchar_t *first[4]; } all[] = {
        { L"<CalendarTrigger><StartBoundary>2024-02-27T08:30:00</StartBoundary><ScheduleByDay><DaysInterval>2</DaysInterval></ScheduleByDay></CalendarTrigger>", { L"2024-02-27 08:30", L"2024-02-29 08:30", L"2024-03-02 08:30", L"2024-03-04 08:30" } },
        { L"<CalendarTrigger><StartBoundary>2024-05-01T23:00:00</StartBoundary><ScheduleByWeek><WeeksInterval>2</WeeksInterval><DaysOfWeek><Monday/><Friday/></DaysOfWeek></ScheduleByWeek></CalendarTrigger>",
            { L"2024-05-03 23:00", L"2024-05-13 23:00", L"2024-05-17 23:00", L"2024-05-27 23:00" } },
        { L"<CalendarTrigger><StartBoundary>2024-01-31T00:00:00</StartBoundary><ScheduleByMonth><DaysOfMonth><Day>15</Day><Day>Last</Day></DaysOfMonth><Months><January/><February/><April/></Months></ScheduleByMonth></CalendarTrigger>",
            { L"2024-01-31 00:00", L"2024-02-15 00:00", L"2024-02-29 00:00", L"2024-04-15 00:00" } },
        { L"<CalendarTrigger><StartBoundary>2024-06-01T12:00:00</StartBoundary><ScheduleByMonthDayOfWeek><Weeks><Week>2</Week><Week>Last</Week></Weeks><DaysOfWeek><Tuesday/></DaysOfWeek><Months><June/><December/></Months></ScheduleByMonthDayOfWeek></CalendarTrigger>",
            { L"2024-06-11 12:00", L"2024-06-25 12:00", L"2024-12-10 12:00", L"2024-12-31 12:00" } },
        { L"<TimeTrigger><Repetition><Interval>PT20M</Interval><Duration>PT1H</Duration></Repetition><StartBoundary>2024-03-01T23:50:00</StartBoundary></TimeTrigger>", { L"2024-03-01 23:50", L"2024-03-02 00:10", L"2024-03-02 00:30", nullptr } },
    };
    for (auto &a : all) {
        std::wstring xml = std::wstring(L"<?xml version=\"1.0\"?><Task version=\"1.2\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\"><Triggers>") + a.trigger + L"</Triggers><Actions><Exec><Command>x.exe</Command></Exec></Actions></Task>";
        IRegisteredTask *t = nullptr;
        if (!ok(root->RegisterTask(Bstr(L"times"), Bstr(xml.c_str()), TASK_CREATE_OR_UPDATE, Var(), Var(), TASK_LOGON_INTERACTIVE_TOKEN, Var(), &t), "RegisterTask with a trigger")) continue;
        SYSTEMTIME from = { 2024, 1, 0, 1 }, to = { 2030, 1, 0, 1 };
        LPSYSTEMTIME got = nullptr;
        DWORD n = 4;
        HRESULT r = t->GetRunTimes(&from, &to, &n, &got);
        DWORD wanted = a.first[3] ? 4 : 3;
        is(r, a.first[3] ? S_OK : S_FALSE, "GetRunTimes");
        number(n, wanted, "how many times");
        for (DWORD i = 0; i < n && i < 4 && a.first[i]; i++) { wchar_t w[40]; swprintf(w, 40, L"%04d-%02d-%02d %02d:%02d", got[i].wYear, got[i].wMonth, got[i].wDay, got[i].wHour, got[i].wMinute); text(w, a.first[i], "a run time"); }
        CoTaskMemFree(got);
        t->Release();
    }
    ok(root->DeleteTask(Bstr(L"times"), 0), "DeleteTask");
}

static void old() {
    ITaskScheduler *s = nullptr;
    if (!ok(CoCreateInstance(CLSID_CTaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_ITaskScheduler, (void **)&s), "the 1.0 scheduler")) return;
    ITask *t = nullptr;
    if (!ok(s->NewWorkItem(L"Old one", CLSID_CTask, IID_ITask, (IUnknown **)&t), "NewWorkItem")) return;
    std::wstring file = folder + L"old.txt";
    DeleteFileW(file.c_str());
    ok(t->SetApplicationName(self.c_str()), "SetApplicationName");
    ok(t->SetParameters((L"write \"" + file + L"\" old").c_str()), "SetParameters");
    ok(t->SetComment(L"a comment"), "SetComment");
    WORD index = 9, count = 0;
    ITaskTrigger *g = nullptr;
    ok(t->CreateTrigger(&index, &g), "CreateTrigger");
    TASK_TRIGGER d = {};
    d.cbTriggerSize = sizeof d;
    d.wBeginYear = 2024; d.wBeginMonth = 2; d.wBeginDay = 29; d.wStartHour = 7; d.wStartMinute = 5;
    d.TriggerType = TASK_TIME_TRIGGER_WEEKLY;
    d.Type.Weekly.WeeksInterval = 1; d.Type.Weekly.rgfDaysOfTheWeek = TASK_WEDNESDAY | TASK_SUNDAY;
    ok(g->SetTrigger(&d), "SetTrigger");
    IPersistFile *p = nullptr;
    ok(t->QueryInterface(IID_IPersistFile, (void **)&p), "IPersistFile");
    ok(p->Save(nullptr, TRUE), "Save");
    p->Release(); g->Release(); t->Release();
    IEnumWorkItems *e = nullptr;
    ok(s->Enum(&e), "Enum");
    LPWSTR *names = nullptr;
    ULONG n = 0;
    e->Next(5, &names, &n);
    number(n, 1, "one task");
    if (n) { text(names[0], L"Old one.job", "its name"); CoTaskMemFree(names[0]); CoTaskMemFree(names); }
    e->Release();
    ok(s->Activate(L"Old one.job", IID_ITask, (IUnknown **)&t), "Activate");
    ok(t->GetTriggerCount(&count), "GetTriggerCount");
    number(count, 1, "one trigger");
    ok(t->GetTrigger(0, &g), "GetTrigger");
    TASK_TRIGGER b = {};
    b.cbTriggerSize = sizeof b;
    ok(g->GetTrigger(&b), "ITaskTrigger::GetTrigger");
    check(!memcmp(&b, &d, sizeof b), "the trigger comes back as it was");
    g->Release();
    HRESULT status = 0;
    t->GetStatus(&status);
    is(status, SCHED_S_TASK_HAS_NOT_RUN, "GetStatus");
    ok(t->Run(), "Run");
    text(wait_file(file, 10).c_str(), L"old", "what it wrote");
    DWORD code = 0;
    for (int i = 0; i < 100 && (t->GetStatus(&status), status == SCHED_S_TASK_RUNNING); i++) Sleep(100);
    ok(t->GetExitCode(&code), "GetExitCode");
    number(code, 7, "the exit code");
    t->Release();
    ok(s->Delete(L"Old one"), "Delete");
    s->Release();
}

// schtasks.exe, as installers use it: what it prints and gives, and what the interfaces then have.
static DWORD tell(const std::wstring &options, std::string &said) {
    SECURITY_ATTRIBUTES a = { sizeof a, nullptr, TRUE };
    HANDLE from, to, none = CreateFileW(L"NUL", GENERIC_READ, 0, &a, OPEN_EXISTING, 0, nullptr);
    CreatePipe(&from, &to, &a, 0);
    SetHandleInformation(from, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW i = {}; i.cb = sizeof i; i.dwFlags = STARTF_USESTDHANDLES; i.hStdInput = none; i.hStdOutput = i.hStdError = to;
    PROCESS_INFORMATION p = {};
    std::wstring line = L"schtasks.exe " + options;
    if (!check(CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &i, &p), "schtasks.exe")) return ~0u;
    CloseHandle(to); CloseHandle(none);
    said.clear();
    char room[4096]; DWORD n = 0, code = 0;
    while (ReadFile(from, room, sizeof room, &n, nullptr) && n) said.append(room, n);
    WaitForSingleObject(p.hProcess, 20000); GetExitCodeProcess(p.hProcess, &code);
    CloseHandle(p.hProcess); CloseHandle(p.hThread); CloseHandle(from);
    return code;
}
static void command(ITaskService *s) {
    std::string said;
    wchar_t folder[MAX_PATH], file[MAX_PATH];
    GetTempPathW(MAX_PATH, folder); wsprintfW(file, L"%sschtasks.txt", folder); DeleteFileW(file);
    number(tell(L"/Create /TN \"Mast\\By command\" /TR \"\\\"C:\\Windows\\System32\\cmd.exe\\\" /c echo done> " + std::wstring(file) + L"\" /SC WEEKLY /D MON,FRI /MO 2 /ST 08:30 /SD 03/09/2026 /RL HIGHEST /F", said), 0, "/create");
    check(said.find("SUCCESS: The scheduled task \"Mast\\By command\" has successfully been created.") != said.npos, "what it says"); if (said.find("SUCCESS")) printf("  %s", said.c_str());
    ITaskFolder *root = nullptr; IRegisteredTask *t = nullptr;
    if (ok(s->GetFolder(Bstr(L"\\"), &root), "GetFolder") && ok(root->GetTask(Bstr(L"Mast\\By command"), &t), "the task is there")) {
        ITaskDefinition *d = nullptr; ITriggerCollection *all = nullptr; ITrigger *one = nullptr; IWeeklyTrigger *w = nullptr; IActionCollection *acts = nullptr; IAction *act = nullptr; IExecAction *run = nullptr; IPrincipal *who = nullptr;
        t->get_Definition(&d); d->get_Triggers(&all); all->get_Item(1, &one);
        if (one && ok(one->QueryInterface(IID_PPV_ARGS(&w)), "a weekly trigger")) { short days = 0, weeks = 0; BSTR at = nullptr; w->get_DaysOfWeek(&days); w->get_WeeksInterval(&weeks); w->get_StartBoundary(&at); number(days, 2 | 32, "Monday and Friday"); number(weeks, 2, "every other week"); text(at, L"2026-03-09T08:30:00", "from when"); SysFreeString(at); w->Release(); }
        d->get_Actions(&acts); acts->get_Item(1, &act);
        if (act && ok(act->QueryInterface(IID_PPV_ARGS(&run)), "a program")) { BSTR path = nullptr, rest = nullptr; run->get_Path(&path); run->get_Arguments(&rest); text(path, L"C:\\Windows\\System32\\cmd.exe", "which"); text(rest, (L"/c echo done> " + std::wstring(file)).c_str(), "its arguments"); SysFreeString(path); SysFreeString(rest); run->Release(); }
        TASK_RUNLEVEL_TYPE level = TASK_RUNLEVEL_LUA; d->get_Principal(&who); who->get_RunLevel(&level); number(level, TASK_RUNLEVEL_HIGHEST, "its rights");
        for (IUnknown *x : std::initializer_list<IUnknown *>{ who, act, acts, one, all, d }) if (x) x->Release();
        number(tell(L"/query /tn \"Mast\\By command\" /fo csv /nh", said), 0, "/query"); check(said.find("\"\\Mast\\By command\",\"") == 0 && said.find("8:30:00 AM\",\"Ready\"") != said.npos, "a row"); printf("  %s", said.c_str());
        number(tell(L"/query /fo LIST /v", said), 0, "/query of all"); check(said.find("TaskName:") != said.npos && said.find("Task To Run:") != said.npos, "a list");
        number(tell(L"/query /tn \"\\Mast\\By command\" /xml", said), 0, "/query /xml"); check(said.find("<WeeksInterval>2</WeeksInterval>") != said.npos, "its definition");
        number(tell(L"/run /tn \"Mast\\By command\"", said), 0, "/run");
        for (int i = 0; i < 100 && GetFileAttributesW(file) == INVALID_FILE_ATTRIBUTES; i++) Sleep(100);
        check(GetFileAttributesW(file) != INVALID_FILE_ATTRIBUTES, "it ran"); DeleteFileW(file);
        number(tell(L"/change /tn \"Mast\\By command\" /disable", said), 0, "/change"); VARIANT_BOOL on = VARIANT_TRUE; IRegisteredTask *now = nullptr; root->GetTask(Bstr(L"Mast\\By command"), &now); if (now) { now->get_Enabled(&on); now->Release(); } check(!on, "it is disabled");
        t->Release();
        number(tell(L"/delete /tn \"Mast\\By command\"", said), 0, "/delete without an answer"); is(root->GetTask(Bstr(L"Mast\\By command"), &t), S_OK, "it stays"); if (t) t->Release();
        number(tell(L"/delete /tn \"Mast\\By command\" /f", said), 0, "/delete /f"); is(root->GetTask(Bstr(L"Mast\\By command"), &t), HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND), "it is gone");
    }
    if (root) root->Release();
    number(tell(L"/query /tn Nothing", said), 1, "of a task that isn't there"); check(said.find("ERROR: The system cannot find the file specified.") == 0, "what it says");
    number(tell(L"/create /tn X /sc never /tr a.exe", said), 1, "a schedule that isn't one"); check(said.find("ERROR: Invalid syntax.") == 0, "what it says");
}
int wmain(int argc, wchar_t **argv) {
    if (argc > 3 && !wcscmp(argv[1], L"write")) {
        std::wstring t = argv[3];
        HANDLE f = CreateFileW(argv[2], GENERIC_WRITE, 7, nullptr, CREATE_ALWAYS, 0, nullptr);
        DWORD n;
        WriteFile(f, t.c_str(), (DWORD)t.size() * 2, &n, nullptr);
        CloseHandle(f);
        return 7;
    }
    if (argc > 1 && !wcscmp(argv[1], L"sleep")) { Sleep(30000); return 0; }
    wchar_t w[MAX_PATH];
    GetModuleFileNameW(nullptr, w, MAX_PATH);
    self = w;
    GetTempPathW(MAX_PATH, w);
    folder = w;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ITaskService *s = nullptr;
    if (!ok(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_ITaskService, (void **)&s), "CoCreateInstance")) return done("tasks");
    ITaskFolder *root = nullptr, *mine = nullptr;
    is(s->GetFolder(Bstr(L"\\"), &root), HRESULT_FROM_WIN32(ERROR_ONLY_IF_CONNECTED), "GetFolder before Connect");
    is(s->Connect(Var(L"\\\\elsewhere"), Var(), Var(), Var()), HRESULT_FROM_WIN32(ERROR_BAD_NETPATH), "another computer");
    ok(s->Connect(Var(), Var(), Var(), Var()), "Connect");
    ok(s->GetFolder(Bstr(L"\\"), &root), "GetFolder");
    if (!root) return done("tasks");
    ok(root->CreateFolder(Bstr(L"Mast\\Test"), Var(), &mine), "CreateFolder");
    Bstr b;
    ok(mine->get_Path(&b), "get_Path");
    text(b, L"\\Mast\\Test", "the folder's path");
    is(root->CreateFolder(Bstr(L"..\\x"), Var(), nullptr), HRESULT_FROM_WIN32(ERROR_INVALID_NAME), "a name that leads out");

    // A definition by its objects.
    ITaskDefinition *d = nullptr;
    ok(s->NewTask(0, &d), "NewTask");
    IRegistrationInfo *info = nullptr;
    ok(d->get_RegistrationInfo(&info), "get_RegistrationInfo");
    ok(info->put_Author(Bstr(L"Mast & <Co>")), "put_Author");
    info->Release();
    ITaskSettings *set = nullptr;
    ok(d->get_Settings(&set), "get_Settings");
    VARIANT_BOOL yes = 5;
    ok(set->get_Enabled(&yes), "get_Enabled");
    number(yes, VARIANT_TRUE, "Enabled is so by itself");
    ok(set->get_ExecutionTimeLimit(&b), "get_ExecutionTimeLimit");
    text(b, L"PT72H", "the limit by itself");
    ok(set->put_StartWhenAvailable(VARIANT_TRUE), "put_StartWhenAvailable");
    ok(set->put_MultipleInstances(TASK_INSTANCES_PARALLEL), "put_MultipleInstances");
    set->Release();
    ITriggerCollection *triggers = nullptr;
    ok(d->get_Triggers(&triggers), "get_Triggers");
    ITrigger *g = nullptr;
    ok(triggers->Create(TASK_TRIGGER_WEEKLY, &g), "Create a trigger");
    IWeeklyTrigger *week = nullptr;
    ok(g->QueryInterface(IID_IWeeklyTrigger, (void **)&week), "IWeeklyTrigger");
    ok(week->put_StartBoundary(Bstr(L"2024-01-01T10:00:00")), "put_StartBoundary");
    ok(week->put_DaysOfWeek(0x22), "put_DaysOfWeek");
    short days = 0;
    ok(week->get_DaysOfWeek(&days), "get_DaysOfWeek");
    number(days, 0x22, "the days");
    week->Release(); g->Release();
    std::wstring out = folder + L"task.txt";
    DeleteFileW(out.c_str());
    IRegisteredTask *t = nullptr;
    is(mine->RegisterTaskDefinition(Bstr(L"One"), d, TASK_CREATE, Var(), Var(), TASK_LOGON_INTERACTIVE_TOKEN, Var(), &t), SCHED_E_MISSINGNODE_, "a task without an action");
    IActionCollection *actions = nullptr;
    ok(d->get_Actions(&actions), "get_Actions");
    IAction *a = nullptr;
    ok(actions->Create(TASK_ACTION_EXEC, &a), "Create an action");
    IExecAction *x = nullptr;
    ok(a->QueryInterface(IID_IExecAction, (void **)&x), "IExecAction");
    ok(x->put_Path(Bstr(self.c_str())), "put_Path");
    ok(x->put_Arguments(Bstr((L"write \"" + out + L"\" $(Arg0)").c_str())), "put_Arguments");
    x->Release(); a->Release(); actions->Release();
    ok(mine->RegisterTaskDefinition(Bstr(L"One"), d, TASK_CREATE, Var(), Var(), TASK_LOGON_INTERACTIVE_TOKEN, Var(), &t), "RegisterTaskDefinition");
    is(mine->RegisterTaskDefinition(Bstr(L"One"), d, TASK_CREATE, Var(), Var(), TASK_LOGON_INTERACTIVE_TOKEN, Var(), nullptr), HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS), "the same task again");
    // Its file, as the schema says.
    std::wstring file = content(sizeof(void *) == 4 ? L"C:\\Windows\\Sysnative\\Tasks\\Mast\\Test\\One" : L"C:\\Windows\\System32\\Tasks\\Mast\\Test\\One");
    check(file.find(L"http://schemas.microsoft.com/windows/2004/02/mit/task") != file.npos, "the task's file");
    check(file.find(L"<Author>Mast &amp; &lt;Co&gt;</Author>") != file.npos, "the author in it");
    check(file.find(L"<URI>\\Mast\\Test\\One</URI>") != file.npos, "its URI");
    check(file.find(L"<Monday />") != file.npos && file.find(L"<Friday />") != file.npos, "the days in it");
    if (t) {
        LONG result = 0;
        t->get_LastTaskResult(&result);
        number(result, SCHED_S_TASK_HAS_NOT_RUN, "the result before a run");
        DATE next = 0;
        ok(t->get_NextRunTime(&next), "get_NextRunTime");
        SYSTEMTIME st = {};
        VariantTimeToSystemTime(next, &st);
        check((st.wDayOfWeek == 1 || st.wDayOfWeek == 5) && st.wHour == 10 && st.wYear >= 2024, "the next run is a Monday or Friday at ten");
        IRunningTask *run = nullptr;
        ok(t->Run(Var(L"hello"), &run), "Run");
        text(wait_file(out, 10).c_str(), L"hello", "what the task wrote");
        TASK_STATE state = TASK_STATE_UNKNOWN;
        for (int i = 0; i < 100 && (t->get_State(&state), state == TASK_STATE_RUNNING); i++) Sleep(100);
        number(state, TASK_STATE_READY, "the state after it");
        for (int i = 0; i < 30 && (t->get_LastTaskResult(&result), result == SCHED_S_TASK_RUNNING); i++) Sleep(100);
        number(result, 7, "the program's exit code");
        DATE last = 0, now = 0;
        t->get_LastRunTime(&last);
        SYSTEMTIME ns; GetLocalTime(&ns); SystemTimeToVariantTime(&ns, &now);
        check(last <= now + 1.0 / 1440 && now - last < 1.0 / 1440, "the last run was just now");
        if (run) run->Release();
        ok(t->put_Enabled(VARIANT_FALSE), "put_Enabled");
        is(t->Run(Var(), nullptr), SCHED_E_TASK_DISABLED_, "Run of one that is disabled");
        t->Release();
        t = nullptr;
    }
    // One that is stopped.
    std::wstring head = L"<?xml version=\"1.0\" encoding=\"UTF-16\"?>\r\n<Task version=\"1.3\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">", tail = L"<Actions Context=\"Author\"><Exec><Command>" + self + L"</Command><Arguments>";
    is(mine->RegisterTask(Bstr(L"Bad"), Bstr(L"<Task"), TASK_CREATE, Var(), Var(), TASK_LOGON_NONE, Var(), nullptr), SCHED_E_MALFORMEDXML_, "XML that isn't");
    is(mine->RegisterTask(Bstr(L"Bad"), Bstr((head + L"<Thing/>" + tail + L"</Arguments></Exec></Actions></Task>").c_str()), TASK_CREATE, Var(), Var(), TASK_LOGON_NONE, Var(), nullptr), SCHED_E_UNEXPECTEDNODE_, "an element that isn't known");
    ok(mine->RegisterTask(Bstr(L"Long"), Bstr((head + tail + L"sleep</Arguments></Exec></Actions></Task>").c_str()), TASK_CREATE, Var(), Var(), TASK_LOGON_INTERACTIVE_TOKEN, Var(), &t), "RegisterTask");
    if (t) {
        IRunningTask *run = nullptr;
        ok(t->Run(Var(), &run), "Run");
        TASK_STATE state;
        t->get_State(&state);
        number(state, TASK_STATE_RUNNING, "it runs");
        IRunningTaskCollection *all = nullptr;
        ok(s->GetRunningTasks(0, &all), "GetRunningTasks");
        LONG n = 0;
        all->get_Count(&n);
        number(n, 1, "one runs");
        all->Release();
        DWORD pid = 0;
        run->get_EnginePID(&pid);
        HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, pid);
        check(h != nullptr, "its process");
        ok(t->Stop(0), "Stop");
        number(WaitForSingleObject(h, 5000), 0, "the process ended");
        CloseHandle(h);
        Sleep(800);
        LONG result = 0;
        t->get_LastTaskResult(&result);
        number(result, SCHED_S_TASK_TERMINATED, "the result of one that was stopped");
        run->Release(); t->Release(); t = nullptr;
    }
    // The clock.
    std::wstring timed = folder + L"timed.txt";
    DeleteFileW(timed.c_str());
    ok(mine->RegisterTask(Bstr(L"Timed"), Bstr((head + L"<Triggers><TimeTrigger><StartBoundary>" + local(3) + L"</StartBoundary></TimeTrigger></Triggers>" + tail + L"write \"" + timed + L"\" ticked</Arguments></Exec></Actions></Task>").c_str()),
        TASK_CREATE, Var(), Var(), TASK_LOGON_INTERACTIVE_TOKEN, Var(), nullptr), "RegisterTask with a time");
    text(wait_file(timed, 12).c_str(), L"ticked", "it ran at its time");
    std::wstring at_once = folder + L"registered.txt";
    DeleteFileW(at_once.c_str());
    ok(mine->RegisterTask(Bstr(L"Registered"), Bstr((head + L"<Triggers><RegistrationTrigger/></Triggers>" + tail + L"write \"" + at_once + L"\" now</Arguments></Exec></Actions></Task>").c_str()), TASK_CREATE, Var(), Var(), TASK_LOGON_INTERACTIVE_TOKEN,
        Var(), nullptr), "RegisterTask with a registration trigger");
    text(wait_file(at_once, 12).c_str(), L"now", "it ran as it was registered");
    times(root);

    // As a script does it.
    IDispatch *late_service = nullptr;
    CLSID c;
    ok(CLSIDFromProgID(L"Schedule.Service", &c), "the ProgID");
    ok(CoCreateInstance(c, nullptr, CLSCTX_ALL, IID_IDispatch, (void **)&late_service), "its IDispatch");
    if (late_service) {
        Var none, r, tasks, count, item, name;
        ok(late(late_service, L"Connect", DISPATCH_METHOD, nullptr), "late Connect");
        Var path(L"\\Mast\\Test");
        ok(late(late_service, L"GetFolder", DISPATCH_METHOD, &r, &path, 1), "late GetFolder");
        Var zero(0L);
        if (r.vt == VT_DISPATCH) {
            ok(late(r.pdispVal, L"gettasks", DISPATCH_METHOD, &tasks, &zero, 1), "late GetTasks, in another case");
            ok(late(tasks.pdispVal, L"Count", DISPATCH_PROPERTYGET, &count), "late Count");
            number(count.lVal, 4, "the tasks of the folder");
            Var one(L"One");
            ok(late(tasks.pdispVal, L"Item", DISPATCH_PROPERTYGET, &item, &one, 1), "late Item by its name");
            ok(late(item.pdispVal, L"Path", DISPATCH_PROPERTYGET, &name), "late Path");
            text(name.vt == VT_BSTR ? name.bstrVal : nullptr, L"\\Mast\\Test\\One", "late path");
            Var e;
            DISPPARAMS np = {};
            ok(tasks.pdispVal->Invoke(DISPID_NEWENUM, no_iid, 0, DISPATCH_PROPERTYGET | DISPATCH_METHOD, &np, &e, nullptr, nullptr), "late _NewEnum");
            IEnumVARIANT *ev = nullptr;
            if (e.vt == VT_UNKNOWN) e.punkVal->QueryInterface(IID_IEnumVARIANT, (void **)&ev);
            ULONG got = 0;
            Var v[5];
            if (check(ev != nullptr, "IEnumVARIANT")) { ev->Next(5, v, &got); number(got, 4, "For Each"); ev->Release(); }
        }
        late_service->Release();
    }
    is(root->DeleteFolder(Bstr(L"Mast\\Test"), 0), HRESULT_FROM_WIN32(ERROR_DIR_NOT_EMPTY), "DeleteFolder with tasks");
    for (auto n : { L"One", L"Long", L"Timed", L"Registered" }) ok(mine->DeleteTask(Bstr(n), 0), "DeleteTask");
    ok(root->DeleteFolder(Bstr(L"Mast\\Test"), 0), "DeleteFolder");
    is(s->GetFolder(Bstr(L"\\Mast\\Test"), &mine), HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND), "the folder is gone");
    old();
    command(s);
    return done("tasks");
}
