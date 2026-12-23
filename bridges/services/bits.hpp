// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// BITS' interfaces, from Microsoft's documentation of bits.h, bits1_5.h to bits3_0.h.
#pragma once
#include "automation.hpp"

struct FILETIME { DWORD low, high; };
struct BG_FILE_PROGRESS { uint64_t BytesTotal, BytesTransferred; BOOL Completed; };
struct BG_JOB_PROGRESS { uint64_t BytesTotal, BytesTransferred; ULONG FilesTotal, FilesTransferred; };
struct BG_JOB_TIMES { FILETIME CreationTime, ModificationTime, TransferCompletionTime; };
struct BG_JOB_REPLY_PROGRESS { uint64_t BytesTotal, BytesTransferred; };
struct BG_FILE_RANGE { uint64_t InitialOffset, Length; };
struct BG_FILE_INFO { WCHAR *RemoteName, *LocalName; };
MBI_STRUCTURE(BG_FILE_INFO, "RemoteName:ptr LocalName:ptr")
struct BG_AUTH_CREDENTIALS { uint32_t Target, Scheme; WCHAR *UserName, *Password; };
MBI_STRUCTURE(BG_AUTH_CREDENTIALS, "Target:u32 Scheme:u32 UserName:ptr Password:ptr")

MBI_FORWARD(IBackgroundCopyFile) MBI_FORWARD(IBackgroundCopyFile2) MBI_FORWARD(IBackgroundCopyFile3) MBI_FORWARD(IEnumBackgroundCopyFiles) MBI_FORWARD(IBackgroundCopyError)
MBI_FORWARD(IBackgroundCopyJob) MBI_FORWARD(IBackgroundCopyJob2) MBI_FORWARD(IBackgroundCopyJob3) MBI_FORWARD(IBackgroundCopyJob4) MBI_FORWARD(IBackgroundCopyJobHttpOptions)
MBI_FORWARD(IEnumBackgroundCopyJobs) MBI_FORWARD(IBackgroundCopyCallback) MBI_FORWARD(IBackgroundCopyCallback2) MBI_FORWARD(IBackgroundCopyManager)

