// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The Task Scheduler's interfaces, from Microsoft's documentation of taskschd.h (2.0) and mstask.h (1.0).
#pragma once
#include "automation.hpp"
#include "xml.hpp"

struct SYSTEMTIME { WORD year, month, day_of_week, day, hour, minute, second, ms; };
#define COLLECTION_MEMBERS(index, item) virtual HRESULT get_Count(int32_t *out) = 0; virtual HRESULT get_Item(index which, item **out) = 0; virtual HRESULT get__NewEnum(IUnknown **out) = 0;

MBI_FORWARD(ITaskService) MBI_FORWARD(ITaskFolder) MBI_FORWARD(ITaskFolderCollection) MBI_FORWARD(IRegisteredTask) MBI_FORWARD(IRegisteredTaskCollection) MBI_FORWARD(IRunningTask) MBI_FORWARD(IRunningTaskCollection)
MBI_FORWARD(ITaskDefinition) MBI_FORWARD(IRegistrationInfo) MBI_FORWARD(ITriggerCollection) MBI_FORWARD(ITrigger) MBI_FORWARD(IIdleTrigger) MBI_FORWARD(ILogonTrigger) MBI_FORWARD(ISessionStateChangeTrigger) MBI_FORWARD(IEventTrigger)
MBI_FORWARD(ITimeTrigger) MBI_FORWARD(IDailyTrigger) MBI_FORWARD(IWeeklyTrigger) MBI_FORWARD(IMonthlyTrigger) MBI_FORWARD(IMonthlyDOWTrigger) MBI_FORWARD(IBootTrigger) MBI_FORWARD(IRegistrationTrigger)
MBI_FORWARD(IRepetitionPattern) MBI_FORWARD(ITaskNamedValuePair) MBI_FORWARD(ITaskNamedValueCollection) MBI_FORWARD(IActionCollection) MBI_FORWARD(IAction) MBI_FORWARD(IExecAction) MBI_FORWARD(IExecAction2) MBI_FORWARD(IComHandlerAction)
MBI_FORWARD(IPrincipal) MBI_FORWARD(IPrincipal2) MBI_FORWARD(ITaskSettings) MBI_FORWARD(ITaskSettings2) MBI_FORWARD(ITaskSettings3) MBI_FORWARD(IIdleSettings) MBI_FORWARD(INetworkSettings) MBI_FORWARD(IMaintenanceSettings)

struct ITaskService : IDispatch {
    virtual HRESULT GetFolder(const WCHAR *path, ITaskFolder **out) = 0;
    virtual HRESULT GetRunningTasks(int32_t flags, IRunningTaskCollection **out) = 0;
    virtual HRESULT NewTask(DWORD flags, ITaskDefinition **out) = 0;
    virtual HRESULT Connect(VARIANT server, VARIANT user, VARIANT domain, VARIANT password) = 0;
    virtual HRESULT get_Connected(VARIANT_BOOL *out) = 0;
    virtual HRESULT get_TargetServer(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT get_ConnectedUser(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT get_ConnectedDomain(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT get_HighestVersion(DWORD *out) = 0;
};
DUAL(ITaskService, IDispatch, "2FABA4C7-4DA9-4013-9697-20CC3FD40F85", GetFolder, GetRunningTasks, NewTask, Connect, get_Connected, get_TargetServer, get_ConnectedUser, get_ConnectedDomain, get_HighestVersion)
template <> inline constexpr const char *value_member<ITaskService> = "TargetServer";
struct ITaskFolder : IDispatch {
    virtual HRESULT get_Name(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT get_Path(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT GetFolder(const WCHAR *path, ITaskFolder **out) = 0;
    virtual HRESULT GetFolders(int32_t flags, ITaskFolderCollection **out) = 0;
    virtual HRESULT CreateFolder(const WCHAR *name, VARIANT sddl, ITaskFolder **out) = 0;
    virtual HRESULT DeleteFolder(const WCHAR *name, int32_t flags) = 0;
    virtual HRESULT GetTask(const WCHAR *path, IRegisteredTask **out) = 0;
    virtual HRESULT GetTasks(int32_t flags, IRegisteredTaskCollection **out) = 0;
    virtual HRESULT DeleteTask(const WCHAR *name, int32_t flags) = 0;
    virtual HRESULT RegisterTask(const WCHAR *path, const WCHAR *xml, int32_t flags, VARIANT user, VARIANT password, int32_t logon, VARIANT sddl, IRegisteredTask **out) = 0;
    virtual HRESULT RegisterTaskDefinition(const WCHAR *path, ITaskDefinition *definition, int32_t flags, VARIANT user, VARIANT password, int32_t logon, VARIANT sddl, IRegisteredTask **out) = 0;
    virtual HRESULT GetSecurityDescriptor(int32_t what, mbi::out<WCHAR *> out) = 0;
    virtual HRESULT SetSecurityDescriptor(const WCHAR *sddl, int32_t flags) = 0;
};
DUAL(ITaskFolder, IDispatch, "8CFAC062-A080-4C15-9A88-AA7C2AF80DFC", get_Name, get_Path, GetFolder, GetFolders, CreateFolder, DeleteFolder, GetTask, GetTasks, DeleteTask, RegisterTask, RegisterTaskDefinition, GetSecurityDescriptor,
    SetSecurityDescriptor)
template <> inline constexpr const char *value_member<ITaskFolder> = "Path";
struct ITaskFolderCollection : IDispatch { COLLECTION_MEMBERS(VARIANT, ITaskFolder) };
DUAL(ITaskFolderCollection, IDispatch, "79184A66-8664-423F-97F1-637356A5D812", get_Count, get_Item, get__NewEnum)
struct IRegisteredTask : IDispatch {
    virtual HRESULT get_Name(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT get_Path(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT get_State(int32_t *out) = 0;
    BOOL_PROPERTY(Enabled)
    virtual HRESULT Run(VARIANT parameters, IRunningTask **out) = 0;
    virtual HRESULT RunEx(VARIANT parameters, int32_t flags, int32_t session, const WCHAR *user, IRunningTask **out) = 0;
    virtual HRESULT GetInstances(int32_t flags, IRunningTaskCollection **out) = 0;
    virtual HRESULT get_LastRunTime(DATE *out) = 0;
    virtual HRESULT get_LastTaskResult(int32_t *out) = 0;
    virtual HRESULT get_NumberOfMissedRuns(int32_t *out) = 0;
    virtual HRESULT get_NextRunTime(DATE *out) = 0;
    virtual HRESULT get_Definition(ITaskDefinition **out) = 0;
    virtual HRESULT get_Xml(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT GetSecurityDescriptor(int32_t what, mbi::out<WCHAR *> out) = 0;
    virtual HRESULT SetSecurityDescriptor(const WCHAR *sddl, int32_t flags) = 0;
    virtual HRESULT Stop(int32_t flags) = 0;
    virtual HRESULT GetRunTimes(const SYSTEMTIME *start, const SYSTEMTIME *end, DWORD *count, mbi::out<SYSTEMTIME *> times) = 0;
};
MBI_INTERFACE(IRegisteredTask, IDispatch, "9C86F320-DEE3-4DD1-B972-A303F26B061E", get_Name, get_Path, get_State, RW(Enabled), Run, RunEx, GetInstances, get_LastRunTime, get_LastTaskResult, get_NumberOfMissedRuns, get_NextRunTime, get_Definition, get_Xml,
    GetSecurityDescriptor, SetSecurityDescriptor, Stop, GetRunTimes)
// GetRunTimes isn't for scripts.
template <> struct automation<IRegisteredTask> { using self = IRegisteredTask; static std::vector<Member> own() { return { DUAL_EACH(get_Name, get_Path, get_State, RW(Enabled), Run, RunEx, GetInstances, get_LastRunTime, get_LastTaskResult,
    get_NumberOfMissedRuns, get_NextRunTime, get_Definition, get_Xml, GetSecurityDescriptor, SetSecurityDescriptor, Stop) }; } };
template <> inline constexpr const char *value_member<IRegisteredTask> = "Path";
struct IRegisteredTaskCollection : IDispatch { COLLECTION_MEMBERS(VARIANT, IRegisteredTask) };
DUAL(IRegisteredTaskCollection, IDispatch, "86627EB4-42A7-41E4-A4D9-AC33A72F2D52", get_Count, get_Item, get__NewEnum)
struct IRunningTask : IDispatch {
    virtual HRESULT get_Name(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT get_InstanceGuid(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT get_Path(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT get_State(int32_t *out) = 0;
    virtual HRESULT get_CurrentAction(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT Stop() = 0;
    virtual HRESULT Refresh() = 0;
    virtual HRESULT get_EnginePID(DWORD *out) = 0;
};
DUAL(IRunningTask, IDispatch, "653758FB-7B9A-4F1E-A471-BEEB8E9B834E", get_Name, get_InstanceGuid, get_Path, get_State, get_CurrentAction, Stop, Refresh, get_EnginePID)
template <> inline constexpr const char *value_member<IRunningTask> = "InstanceGuid";
struct IRunningTaskCollection : IDispatch { COLLECTION_MEMBERS(VARIANT, IRunningTask) };
DUAL(IRunningTaskCollection, IDispatch, "6A67614B-6828-4FEC-AA54-6D52E8F1F2DB", get_Count, get_Item, get__NewEnum)

struct IRegistrationInfo : IDispatch {
    TEXT_PROPERTY(Description) TEXT_PROPERTY(Author) TEXT_PROPERTY(Version) TEXT_PROPERTY(Date) TEXT_PROPERTY(Documentation) TEXT_PROPERTY(XmlText) TEXT_PROPERTY(URI)
    PROPERTY(mbi::out<VARIANT>, VARIANT, SecurityDescriptor)
    TEXT_PROPERTY(Source)
};
DUAL(IRegistrationInfo, IDispatch, "416D8B73-CB41-4EA1-805C-9BE9A5AC4A74", RW(Description), RW(Author), RW(Version), RW(Date), RW(Documentation), RW(XmlText), RW(URI), RW(SecurityDescriptor), RW(Source))
struct IRepetitionPattern : IDispatch { TEXT_PROPERTY(Interval) TEXT_PROPERTY(Duration) BOOL_PROPERTY(StopAtDurationEnd) };
DUAL(IRepetitionPattern, IDispatch, "7FB9ACF1-26BE-400E-85B5-294B9C75DFD6", RW(Interval), RW(Duration), RW(StopAtDurationEnd))
struct ITrigger : IDispatch {
    virtual HRESULT get_Type(int32_t *out) = 0;
    TEXT_PROPERTY(Id)
    PROPERTY(IRepetitionPattern **, IRepetitionPattern *, Repetition)
    TEXT_PROPERTY(ExecutionTimeLimit) TEXT_PROPERTY(StartBoundary) TEXT_PROPERTY(EndBoundary) BOOL_PROPERTY(Enabled)
};
DUAL(ITrigger, IDispatch, "09941815-EA89-4B5B-89E0-2A773801FAC3", get_Type, RW(Id), RW(Repetition), RW(ExecutionTimeLimit), RW(StartBoundary), RW(EndBoundary), RW(Enabled))
struct IIdleTrigger : ITrigger {};
MBI_INTERFACE(IIdleTrigger, ITrigger, "D537D2B0-9FB3-4D34-9739-1FF5CE7B1EF3")
template <> struct automation<IIdleTrigger> { static std::vector<Member> own() { return {}; } };
struct ILogonTrigger : ITrigger { TEXT_PROPERTY(Delay) TEXT_PROPERTY(UserId) };
DUAL(ILogonTrigger, ITrigger, "72DADE38-FAE4-4B3E-BAF4-5D009AF02B1C", RW(Delay), RW(UserId))
struct ISessionStateChangeTrigger : ITrigger { TEXT_PROPERTY(Delay) TEXT_PROPERTY(UserId) NUMBER_PROPERTY(StateChange) };
DUAL(ISessionStateChangeTrigger, ITrigger, "754DA71B-4385-4475-9DD9-598294FA3641", RW(Delay), RW(UserId), RW(StateChange))
struct ITaskNamedValuePair : IDispatch { TEXT_PROPERTY(Name) TEXT_PROPERTY(Value) };
DUAL(ITaskNamedValuePair, IDispatch, "39038068-2B46-4AFD-8662-7BB6F868D221", RW(Name), RW(Value))
struct ITaskNamedValueCollection : IDispatch {
    COLLECTION_MEMBERS(int32_t, ITaskNamedValuePair)
    virtual HRESULT Create(const WCHAR *name, const WCHAR *value, ITaskNamedValuePair **out) = 0;
    virtual HRESULT Remove(int32_t index) = 0;
    virtual HRESULT Clear() = 0;
};
DUAL(ITaskNamedValueCollection, IDispatch, "B4EF826B-63C3-46E4-A504-EF69E4F7EA4D", get_Count, get_Item, get__NewEnum, Create, Remove, Clear)
struct IEventTrigger : ITrigger { TEXT_PROPERTY(Subscription) TEXT_PROPERTY(Delay) PROPERTY(ITaskNamedValueCollection **, ITaskNamedValueCollection *, ValueQueries) };
DUAL(IEventTrigger, ITrigger, "D45B0167-9653-4EEF-B94F-0732CA7AF251", RW(Subscription), RW(Delay), RW(ValueQueries))
struct ITimeTrigger : ITrigger { TEXT_PROPERTY(RandomDelay) };
DUAL(ITimeTrigger, ITrigger, "B45747E0-EBA7-4276-9F29-85C5BB300006", RW(RandomDelay))
#define SHORT_PROPERTY(name) PROPERTY(int16_t *, int16_t, name)
struct IDailyTrigger : ITrigger { SHORT_PROPERTY(DaysInterval) TEXT_PROPERTY(RandomDelay) };
DUAL(IDailyTrigger, ITrigger, "126C5CD8-B288-41D5-8DBF-E491446ADC5C", RW(DaysInterval), RW(RandomDelay))
struct IWeeklyTrigger : ITrigger { SHORT_PROPERTY(DaysOfWeek) SHORT_PROPERTY(WeeksInterval) TEXT_PROPERTY(RandomDelay) };
DUAL(IWeeklyTrigger, ITrigger, "5038FC98-82FF-436D-8728-A512A57C9DC1", RW(DaysOfWeek), RW(WeeksInterval), RW(RandomDelay))
struct IMonthlyTrigger : ITrigger { NUMBER_PROPERTY(DaysOfMonth) SHORT_PROPERTY(MonthsOfYear) BOOL_PROPERTY(RunOnLastDayOfMonth) TEXT_PROPERTY(RandomDelay) };
DUAL(IMonthlyTrigger, ITrigger, "97C45EF1-6B02-4A1A-9C0E-1EBFBA1500AC", RW(DaysOfMonth), RW(MonthsOfYear), RW(RunOnLastDayOfMonth), RW(RandomDelay))
struct IMonthlyDOWTrigger : ITrigger { SHORT_PROPERTY(DaysOfWeek) SHORT_PROPERTY(WeeksOfMonth) SHORT_PROPERTY(MonthsOfYear) BOOL_PROPERTY(RunOnLastWeekOfMonth) TEXT_PROPERTY(RandomDelay) };
DUAL(IMonthlyDOWTrigger, ITrigger, "77D025A3-90FA-43AA-B52E-CDA5499B946A", RW(DaysOfWeek), RW(WeeksOfMonth), RW(MonthsOfYear), RW(RunOnLastWeekOfMonth), RW(RandomDelay))
struct IBootTrigger : ITrigger { TEXT_PROPERTY(Delay) };
DUAL(IBootTrigger, ITrigger, "2A9C35DA-D357-41F4-BBC1-207AC1B1F3CB", RW(Delay))
struct IRegistrationTrigger : ITrigger { TEXT_PROPERTY(Delay) };
DUAL(IRegistrationTrigger, ITrigger, "4C8FEC3A-C218-4E0C-B23D-629024DB91A2", RW(Delay))
struct ITriggerCollection : IDispatch {
    COLLECTION_MEMBERS(int32_t, ITrigger)
    virtual HRESULT Create(int32_t type, ITrigger **out) = 0;
    virtual HRESULT Remove(VARIANT index) = 0;
    virtual HRESULT Clear() = 0;
};
DUAL(ITriggerCollection, IDispatch, "85DF5081-1B24-4F32-878A-D9D14DF4CB77", get_Count, get_Item, get__NewEnum, Create, Remove, Clear)

struct IAction : IDispatch { TEXT_PROPERTY(Id) virtual HRESULT get_Type(int32_t *out) = 0; };
DUAL(IAction, IDispatch, "BAE54997-48B1-4CBE-9965-D6BE263EBEA4", RW(Id), get_Type)
struct IExecAction : IAction { TEXT_PROPERTY(Path) TEXT_PROPERTY(Arguments) TEXT_PROPERTY(WorkingDirectory) };
DUAL(IExecAction, IAction, "4C3D624D-FD6B-49A3-B9B7-09CB3CD3F047", RW(Path), RW(Arguments), RW(WorkingDirectory))
struct IExecAction2 : IExecAction { BOOL_PROPERTY(HideAppWindow) };
DUAL(IExecAction2, IExecAction, "F2A82542-BDA5-4E6B-9143-E2BF4F8987B6", RW(HideAppWindow))
struct IComHandlerAction : IAction { TEXT_PROPERTY(ClassId) TEXT_PROPERTY(Data) };
DUAL(IComHandlerAction, IAction, "6D2FD252-75C5-4F66-90BA-2A7D8CC3039F", RW(ClassId), RW(Data))
struct IActionCollection : IDispatch {
    COLLECTION_MEMBERS(int32_t, IAction)
    TEXT_PROPERTY(XmlText)
    virtual HRESULT Create(int32_t type, IAction **out) = 0;
    virtual HRESULT Remove(VARIANT index) = 0;
    virtual HRESULT Clear() = 0;
    TEXT_PROPERTY(Context)
};
DUAL(IActionCollection, IDispatch, "02820E19-7B98-4ED2-B2E8-FDCCCEFF619B", get_Count, get_Item, get__NewEnum, RW(XmlText), Create, Remove, Clear, RW(Context))

struct IPrincipal : IDispatch { TEXT_PROPERTY(Id) TEXT_PROPERTY(DisplayName) TEXT_PROPERTY(UserId) NUMBER_PROPERTY(LogonType) TEXT_PROPERTY(GroupId) NUMBER_PROPERTY(RunLevel) };
DUAL(IPrincipal, IDispatch, "D98D51E5-C9B4-496A-A9C1-18980261CF0F", RW(Id), RW(DisplayName), RW(UserId), RW(LogonType), RW(GroupId), RW(RunLevel))
struct IPrincipal2 : IDispatch {
    NUMBER_PROPERTY(ProcessTokenSidType)
    virtual HRESULT get_RequiredPrivilegeCount(int32_t *out) = 0;
    virtual HRESULT get_RequiredPrivilege(int32_t index, mbi::out<WCHAR *> out) = 0;
    virtual HRESULT AddRequiredPrivilege(const WCHAR *name) = 0;
};
DUAL(IPrincipal2, IDispatch, "248919AE-E345-4A6D-8AEB-E0D3165C904E", RW(ProcessTokenSidType), get_RequiredPrivilegeCount, get_RequiredPrivilege, AddRequiredPrivilege)

struct IIdleSettings : IDispatch { TEXT_PROPERTY(IdleDuration) TEXT_PROPERTY(WaitTimeout) BOOL_PROPERTY(StopOnIdleEnd) BOOL_PROPERTY(RestartOnIdle) };
DUAL(IIdleSettings, IDispatch, "84594461-0053-4342-A8FD-088FABF11F32", RW(IdleDuration), RW(WaitTimeout), RW(StopOnIdleEnd), RW(RestartOnIdle))
struct INetworkSettings : IDispatch { TEXT_PROPERTY(Name) TEXT_PROPERTY(Id) };
DUAL(INetworkSettings, IDispatch, "9F7DEA84-C30B-4245-80B6-00E9F646F1B4", RW(Name), RW(Id))
struct IMaintenanceSettings : IDispatch { TEXT_PROPERTY(Period) TEXT_PROPERTY(Deadline) BOOL_PROPERTY(Exclusive) };
MBI_INTERFACE(IMaintenanceSettings, IDispatch, "A6024FA8-9652-4ADB-A6BF-5CFCD877A7BA", put_Period, get_Period, put_Deadline, get_Deadline, put_Exclusive, get_Exclusive)
template <> struct automation<IMaintenanceSettings> { using self = IMaintenanceSettings; static std::vector<Member> own() { return { DUAL_EACH(RW(Period), RW(Deadline), RW(Exclusive)) }; } };
struct ITaskSettings : IDispatch {
    BOOL_PROPERTY(AllowDemandStart) TEXT_PROPERTY(RestartInterval) NUMBER_PROPERTY(RestartCount) NUMBER_PROPERTY(MultipleInstances) BOOL_PROPERTY(StopIfGoingOnBatteries) BOOL_PROPERTY(DisallowStartIfOnBatteries) BOOL_PROPERTY(AllowHardTerminate)
    BOOL_PROPERTY(StartWhenAvailable) TEXT_PROPERTY(XmlText) BOOL_PROPERTY(RunOnlyIfNetworkAvailable) TEXT_PROPERTY(ExecutionTimeLimit) BOOL_PROPERTY(Enabled) TEXT_PROPERTY(DeleteExpiredTaskAfter) NUMBER_PROPERTY(Priority)
    NUMBER_PROPERTY(Compatibility) BOOL_PROPERTY(Hidden) PROPERTY(IIdleSettings **, IIdleSettings *, IdleSettings) BOOL_PROPERTY(RunOnlyIfIdle) BOOL_PROPERTY(WakeToRun) PROPERTY(INetworkSettings **, INetworkSettings *, NetworkSettings)
};
DUAL(ITaskSettings, IDispatch, "8FD4711D-2D02-4C8C-87E3-EFF699DE127E", RW(AllowDemandStart), RW(RestartInterval), RW(RestartCount), RW(MultipleInstances), RW(StopIfGoingOnBatteries), RW(DisallowStartIfOnBatteries), RW(AllowHardTerminate),
    RW(StartWhenAvailable), RW(XmlText), RW(RunOnlyIfNetworkAvailable), RW(ExecutionTimeLimit), RW(Enabled), RW(DeleteExpiredTaskAfter), RW(Priority), RW(Compatibility), RW(Hidden), RW(IdleSettings), RW(RunOnlyIfIdle), RW(WakeToRun),
    RW(NetworkSettings))
struct ITaskSettings2 : IDispatch { BOOL_PROPERTY(DisallowStartOnRemoteAppSession) BOOL_PROPERTY(UseUnifiedSchedulingEngine) };
DUAL(ITaskSettings2, IDispatch, "2C05C3F0-6EED-4C05-A15F-ED7D7A98A369", RW(DisallowStartOnRemoteAppSession), RW(UseUnifiedSchedulingEngine))
struct ITaskSettings3 : ITaskSettings {
    BOOL_PROPERTY(DisallowStartOnRemoteAppSession) BOOL_PROPERTY(UseUnifiedSchedulingEngine) PROPERTY(IMaintenanceSettings **, IMaintenanceSettings *, MaintenanceSettings)
    virtual HRESULT CreateMaintenanceSettings(IMaintenanceSettings **out) = 0;
    BOOL_PROPERTY(Volatile)
};
DUAL(ITaskSettings3, ITaskSettings, "0AD9D0D7-0C7F-4EBB-9A5F-D1C648DCA528", RW(DisallowStartOnRemoteAppSession), RW(UseUnifiedSchedulingEngine), RW(MaintenanceSettings), CreateMaintenanceSettings, RW(Volatile))

struct ITaskDefinition : IDispatch {
    PROPERTY(IRegistrationInfo **, IRegistrationInfo *, RegistrationInfo) PROPERTY(ITriggerCollection **, ITriggerCollection *, Triggers) PROPERTY(ITaskSettings **, ITaskSettings *, Settings) TEXT_PROPERTY(Data)
    PROPERTY(IPrincipal **, IPrincipal *, Principal) PROPERTY(IActionCollection **, IActionCollection *, Actions) TEXT_PROPERTY(XmlText)
};
DUAL(ITaskDefinition, IDispatch, "F5BC8FC5-536D-4F77-B852-FBC1356FDEB6", RW(RegistrationInfo), RW(Triggers), RW(Settings), RW(Data), RW(Principal), RW(Actions), RW(XmlText))

// 1.0.
MBI_FORWARD(ITaskScheduler) MBI_FORWARD(IEnumWorkItems) MBI_FORWARD(IScheduledWorkItem) MBI_FORWARD(ITask) MBI_FORWARD(ITaskTrigger) MBI_FORWARD(IPersist) MBI_FORWARD(IPersistFile)
struct TASK_TRIGGER {
    WORD size, reserved, begin_year, begin_month, begin_day, end_year, end_month, end_day, hour, minute;
    DWORD duration, interval, flags;
    int32_t type;
    union { struct { WORD interval; } daily; struct { WORD interval, days; } weekly; struct { DWORD days; WORD months; } monthly; struct { WORD week, days, months; } day_of_week; } how;
    WORD reserved2, random;
};
static_assert(sizeof(TASK_TRIGGER) == 48);
struct ITaskTrigger : IUnknown {
    virtual HRESULT SetTrigger(const TASK_TRIGGER *trigger) = 0;
    virtual HRESULT GetTrigger(TASK_TRIGGER *trigger) = 0;
    virtual HRESULT GetTriggerString(mbi::out<WCHAR *> out) = 0;
};
MBI_INTERFACE(ITaskTrigger, IUnknown, "148BD52B-A2AB-11CE-B11F-00AA00530503", SetTrigger, GetTrigger, GetTriggerString)
struct IScheduledWorkItem : IUnknown {
    virtual HRESULT CreateTrigger(WORD *index, ITaskTrigger **out) = 0;
    virtual HRESULT DeleteTrigger(WORD index) = 0;
    virtual HRESULT GetTriggerCount(WORD *count) = 0;
    virtual HRESULT GetTrigger(WORD index, ITaskTrigger **out) = 0;
    virtual HRESULT GetTriggerString(WORD index, mbi::out<WCHAR *> out) = 0;
    virtual HRESULT GetRunTimes(const SYSTEMTIME *begin, const SYSTEMTIME *end, WORD *count, mbi::out<SYSTEMTIME *> times) = 0;
    virtual HRESULT GetNextRunTime(SYSTEMTIME *out) = 0;
    virtual HRESULT SetIdleWait(WORD idle, WORD deadline) = 0;
    virtual HRESULT GetIdleWait(WORD *idle, WORD *deadline) = 0;
    virtual HRESULT Run() = 0;
    virtual HRESULT Terminate() = 0;
    virtual HRESULT EditWorkItem(HANDLE parent, DWORD reserved) = 0;
    virtual HRESULT GetMostRecentRunTime(SYSTEMTIME *out) = 0;
    virtual HRESULT GetStatus(HRESULT *out) = 0;
    virtual HRESULT GetExitCode(DWORD *out) = 0;
    virtual HRESULT SetComment(const WCHAR *text) = 0;
    virtual HRESULT GetComment(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT SetCreator(const WCHAR *text) = 0;
    virtual HRESULT GetCreator(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT SetWorkItemData(WORD size, const BYTE *data) = 0;
    virtual HRESULT GetWorkItemData(WORD *size, mbi::out<BYTE *> data) = 0;
    virtual HRESULT SetErrorRetryCount(WORD n) = 0;
    virtual HRESULT GetErrorRetryCount(WORD *n) = 0;
    virtual HRESULT SetErrorRetryInterval(WORD n) = 0;
    virtual HRESULT GetErrorRetryInterval(WORD *n) = 0;
    virtual HRESULT SetFlags(DWORD flags) = 0;
    virtual HRESULT GetFlags(DWORD *flags) = 0;
    virtual HRESULT SetAccountInformation(const WCHAR *name, const WCHAR *password) = 0;
    virtual HRESULT GetAccountInformation(mbi::out<WCHAR *> name) = 0;
};
MBI_INTERFACE(IScheduledWorkItem, IUnknown, "A6B952F0-A4B1-11D0-997D-00AA006887EC", CreateTrigger, DeleteTrigger, GetTriggerCount, GetTrigger, GetTriggerString, GetRunTimes, GetNextRunTime, SetIdleWait, GetIdleWait, Run, Terminate, EditWorkItem,
    GetMostRecentRunTime, GetStatus, GetExitCode, SetComment, GetComment, SetCreator, GetCreator, SetWorkItemData, GetWorkItemData, SetErrorRetryCount, GetErrorRetryCount, SetErrorRetryInterval, GetErrorRetryInterval, SetFlags, GetFlags,
    SetAccountInformation, GetAccountInformation)
struct ITask : IScheduledWorkItem {
    virtual HRESULT SetApplicationName(const WCHAR *text) = 0;
    virtual HRESULT GetApplicationName(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT SetParameters(const WCHAR *text) = 0;
    virtual HRESULT GetParameters(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT SetWorkingDirectory(const WCHAR *text) = 0;
    virtual HRESULT GetWorkingDirectory(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT SetPriority(DWORD n) = 0;
    virtual HRESULT GetPriority(DWORD *n) = 0;
    virtual HRESULT SetTaskFlags(DWORD n) = 0;
    virtual HRESULT GetTaskFlags(DWORD *n) = 0;
    virtual HRESULT SetMaxRunTime(DWORD ms) = 0;
    virtual HRESULT GetMaxRunTime(DWORD *ms) = 0;
};
MBI_INTERFACE(ITask, IScheduledWorkItem, "148BD524-A2AB-11CE-B11F-00AA00530503", SetApplicationName, GetApplicationName, SetParameters, GetParameters, SetWorkingDirectory, GetWorkingDirectory, SetPriority, GetPriority, SetTaskFlags, GetTaskFlags,
    SetMaxRunTime, GetMaxRunTime)
struct IEnumWorkItems : IUnknown {
    virtual HRESULT Next(ULONG count, mbi::out<BYTE *> names, ULONG *got) = 0;
    virtual HRESULT Skip(ULONG count) = 0;
    virtual HRESULT Reset() = 0;
    virtual HRESULT Clone(IEnumWorkItems **out) = 0;
};
MBI_INTERFACE(IEnumWorkItems, IUnknown, "148BD528-A2AB-11CE-B11F-00AA00530503", Next, Skip, Reset, Clone)
struct ITaskScheduler : IUnknown {
    virtual HRESULT SetTargetComputer(const WCHAR *name) = 0;
    virtual HRESULT GetTargetComputer(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT Enum(IEnumWorkItems **out) = 0;
    virtual HRESULT Activate(const WCHAR *name, const GUID &iid, mbi::any out) = 0;
    virtual HRESULT Delete(const WCHAR *name) = 0;
    virtual HRESULT NewWorkItem(const WCHAR *name, const GUID &clsid, const GUID &iid, mbi::any out) = 0;
    virtual HRESULT AddWorkItem(const WCHAR *name, IScheduledWorkItem *item) = 0;
    virtual HRESULT IsOfType(const WCHAR *name, const GUID &iid) = 0;
};
MBI_INTERFACE(ITaskScheduler, IUnknown, "148BD527-A2AB-11CE-B11F-00AA00530503", SetTargetComputer, GetTargetComputer, Enum, Activate, Delete, NewWorkItem, AddWorkItem, IsOfType)
struct IPersist : IUnknown { virtual HRESULT GetClassID(GUID *out) = 0; };
MBI_INTERFACE(IPersist, IUnknown, "0000010C-0000-0000-C000-000000000046", GetClassID)
struct IPersistFile : IPersist {
    virtual HRESULT IsDirty() = 0;
    virtual HRESULT Load(const WCHAR *name, DWORD mode) = 0;
    virtual HRESULT Save(const WCHAR *name, BOOL remember) = 0;
    virtual HRESULT SaveCompleted(const WCHAR *name) = 0;
    virtual HRESULT GetCurFile(mbi::out<WCHAR *> out) = 0;
};
MBI_INTERFACE(IPersistFile, IPersist, "0000010B-0000-0000-C000-000000000046", IsDirty, Load, Save, SaveCompleted, GetCurFile)

// The tasks of the container, see tasks.cpp. A path begins with a backslash.
namespace tasks {
constexpr HRESULT HAS_NOT_RUN = 0x00041303, RUNNING = 0x00041301, READY = 0x00041300, DISABLED = 0x00041302, NO_MORE_RUNS = 0x00041304, NOT_SCHEDULED = 0x00041305, TERMINATED = 0x00041306, NO_TRIGGERS = 0x00041307,
    NOT_RUNNING = hr(0x8004130B), UNEXPECTED_NODE = hr(0x80041316), BAD_NAMESPACE = hr(0x80041317), INVALID_VALUE = hr(0x80041318), MISSING_NODE = hr(0x80041319), MALFORMED = hr(0x8004131A), TASK_DISABLED = hr(0x80041326), NOT_ON_DEMAND = hr(0x80041328);
struct Instance { std::u16string id, action; DWORD process = 0; uint64_t started = 0; };
struct State { uint64_t last_run = 0; uint32_t result = uint32_t(HAS_NOT_RUN), missed = 0; std::vector<Instance> running; };
Node blank();
Node read(const std::u16string &xml, HRESULT &error);               // checked as the schema says
HRESULT check(const Node &task);
std::u16string get(const Node &at, const char16_t *path, const std::u16string &otherwise = u"");
void set(const Node &at, const char16_t *path, const std::u16string &value);
Node place(const Node &at, const char16_t *path);                   // made if it isn't there
uint32_t mask(const Node &at, const char16_t *path, const char16_t *list);       // of the elements DaysOfWeek and Months
void set_mask(const Node &at, const char16_t *path, const char16_t *list, uint32_t m);
std::u16string clean(const std::u16string &folder, const std::u16string &path, HRESULT &error);
struct Entry { std::u16string name; bool folder; };
std::vector<Entry> list(const std::u16string &folder, HRESULT &error);
bool is_folder(const std::u16string &path);
HRESULT load(const std::u16string &path, Node &out);
HRESULT save(const std::u16string &path, const Node &task, int32_t flags);
HRESULT remove(const std::u16string &path);
HRESULT make_folder(const std::u16string &path);
HRESULT remove_folder(const std::u16string &path);
State state(const std::u16string &path);                            // with those that still run
HRESULT run(const std::u16string &path, const std::vector<std::u16string> &arguments, Instance &out);
HRESULT stop(const std::u16string &path, const std::u16string &instance);   // or all of them
// Seconds since 1970 of the local clock, and the times that triggers mean by them.
int64_t now();
int64_t read_time(const std::u16string &text);                      // or -1
bool read_duration(const std::u16string &text, int64_t &seconds);
std::u16string write_time(int64_t t);
std::u16string write_duration(int64_t seconds);
int64_t next(const Node &task, int64_t after);                      // or -1
DATE date(int64_t t);
SYSTEMTIME system_time(int64_t t);
int64_t from_system(const SYSTEMTIME &t);
void begin();                                                       // the clock, once
}
int32_t schtasks();                                                 // the command, with the process's command line
HRESULT schedule_class(const GUID &clsid, const GUID &iid, mbi::any out);
HRESULT mstask_class(const GUID &clsid, const GUID &iid, mbi::any out);
std::vector<mbi_interface> tasks_interfaces();