struct IBackgroundCopyFile : IUnknown {
    virtual HRESULT GetRemoteName(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT GetLocalName(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT GetProgress(BG_FILE_PROGRESS *out) = 0;
};
struct IBackgroundCopyFile2 : IBackgroundCopyFile {
    virtual HRESULT GetFileRanges(DWORD *count, mbi::out<BG_FILE_RANGE *> ranges) = 0;
    virtual HRESULT SetRemoteName(const WCHAR *name) = 0;
};
struct IBackgroundCopyFile3 : IBackgroundCopyFile2 {
    virtual HRESULT GetTemporaryName(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT SetValidationState(BOOL valid) = 0;
    virtual HRESULT GetValidationState(BOOL *valid) = 0;
    virtual HRESULT IsDownloadedFromPeer(BOOL *out) = 0;
};
struct IEnumBackgroundCopyFiles : IUnknown {
    virtual HRESULT Next(ULONG count, mbi::out<IBackgroundCopyFile *, mbi::times(1)> to, ULONG *got) = 0;
    virtual HRESULT Skip(ULONG count) = 0;
    virtual HRESULT Reset() = 0;
    virtual HRESULT Clone(IEnumBackgroundCopyFiles **out) = 0;
    virtual HRESULT GetCount(ULONG *count) = 0;
};
struct IBackgroundCopyError : IUnknown {
    virtual HRESULT GetError(int32_t *context, HRESULT *code) = 0;
    virtual HRESULT GetFile(IBackgroundCopyFile **out) = 0;
    virtual HRESULT GetErrorDescription(DWORD language, mbi::out<WCHAR *> out) = 0;
    virtual HRESULT GetErrorContextDescription(DWORD language, mbi::out<WCHAR *> out) = 0;
    virtual HRESULT GetProtocol(mbi::out<WCHAR *> out) = 0;
};
struct IBackgroundCopyJob : IUnknown {
    virtual HRESULT AddFileSet(ULONG count, mbi::in<BG_FILE_INFO, mbi::times(1)> files) = 0;
    virtual HRESULT AddFile(const WCHAR *remote, const WCHAR *local) = 0;
    virtual HRESULT EnumFiles(IEnumBackgroundCopyFiles **out) = 0;
    virtual HRESULT Suspend() = 0;
    virtual HRESULT Resume() = 0;
    virtual HRESULT Cancel() = 0;
    virtual HRESULT Complete() = 0;
    virtual HRESULT GetId(GUID *id) = 0;
    virtual HRESULT GetType(int32_t *type) = 0;
    virtual HRESULT GetProgress(BG_JOB_PROGRESS *out) = 0;
    virtual HRESULT GetTimes(BG_JOB_TIMES *out) = 0;
    virtual HRESULT GetState(int32_t *state) = 0;
    virtual HRESULT GetError(IBackgroundCopyError **out) = 0;
    virtual HRESULT GetOwner(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT SetDisplayName(const WCHAR *name) = 0;
    virtual HRESULT GetDisplayName(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT SetDescription(const WCHAR *text) = 0;
    virtual HRESULT GetDescription(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT SetPriority(int32_t priority) = 0;
    virtual HRESULT GetPriority(int32_t *priority) = 0;
    virtual HRESULT SetNotifyFlags(ULONG flags) = 0;
    virtual HRESULT GetNotifyFlags(ULONG *flags) = 0;
    virtual HRESULT SetNotifyInterface(IUnknown *callback) = 0;
    virtual HRESULT GetNotifyInterface(IUnknown **callback) = 0;
    virtual HRESULT SetMinimumRetryDelay(ULONG seconds) = 0;
    virtual HRESULT GetMinimumRetryDelay(ULONG *seconds) = 0;
    virtual HRESULT SetNoProgressTimeout(ULONG seconds) = 0;
    virtual HRESULT GetNoProgressTimeout(ULONG *seconds) = 0;
    virtual HRESULT GetErrorCount(ULONG *count) = 0;
    virtual HRESULT SetProxySettings(int32_t usage, const WCHAR *list, const WCHAR *bypass) = 0;
    virtual HRESULT GetProxySettings(int32_t *usage, mbi::out<WCHAR *> list, mbi::out<WCHAR *> bypass) = 0;
    virtual HRESULT TakeOwnership() = 0;
};
struct IBackgroundCopyJob2 : IBackgroundCopyJob {
    virtual HRESULT SetNotifyCmdLine(const WCHAR *program, const WCHAR *parameters) = 0;
    virtual HRESULT GetNotifyCmdLine(mbi::out<WCHAR *> program, mbi::out<WCHAR *> parameters) = 0;
    virtual HRESULT GetReplyProgress(BG_JOB_REPLY_PROGRESS *out) = 0;
    virtual HRESULT GetReplyData(mbi::out<BYTE *> data, uint64_t *size) = 0;
    virtual HRESULT SetReplyFileName(const WCHAR *name) = 0;
    virtual HRESULT GetReplyFileName(mbi::out<WCHAR *> out) = 0;
    virtual HRESULT SetCredentials(mbi::in<BG_AUTH_CREDENTIALS> credentials) = 0;
    virtual HRESULT RemoveCredentials(int32_t target, int32_t scheme) = 0;
};
struct IBackgroundCopyJob3 : IBackgroundCopyJob2 {
    virtual HRESULT ReplaceRemotePrefix(const WCHAR *before, const WCHAR *after) = 0;
    virtual HRESULT AddFileWithRanges(const WCHAR *remote, const WCHAR *local, DWORD count, const BG_FILE_RANGE *ranges) = 0;
    virtual HRESULT SetFileACLFlags(DWORD flags) = 0;
    virtual HRESULT GetFileACLFlags(DWORD *flags) = 0;
};
struct IBackgroundCopyJob4 : IBackgroundCopyJob3 {
    virtual HRESULT SetPeerCachingFlags(DWORD flags) = 0;
    virtual HRESULT GetPeerCachingFlags(DWORD *flags) = 0;
    virtual HRESULT GetOwnerIntegrityLevel(ULONG *level) = 0;
    virtual HRESULT GetOwnerElevationState(BOOL *elevated) = 0;
    virtual HRESULT SetMaximumDownloadTime(ULONG seconds) = 0;
    virtual HRESULT GetMaximumDownloadTime(ULONG *seconds) = 0;
};
struct IBackgroundCopyJobHttpOptions : IUnknown {
    virtual HRESULT SetClientCertificateByID(int32_t location, const WCHAR *store, const BYTE *hash) = 0;
    virtual HRESULT SetClientCertificateByName(int32_t location, const WCHAR *store, const WCHAR *subject) = 0;
    virtual HRESULT RemoveClientCertificate() = 0;
    virtual HRESULT GetClientCertificate(int32_t *location, mbi::out<WCHAR *> store, mbi::out<BYTE *> hash, mbi::out<WCHAR *> subject) = 0;
    virtual HRESULT SetCustomHeaders(const WCHAR *headers) = 0;
    virtual HRESULT GetCustomHeaders(mbi::out<WCHAR *> headers) = 0;
    virtual HRESULT SetSecurityFlags(ULONG flags) = 0;
    virtual HRESULT GetSecurityFlags(ULONG *flags) = 0;
};
struct IEnumBackgroundCopyJobs : IUnknown {
    virtual HRESULT Next(ULONG count, mbi::out<IBackgroundCopyJob *, mbi::times(1)> to, ULONG *got) = 0;
    virtual HRESULT Skip(ULONG count) = 0;
    virtual HRESULT Reset() = 0;
    virtual HRESULT Clone(IEnumBackgroundCopyJobs **out) = 0;
    virtual HRESULT GetCount(ULONG *count) = 0;
};
struct IBackgroundCopyCallback : IUnknown {
    virtual HRESULT JobTransferred(IBackgroundCopyJob *job) = 0;
    virtual HRESULT JobError(IBackgroundCopyJob *job, IBackgroundCopyError *error) = 0;
    virtual HRESULT JobModification(IBackgroundCopyJob *job, DWORD reserved) = 0;
};
struct IBackgroundCopyCallback2 : IBackgroundCopyCallback { virtual HRESULT FileTransferred(IBackgroundCopyJob *job, IBackgroundCopyFile *file) = 0; };
struct IBackgroundCopyManager : IUnknown {
    virtual HRESULT CreateJob(const WCHAR *name, int32_t type, GUID *id, IBackgroundCopyJob **out) = 0;
    virtual HRESULT GetJob(const GUID *id, IBackgroundCopyJob **out) = 0;
    virtual HRESULT EnumJobs(DWORD flags, IEnumBackgroundCopyJobs **out) = 0;
    virtual HRESULT GetErrorDescription(HRESULT code, DWORD language, mbi::out<WCHAR *> out) = 0;
};

MBI_INTERFACE(IBackgroundCopyFile, IUnknown, "01B7BD23-FB88-4A77-8490-5891D3E4653A", GetRemoteName, GetLocalName, GetProgress)
MBI_INTERFACE(IBackgroundCopyFile2, IBackgroundCopyFile, "83E81B93-0873-474D-8A8C-F2018B1A939C", GetFileRanges, SetRemoteName)
MBI_INTERFACE(IBackgroundCopyFile3, IBackgroundCopyFile2, "659CDEAA-489E-11D9-A9CD-000D56965251", GetTemporaryName, SetValidationState, GetValidationState, IsDownloadedFromPeer)
MBI_INTERFACE(IEnumBackgroundCopyFiles, IUnknown, "CA51E165-C365-424C-8D41-24AAA4FF3C40", Next, Skip, Reset, Clone, GetCount)
MBI_INTERFACE(IBackgroundCopyError, IUnknown, "19C613A0-FCB8-4F28-81AE-897C3D078F81", GetError, GetFile, GetErrorDescription, GetErrorContextDescription, GetProtocol)
MBI_INTERFACE(IBackgroundCopyJob, IUnknown, "37668D37-507E-4160-9316-26306D150B12", AddFileSet, AddFile, EnumFiles, Suspend, Resume, Cancel, Complete, GetId, GetType, GetProgress, GetTimes, GetState, GetError, GetOwner,
    SetDisplayName, GetDisplayName, SetDescription, GetDescription, SetPriority, GetPriority, SetNotifyFlags, GetNotifyFlags, SetNotifyInterface, GetNotifyInterface, SetMinimumRetryDelay, GetMinimumRetryDelay,
    SetNoProgressTimeout, GetNoProgressTimeout, GetErrorCount, SetProxySettings, GetProxySettings, TakeOwnership)
MBI_INTERFACE(IBackgroundCopyJob2, IBackgroundCopyJob, "54B50739-686F-45EB-9DFF-D6A9A0FAA9AF", SetNotifyCmdLine, GetNotifyCmdLine, GetReplyProgress, GetReplyData, SetReplyFileName, GetReplyFileName, SetCredentials, RemoveCredentials)
MBI_INTERFACE(IBackgroundCopyJob3, IBackgroundCopyJob2, "443C8934-90FF-48ED-BCDE-26F5C7450042", ReplaceRemotePrefix, AddFileWithRanges, SetFileACLFlags, GetFileACLFlags)
MBI_INTERFACE(IBackgroundCopyJob4, IBackgroundCopyJob3, "659CDEAE-489E-11D9-A9CD-000D56965251", SetPeerCachingFlags, GetPeerCachingFlags, GetOwnerIntegrityLevel, GetOwnerElevationState, SetMaximumDownloadTime, GetMaximumDownloadTime)
MBI_INTERFACE(IBackgroundCopyJobHttpOptions, IUnknown, "F1BD1079-9F01-4BDC-8036-F09B70095066", SetClientCertificateByID, SetClientCertificateByName, RemoveClientCertificate, GetClientCertificate, SetCustomHeaders, GetCustomHeaders,
    SetSecurityFlags, GetSecurityFlags)
MBI_INTERFACE(IEnumBackgroundCopyJobs, IUnknown, "1AF4F612-3B71-466F-8F58-7B6F73AC57AD", Next, Skip, Reset, Clone, GetCount)
MBI_INTERFACE(IBackgroundCopyCallback, IUnknown, "97EA99C7-0186-4AD4-8DF9-C5B4E0ED6B22", JobTransferred, JobError, JobModification)
MBI_INTERFACE(IBackgroundCopyCallback2, IBackgroundCopyCallback, "659CDEAC-489E-11D9-A9CD-000D56965251", FileTransferred)
MBI_INTERFACE(IBackgroundCopyManager, IUnknown, "5CE34C0D-0DC9-4C1F-897C-DAA1B78CEE7C", CreateJob, GetJob, EnumJobs, GetErrorDescription)

// The jobs of the container, kept as a file for each, see bitsjobs.mm.
namespace bits {
enum State { QUEUED, CONNECTING, TRANSFERRING, SUSPENDED, ERROR, TRANSIENT_ERROR, TRANSFERRED, ACKNOWLEDGED, CANCELLED };
enum Context { NO_CONTEXT, UNKNOWN, QUEUE, NOTIFICATION, LOCAL_FILE, REMOTE_FILE, TRANSPORT, APPLICATION };
constexpr uint64_t SIZE_UNKNOWN = ~0ull;
struct File {
    std::u16string remote, local, temporary;
    std::string mark;                               // the server's ETag or date, so that a part goes on only from the same file
    uint64_t total = SIZE_UNKNOWN, done = 0;
    bool complete = false;
    std::vector<BG_FILE_RANGE> ranges;
};
struct Job {
    GUID id{};
    std::u16string name, description, command, parameters, headers, proxy, bypass, owner;
    int32_t type = 0, state = SUSPENDED, priority = 2, proxy_usage = 0;
    uint32_t notify = 3, retry_delay = 600, no_progress = 1209600, errors = 0, acl = 0, peers = 0, most_time = 7776000, security = 0;
    uint64_t created = 0, modified = 0, transferred = 0, retry_at = 0, progress_at = 0, order = 0;
    int32_t context = 0, error = 0, error_file = -1;
    bool told = false;                              // whether the command line ran for this end
    std::vector<File> files;
};
constexpr HRESULT NOT_FOUND = hr(0x80200001), INVALID_STATE = hr(0x80200002), EMPTY = hr(0x80200003), NO_FILE = hr(0x80200004), NO_PROTOCOL = hr(0x80200005), NO_ERROR_INFORMATION = hr(0x8020000F),
    NO_SIZE = hr(0x80200011), NO_RANGES = hr(0x80200013), PARTIAL_COMPLETE = 0x00200017, TOO_LONG = hr(0x80200021), INVALID_RANGE = hr(0x8020002B), BAD_TARGET = hr(0x80200027), BAD_SCHEME = hr(0x80200028);

std::vector<Job> jobs();
// Looks at a job, or changes it if `what` gives S_OK or another success and `change` is true. NOT_FOUND if there is none.
HRESULT with(const GUID &id, bool change, const std::function<HRESULT(Job &)> &what);
bool add(const Job &job);
void remove(const GUID &id);                        // and its state is `last` for the objects that are left
void wake();                                        // the queue looks at the jobs at once
void set_credentials(const GUID &id, const std::u16string &user, const std::u16string &password);
void begin();                                       // the queue and the notifications, once
} // namespace bits

std::vector<mbi_interface> bits_interfaces();
std::vector<mbi_structure> bits_structures();
HRESULT bits_class(const GUID &clsid, const GUID &iid, mbi::any out);
