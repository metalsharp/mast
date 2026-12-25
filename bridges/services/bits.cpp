// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// qmgrprxy.dll: the objects of BITS, each a look at the job's file, see bitsjobs.mm. From Microsoft's documentation of each
// interface. Downloads by HTTP and HTTPS. Uploads, files on a server of Windows' own, client certificates and other computers'
// caches aren't there: the methods for them say so.
#include "bits.hpp"
#include <algorithm>

using namespace bits;

namespace bits { void notify(const std::vector<Job> &all); }

// Jobs that this process ended, whose objects still say how.
static std::mutex ends_lock;
static std::map<std::string, int32_t> &ends() { static auto *e = new std::map<std::string, int32_t>; return *e; }
static std::string key(const GUID &id) { return { reinterpret_cast<const char *>(&id), 16 }; }
static bool ended(const GUID &id, int32_t *state = nullptr) {
    std::lock_guard g(ends_lock);
    auto at = ends().find(key(id));
    if (at == ends().end()) return false;
    if (state) *state = at->second;
    return true;
}

// What each process that wants notifications has been told of a job.
struct Listener { Ref<IUnknown> given; Ref<IBackgroundCopyCallback> callback; int32_t state = -1; uint64_t modified = 0, again = 0; std::vector<bool> files; };
static std::mutex listeners_lock;
static std::map<std::string, Listener> &listeners() { static auto *l = new std::map<std::string, Listener>; return *l; }

static std::u16string description(HRESULT code) {
    static const std::map<uint32_t, const char16_t *> known = {
        { 0x80200001, u"There is no such job." }, { 0x80200002, u"The job can't do that in the state that it is in." }, { 0x80200003, u"The job has no files." },
        { 0x80200010, u"There is no network connection." }, { 0x80200011, u"The server didn't tell the size of the file." }, { 0x80200013, u"The server can't send a part of the file." },
        { 0x80190191, u"The server wants a user name and a password." }, { 0x80190193, u"The server doesn't allow access to the file." }, { 0x80190194, u"The server has no such file." },
        { 0x801901F7, u"The server is too busy." }, { 0x80072EE7, u"The server's name could not be resolved." }, { 0x80072EFD, u"A connection with the server could not be established." },
        { 0x80072EE2, u"The operation timed out." }, { 0x80072EFE, u"The connection with the server ended abnormally." }, { 0x80072F0D, u"The server's certificate is from an authority that isn't known." },
    };
    auto at = known.find(uint32_t(code));
    if (at != known.end()) return std::u16string(at->second) + u"\r\n";
    if ((uint32_t(code) >> 16) == 0x8019) return u"The server answered with the HTTP status " + number(code & 0xFFFF) + u".\r\n";
    WCHAR t[512] = {};
    DWORD n = program<DWORD>("kernel32.dll", "FormatMessageW", DWORD(0x1200), static_cast<void *>(nullptr), DWORD(code), DWORD(0), mbi::out<WCHAR, mbi::fixed(512)>{ t }, DWORD(512), static_cast<void *>(nullptr));
    return n ? std::u16string(t) : u"The error has the number " + number(uint32_t(code)) + u".\r\n";
}

class CopyFile final : public Object<IBackgroundCopyFile3> {
    GUID job;
    size_t index;
    File last;                  // as it was, for when the job is gone
    HRESULT look(const std::function<HRESULT(File &)> &what, bool change = false) {
        HRESULT r = with(job, change, [&](Job &j) { if (index >= j.files.size()) return NOT_FOUND; HRESULT e = what(j.files[index]); last = j.files[index]; return e; });
        return r == NOT_FOUND && !change ? what(last) : r;
    }
public:
    CopyFile(const GUID &job, size_t index, File f) : job(job), index(index), last(std::move(f)) {}
    HRESULT GetRemoteName(mbi::out<WCHAR *> out) override { return look([&](File &f) { return give_task(out, f.remote); }); }
    HRESULT GetLocalName(mbi::out<WCHAR *> out) override { return give_task(out, last.local); }
    HRESULT GetProgress(BG_FILE_PROGRESS *out) override { if (!out) return E_POINTER; return look([&](File &f) { *out = { f.total, f.done, f.complete }; return S_OK; }); }
    HRESULT GetFileRanges(DWORD *count, mbi::out<BG_FILE_RANGE *> ranges) override {
        if (!count || !ranges) return E_INVALIDARG;
        *count = DWORD(last.ranges.size());
        *ranges = nullptr;
        if (last.ranges.empty()) return S_OK;
        *ranges = static_cast<BG_FILE_RANGE *>(task_memory(last.ranges.size() * sizeof(BG_FILE_RANGE)));
        if (!*ranges) return E_OUTOFMEMORY;
        memcpy(*ranges, last.ranges.data(), last.ranges.size() * sizeof(BG_FILE_RANGE));
        return S_OK;
    }
    HRESULT SetRemoteName(const WCHAR *name) override { if (!name || !*name) return E_INVALIDARG; return look([&](File &f) { f.remote = name; f.mark.clear(); f.complete = false; f.done = 0; f.total = SIZE_UNKNOWN; return S_OK; }, true); }
    HRESULT GetTemporaryName(mbi::out<WCHAR *> out) override { return give_task(out, last.temporary); }
    HRESULT SetValidationState(BOOL valid) override { return look([&](File &f) { if (!f.complete) return INVALID_STATE; if (!valid) { f.complete = false; f.done = 0; } return S_OK; }, true); }
    HRESULT GetValidationState(BOOL *valid) override { if (!valid) return E_POINTER; return look([&](File &f) { *valid = f.complete; return S_OK; }); }
    HRESULT IsDownloadedFromPeer(BOOL *out) override { if (!out) return E_POINTER; *out = 0; return S_OK; }
};

template <class E, class T> class Copies final : public Object<E> {
    std::vector<Ref<T>> all;
    size_t next = 0;
public:
    explicit Copies(std::vector<Ref<T>> all, size_t next = 0) : all(std::move(all)), next(next) {}
    HRESULT Next(ULONG count, mbi::out<T *, mbi::times(1)> to, ULONG *got) override {
        if (!to || (count > 1 && !got)) return E_INVALIDARG;
        ULONG n = 0;
        for (; n < count && next < all.size(); n++) { to[n] = Ref<T>(all[next++]).give(); host->expose_object(to[n], &mbi::interface<T>); }
        if (got) *got = n;
        return n == count ? S_OK : S_FALSE;
    }
    HRESULT Skip(ULONG count) override { if (count > all.size() - next) { next = all.size(); return S_FALSE; } next += count; return S_OK; }
    HRESULT Reset() override { next = 0; return S_OK; }
    HRESULT Clone(E **out) override { if (!out) return E_POINTER; *out = new Copies(all, next); return S_OK; }
    HRESULT GetCount(ULONG *count) override { if (!count) return E_POINTER; *count = ULONG(all.size()); return S_OK; }
};

class CopyError final : public Object<IBackgroundCopyError> {
    Job j;
public:
    explicit CopyError(Job j) : j(std::move(j)) {}
    HRESULT GetError(int32_t *context, HRESULT *code) override { if (!context || !code) return E_POINTER; *context = j.context; *code = j.error; return S_OK; }
    HRESULT GetFile(IBackgroundCopyFile **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if ((j.context != LOCAL_FILE && j.context != REMOTE_FILE) || j.error_file < 0 || size_t(j.error_file) >= j.files.size()) return NO_FILE;
        *out = new CopyFile(j.id, size_t(j.error_file), j.files[size_t(j.error_file)]);
        return S_OK;
    }
    HRESULT GetErrorDescription(DWORD, mbi::out<WCHAR *> out) override { return give_task(out, description(j.error)); }
    HRESULT GetErrorContextDescription(DWORD, mbi::out<WCHAR *> out) override {
        static const char16_t *const texts[] = { u"There was no error.", u"Where the error happened isn't known.", u"The error happened in the queue of the jobs.", u"The error happened while the program was notified.",
            u"The error happened while the local file was used.", u"The error happened while the remote file was used.", u"The error happened in the network connection.", u"The error happened in the server's program." };
        return give_task(out, std::u16string(texts[j.context & 7]) + u"\r\n");
    }
    HRESULT GetProtocol(mbi::out<WCHAR *> out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (j.context != REMOTE_FILE && j.context != TRANSPORT) return NO_PROTOCOL;
        auto &u = j.files[size_t(std::max(j.error_file, 0))].remote;
        return give_task(out, lower(u).starts_with(u"https") ? u"https" : u"http");
    }
};

static bool reaches(const std::u16string &url) { auto u = lower(url); return (u.starts_with(u"http://") && u.size() > 7) || (u.starts_with(u"https://") && u.size() > 8); }

class CopyJob final : public Object<IBackgroundCopyJob4, IBackgroundCopyJobHttpOptions> {
    GUID id;
    Job last;
    HRESULT look(const std::function<HRESULT(const Job &)> &what) {
        HRESULT r = with(id, false, [&](Job &j) { last = j; return S_OK; });
        if (r < 0) { int32_t state; if (!ended(id, &state)) return NOT_FOUND; last.state = state; }
        return what(last);
    }
    HRESULT change(const std::function<HRESULT(Job &)> &what) {
        if (ended(id)) return INVALID_STATE;
        HRESULT r = with(id, true, [&](Job &j) { HRESULT e = what(j); if (e >= 0) { j.modified = file_time(); last = j; } return e; });
        if (r >= 0) wake();
        return r;
    }
    HRESULT add(Job &j, const WCHAR *remote, const WCHAR *local, std::vector<BG_FILE_RANGE> ranges = {}) {
        if (!remote || !local) return E_INVALIDARG;
        File f;
        f.remote = remote;
        f.local = local;
        if (f.remote.size() > 2200 || f.local.size() > 260) return E_INVALIDARG;
        bool full = (f.local.size() > 3 && f.local[1] == ':' && (f.local[2] == '\\' || f.local[2] == '/')) || f.local.starts_with(u"\\\\");
        if (!full || !reaches(f.remote)) return E_INVALIDARG;
        char name[24];
        snprintf(name, sizeof name, "BIT%04X.tmp", arc4random() & 0xFFFF);
        size_t slash = f.local.find_last_of(u"\\/");
        f.temporary = f.local.substr(0, slash + 1) + widen(name);
        f.ranges = std::move(ranges);
        j.files.push_back(f);
        // More files for a job that was done make it one that isn't.
        if (j.state == TRANSFERRED) j.state = QUEUED;
        return S_OK;
    }
    void drop(const Job &j, bool all) { for (auto &f : j.files) if (all || !f.complete) delete_file(f.temporary); }
    void end(int32_t state) {
        { std::lock_guard g(ends_lock); ends()[key(id)] = state; }
        remove(id);
        set_credentials(id, u"", u"");
        Listener gone;
        std::lock_guard g(listeners_lock);
        auto at = listeners().find(key(id));
        if (at != listeners().end()) { gone = std::move(at->second); listeners().erase(at); }
        wake();
    }
public:
    explicit CopyJob(Job j) : id(j.id), last(std::move(j)) {}
    HRESULT AddFileSet(ULONG count, mbi::in<BG_FILE_INFO, mbi::times(1)> files) override {
        if (!count || !files) return E_INVALIDARG;
        return change([&](Job &j) { if (j.type) return E_INVALIDARG; for (ULONG i = 0; i < count; i++) { HRESULT r = add(j, files[i].RemoteName, files[i].LocalName); if (r < 0) return r; } return S_OK; });
    }
    HRESULT AddFile(const WCHAR *remote, const WCHAR *local) override { return change([&](Job &j) { return add(j, remote, local); }); }
    HRESULT AddFileWithRanges(const WCHAR *remote, const WCHAR *local, DWORD count, const BG_FILE_RANGE *ranges) override {
        if (!count || !ranges) return E_INVALIDARG;
        std::vector<BG_FILE_RANGE> all(ranges, ranges + count), sorted = all;
        std::sort(sorted.begin(), sorted.end(), [](auto &a, auto &b) { return a.InitialOffset < b.InitialOffset; });
        for (size_t i = 0; i < sorted.size(); i++) {
            if (!sorted[i].Length) return INVALID_RANGE;
            if (i && (sorted[i - 1].Length == SIZE_UNKNOWN || sorted[i - 1].InitialOffset + sorted[i - 1].Length > sorted[i].InitialOffset)) return hr(0x8020002C);
        }
        return change([&](Job &j) { return add(j, remote, local, all); });
    }
    HRESULT EnumFiles(IEnumBackgroundCopyFiles **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        return look([&](const Job &j) {
            std::vector<Ref<IBackgroundCopyFile>> all;
            for (size_t i = 0; i < j.files.size(); i++) all.push_back(Ref<IBackgroundCopyFile>(new CopyFile(id, i, j.files[i])));
            *out = new Copies<IEnumBackgroundCopyFiles, IBackgroundCopyFile>(std::move(all));
            return S_OK;
        });
    }
    HRESULT Suspend() override { return change([](Job &j) { j.state = SUSPENDED; return S_OK; }); }
    HRESULT Resume() override {
        return change([](Job &j) {
            if (j.files.empty()) return EMPTY;
            bool all = std::all_of(j.files.begin(), j.files.end(), [](const File &f) { return f.complete; });
            if (j.state == SUSPENDED || j.state == ERROR || j.state == TRANSIENT_ERROR) { j.state = all ? TRANSFERRED : QUEUED; j.context = j.error = 0; j.error_file = -1; j.progress_at = 0; j.told = false; }
            return S_OK;
        });
    }
    HRESULT Cancel() override {
        Job was;
        HRESULT r = change([&](Job &j) { was = j; j.state = SUSPENDED; return S_OK; });
        if (r < 0) return r;
        end(CANCELLED);
        drop(was, true);
        return S_OK;
    }
    HRESULT Complete() override {
        Job was;
        bool all = true;
        HRESULT r = change([&](Job &j) { was = j; if (j.state != TRANSFERRED) j.state = SUSPENDED; return S_OK; });
        if (r < 0) return r;
        for (auto &f : was.files) {
            if (!f.complete) { all = false; continue; }
            DWORD e = move_file(f.temporary, f.local);
            if (e) return hr(0x80070000 | e);
        }
        end(ACKNOWLEDGED);
        drop(was, false);
        return all ? S_OK : PARTIAL_COMPLETE;
    }
    HRESULT GetId(GUID *out) override { if (!out) return E_POINTER; *out = id; return S_OK; }
    HRESULT GetType(int32_t *type) override { if (!type) return E_POINTER; *type = last.type; return S_OK; }
    HRESULT GetProgress(BG_JOB_PROGRESS *out) override {
        if (!out) return E_POINTER;
        return look([&](const Job &j) {
            *out = { 0, 0, ULONG(j.files.size()), 0 };
            for (auto &f : j.files) {
                if (f.total == SIZE_UNKNOWN) out->BytesTotal = SIZE_UNKNOWN; else if (out->BytesTotal != SIZE_UNKNOWN) out->BytesTotal += f.total;
                out->BytesTransferred += f.done;
                out->FilesTransferred += f.complete;
            }
            return S_OK;
        });
    }
    HRESULT GetTimes(BG_JOB_TIMES *out) override {
        if (!out) return E_POINTER;
        auto time = [](uint64_t t) { return FILETIME{ DWORD(t), DWORD(t >> 32) }; };
        return look([&](const Job &j) { *out = { time(j.created), time(j.modified), time(j.transferred) }; return S_OK; });
    }
    HRESULT GetState(int32_t *state) override { if (!state) return E_POINTER; return look([&](const Job &j) { *state = j.state; return S_OK; }); }
    HRESULT GetError(IBackgroundCopyError **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        return look([&](const Job &j) { if (j.state != ERROR && j.state != TRANSIENT_ERROR) return NO_ERROR_INFORMATION; *out = new CopyError(j); return S_OK; });
    }
    HRESULT GetOwner(mbi::out<WCHAR *> out) override { return give_task(out, last.owner); }
    HRESULT SetDisplayName(const WCHAR *name) override { if (!name) return E_INVALIDARG; if (text_of(name).size() > 256) return TOO_LONG; return change([&](Job &j) { j.name = name; return S_OK; }); }
    HRESULT GetDisplayName(mbi::out<WCHAR *> out) override { return look([&](const Job &j) { return give_task(out, j.name); }); }
    HRESULT SetDescription(const WCHAR *text) override { if (!text) return E_INVALIDARG; if (text_of(text).size() > 1024) return TOO_LONG; return change([&](Job &j) { j.description = text; return S_OK; }); }
    HRESULT GetDescription(mbi::out<WCHAR *> out) override { return look([&](const Job &j) { return give_task(out, j.description); }); }
    HRESULT SetPriority(int32_t p) override { if (p < 0 || p > 3) return E_INVALIDARG; return change([&](Job &j) { j.priority = p; return S_OK; }); }
    HRESULT GetPriority(int32_t *p) override { if (!p) return E_POINTER; return look([&](const Job &j) { *p = j.priority; return S_OK; }); }
    HRESULT SetNotifyFlags(ULONG flags) override { if (flags & ~0x3Fu) return E_INVALIDARG; return change([&](Job &j) { j.notify = flags; return S_OK; }); }
    HRESULT GetNotifyFlags(ULONG *flags) override { if (!flags) return E_POINTER; return look([&](const Job &j) { *flags = j.notify; return S_OK; }); }
    HRESULT SetNotifyInterface(IUnknown *given) override {
        if (ended(id)) return INVALID_STATE;
        Listener was, now;
        if (given) {
            IBackgroundCopyCallback *c = nullptr;
            HRESULT r = given->QueryInterface(mbi::iid<IBackgroundCopyCallback>, { reinterpret_cast<void **>(&c) });
            if (r < 0 || !c) return r < 0 ? r : E_NOINTERFACE;
            now.callback = Ref<IBackgroundCopyCallback>(c);
            now.given = Ref<IUnknown>::share(given);
        }
        {
            std::lock_guard g(listeners_lock);
            auto &place = listeners()[key(id)];
            was = std::move(place);
            place = Listener();
            if (given) { place = now; place.modified = last.modified; } else listeners().erase(key(id));
        }
        wake();
        return S_OK;
    }
    HRESULT GetNotifyInterface(IUnknown **out) override {
        if (!out) return E_POINTER;
        std::lock_guard g(listeners_lock);
        auto at = listeners().find(key(id));
        *out = at == listeners().end() ? nullptr : Ref<IUnknown>(at->second.given).give();
        return S_OK;
    }
    HRESULT SetMinimumRetryDelay(ULONG s) override { return change([&](Job &j) { j.retry_delay = std::max(s, 5u); return S_OK; }); }
    HRESULT GetMinimumRetryDelay(ULONG *s) override { if (!s) return E_POINTER; return look([&](const Job &j) { *s = j.retry_delay; return S_OK; }); }
    HRESULT SetNoProgressTimeout(ULONG s) override { return change([&](Job &j) { j.no_progress = s; return S_OK; }); }
    HRESULT GetNoProgressTimeout(ULONG *s) override { if (!s) return E_POINTER; return look([&](const Job &j) { *s = j.no_progress; return S_OK; }); }
    HRESULT GetErrorCount(ULONG *n) override { if (!n) return E_POINTER; return look([&](const Job &j) { *n = j.errors; return S_OK; }); }
    HRESULT SetProxySettings(int32_t usage, const WCHAR *list, const WCHAR *bypass) override {
        if (usage < 0 || usage > 3 || (usage == 2) != (list && *list)) return E_INVALIDARG;
        return change([&](Job &j) { j.proxy_usage = usage; j.proxy = text_of(list); j.bypass = text_of(bypass); return S_OK; });
    }
    HRESULT GetProxySettings(int32_t *usage, mbi::out<WCHAR *> list, mbi::out<WCHAR *> bypass) override {
        if (!usage || !list || !bypass) return E_POINTER;
        return look([&](const Job &j) {
            *usage = j.proxy_usage;
            *list = j.proxy.empty() ? nullptr : task_text(j.proxy);
            *bypass = j.bypass.empty() ? nullptr : task_text(j.bypass);
            return S_OK;
        });
    }
    HRESULT TakeOwnership() override { return change([](Job &j) { j.owner = user_sid(); return S_OK; }); }
    HRESULT SetNotifyCmdLine(const WCHAR *program, const WCHAR *parameters) override {
        if (!program && parameters && *parameters) return E_INVALIDARG;
        return change([&](Job &j) { j.command = text_of(program); j.parameters = text_of(parameters); return S_OK; });
    }
    HRESULT GetNotifyCmdLine(mbi::out<WCHAR *> program, mbi::out<WCHAR *> parameters) override {
        if (!program || !parameters) return E_POINTER;
        return look([&](const Job &j) { *program = j.command.empty() ? nullptr : task_text(j.command); *parameters = j.parameters.empty() ? nullptr : task_text(j.parameters); return S_OK; });
    }
    // Replies belong to uploads.
    HRESULT GetReplyProgress(BG_JOB_REPLY_PROGRESS *) override { return E_NOTIMPL; }
    HRESULT GetReplyData(mbi::out<BYTE *> data, uint64_t *size) override { if (data) *data = nullptr; if (size) *size = 0; return E_NOTIMPL; }
    HRESULT SetReplyFileName(const WCHAR *) override { return E_NOTIMPL; }
    HRESULT GetReplyFileName(mbi::out<WCHAR *> out) override { if (out) *out = nullptr; return E_NOTIMPL; }
    HRESULT SetCredentials(mbi::in<BG_AUTH_CREDENTIALS> c) override {
        if (!c) return E_POINTER;
        if (c->Target != 1 && c->Target != 2) return BAD_TARGET;
        if (c->Scheme < 1 || c->Scheme > 5) return BAD_SCHEME;
        if (c->Target == 1) set_credentials(id, text_of(c->UserName), text_of(c->Password));
        return change([](Job &) { return S_OK; });
    }
    HRESULT RemoveCredentials(int32_t target, int32_t scheme) override {
        if (target != 1 && target != 2) return BAD_TARGET;
        if (scheme < 1 || scheme > 5) return BAD_SCHEME;
        if (target == 1) set_credentials(id, u"", u"");
        return S_OK;
    }
    HRESULT ReplaceRemotePrefix(const WCHAR *before, const WCHAR *after) override {
        if (!before || !after) return E_INVALIDARG;
        std::u16string b = before;
        return change([&](Job &j) {
            bool any = false;
            for (auto &f : j.files) if (same(f.remote.substr(0, b.size()), b)) { f.remote = after + f.remote.substr(b.size()); f.mark.clear(); any = true; }
            return any ? S_OK : S_FALSE;
        });
    }
    HRESULT SetFileACLFlags(DWORD flags) override { if (flags & ~15u) return E_INVALIDARG; return change([&](Job &j) { j.acl = flags; return S_OK; }); }
    HRESULT GetFileACLFlags(DWORD *flags) override { if (!flags) return E_POINTER; return look([&](const Job &j) { *flags = j.acl; return S_OK; }); }
    HRESULT SetPeerCachingFlags(DWORD flags) override { if (flags & ~3u) return E_INVALIDARG; return change([&](Job &j) { j.peers = flags; return S_OK; }); }
    HRESULT GetPeerCachingFlags(DWORD *flags) override { if (!flags) return E_POINTER; return look([&](const Job &j) { *flags = j.peers; return S_OK; }); }
    HRESULT GetOwnerIntegrityLevel(ULONG *level) override { if (!level) return E_POINTER; *level = 0x2000; return S_OK; }      // medium
    HRESULT GetOwnerElevationState(BOOL *elevated) override { if (!elevated) return E_POINTER; *elevated = 0; return S_OK; }
    HRESULT SetMaximumDownloadTime(ULONG s) override { return change([&](Job &j) { j.most_time = s; return S_OK; }); }
    HRESULT GetMaximumDownloadTime(ULONG *s) override { if (!s) return E_POINTER; return look([&](const Job &j) { *s = j.most_time; return S_OK; }); }
    // IBackgroundCopyJobHttpOptions.
    HRESULT SetClientCertificateByID(int32_t, const WCHAR *, const BYTE *) override { return E_NOTIMPL; }
    HRESULT SetClientCertificateByName(int32_t, const WCHAR *, const WCHAR *) override { return E_NOTIMPL; }
    HRESULT RemoveClientCertificate() override { return S_FALSE; }
    HRESULT GetClientCertificate(int32_t *, mbi::out<WCHAR *> store, mbi::out<BYTE *> hash, mbi::out<WCHAR *> subject) override {
        if (store) *store = nullptr;
        if (hash) *hash = nullptr;
        if (subject) *subject = nullptr;
        return hr(0x80200020);
    }
    HRESULT SetCustomHeaders(const WCHAR *headers) override { return change([&](Job &j) { if (j.state != SUSPENDED && j.state != ERROR) return INVALID_STATE; j.headers = text_of(headers); return S_OK; }); }
    HRESULT GetCustomHeaders(mbi::out<WCHAR *> headers) override {
        if (!headers) return E_POINTER;
        return look([&](const Job &j) { if (j.headers.empty()) { *headers = nullptr; return S_FALSE; } return give_task(headers, j.headers); });
    }
    HRESULT SetSecurityFlags(ULONG flags) override { return change([&](Job &j) { j.security = flags; return S_OK; }); }
    HRESULT GetSecurityFlags(ULONG *flags) override { if (!flags) return E_POINTER; return look([&](const Job &j) { *flags = j.security; return S_OK; }); }
};

// Tells this process's callbacks what became of their jobs. On the queue's thread.
void bits::notify(const std::vector<Job> &all) {
    for (auto &j : all) {
        Ref<IBackgroundCopyCallback> callback;
        bool changed, ended_now, unseen;
        std::vector<size_t> files;
        {
            std::lock_guard g(listeners_lock);
            auto at = listeners().find(::key(j.id));
            if (at == listeners().end()) continue;
            Listener &l = at->second;
            changed = l.state != -1 && (l.state != j.state || l.modified != j.modified);
            ended_now = (l.state != j.state || (l.again && file_time() >= l.again)) && (j.state == TRANSFERRED || j.state == ERROR);
            // It ran and ended since the last look: its changes on the way are told first.
            unseen = ended_now && l.state != -1 && l.state != j.state && l.state != CONNECTING && l.state != TRANSFERRING;
            l.files.resize(j.files.size());
            for (size_t i = 0; i < j.files.size(); i++) if (j.files[i].complete && !l.files[i]) { l.files[i] = true; files.push_back(i); }
            l.state = j.state;
            l.modified = j.modified;
            l.again = 0;
            callback = l.callback;
        }
        if (j.notify & 4 || leaving) continue;                      // BG_NOTIFY_DISABLE
        Ref<IBackgroundCopyJob> job(new CopyJob(j));
        if (j.notify & 16 && !files.empty()) {                      // BG_NOTIFY_FILE_TRANSFERRED
            IBackgroundCopyCallback2 *two = nullptr;
            if (callback->QueryInterface(mbi::iid<IBackgroundCopyCallback2>, { reinterpret_cast<void **>(&two) }) >= 0 && two) {
                Ref<IBackgroundCopyCallback2> hold(two);
                for (size_t i : files) { Ref<IBackgroundCopyFile> f(new CopyFile(j.id, i, j.files[i])); two->FileTransferred(job.get(), f.get()); }
            }
        }
        HRESULT r = S_OK;
        if (unseen && j.notify & 8) callback->JobModification(job.get(), 0);
        if (ended_now && j.state == TRANSFERRED && j.notify & 1) r = callback->JobTransferred(job.get());
        else if (ended_now && j.state == ERROR && j.notify & 2) { Ref<IBackgroundCopyError> e(new CopyError(j)); r = callback->JobError(job.get(), e.get()); }
        else if (changed && j.notify & 8) callback->JobModification(job.get(), 0);
        if (r < 0) {                                                // a program that failed is asked again
            std::lock_guard g(listeners_lock);
            auto at = listeners().find(::key(j.id));
            if (at != listeners().end()) at->second.again = file_time() + 50000000;
        }
    }
}

class CopyManager final : public Object<IBackgroundCopyManager> {
public:
    HRESULT CreateJob(const WCHAR *name, int32_t type, GUID *id, IBackgroundCopyJob **out) override {
        if (!name || !id || !out) return E_INVALIDARG;
        *out = nullptr;
        if (text_of(name).size() > 256) return TOO_LONG;
        if (type < 0 || type > 2) return E_NOTIMPL;
        if (type) return E_NOTIMPL;                                 // uploads
        Job j;
        arc4random_buf(&j.id, 16);
        j.id.c = uint16_t((j.id.c & 0x0FFF) | 0x4000);
        j.id.d[0] = uint8_t((j.id.d[0] & 0x3F) | 0x80);
        j.name = name;
        j.owner = user_sid();
        j.created = j.modified = j.order = file_time();
        if (!bits::add(j)) return E_ACCESSDENIED;
        *id = j.id;
        *out = new CopyJob(j);
        return S_OK;
    }
    HRESULT GetJob(const GUID *id, IBackgroundCopyJob **out) override {
        if (!id || !out) return E_INVALIDARG;
        *out = nullptr;
        return with(*id, false, [&](Job &j) { *out = new CopyJob(j); return S_OK; });
    }
    HRESULT EnumJobs(DWORD, IEnumBackgroundCopyJobs **out) override {
        if (!out) return E_POINTER;
        std::vector<Ref<IBackgroundCopyJob>> all;
        for (auto &j : jobs()) all.push_back(Ref<IBackgroundCopyJob>(new CopyJob(j)));
        *out = new Copies<IEnumBackgroundCopyJobs, IBackgroundCopyJob>(std::move(all));
        return S_OK;
    }
    HRESULT GetErrorDescription(HRESULT code, DWORD, mbi::out<WCHAR *> out) override { return give_task(out, description(code)); }
};

HRESULT bits_class(const GUID &clsid, const GUID &iid, mbi::any out) {
    // BackgroundCopyManager's own class and those of the later versions, which are the same here.
    static const GUID known[] = {
        mbi::guid_of("4991D34B-80A1-4291-83B6-3328366B9097"), mbi::guid_of("F087771F-D74F-4C1A-BB8A-E16ACA9124EA"), mbi::guid_of("6D18AD12-BDE3-4393-B311-099C346E6DF9"),
        mbi::guid_of("03CA98D6-FF5D-49B8-ABC6-03DD84127020"), mbi::guid_of("659CDEA7-489E-11D9-A9CD-000D56965251"), mbi::guid_of("BB6DF56B-CACE-11DC-9992-0019B93A3A84"),
        mbi::guid_of("1ECCA34C-E88A-44E3-8D6A-8921BDE9E452"), mbi::guid_of("4BD3E4E1-7BD4-4A2B-9964-496400DE5193"), mbi::guid_of("4575438F-A6C8-4976-B0FE-2F26B80D959E"),
        mbi::guid_of("5FD42AD5-C04E-4D36-ADC7-E08FF15737AD"),
    };
    if (std::find(std::begin(known), std::end(known), clsid) == std::end(known)) return CLASS_E_CLASSNOTAVAILABLE;
    return answer(new Factory([](const GUID &i, mbi::any o) { begin(); return answer(new CopyManager, i, o); }), iid, out);
}
std::vector<mbi_interface> bits_interfaces() {
    return { mbi::interface<IBackgroundCopyManager>, mbi::interface<IBackgroundCopyJob>, mbi::interface<IBackgroundCopyJob2>, mbi::interface<IBackgroundCopyJob3>, mbi::interface<IBackgroundCopyJob4>, mbi::interface<IBackgroundCopyJobHttpOptions>,
        mbi::interface<IEnumBackgroundCopyJobs>, mbi::interface<IBackgroundCopyFile>, mbi::interface<IBackgroundCopyFile2>, mbi::interface<IBackgroundCopyFile3>, mbi::interface<IEnumBackgroundCopyFiles>, mbi::interface<IBackgroundCopyError>,
        mbi::interface<IBackgroundCopyCallback>, mbi::interface<IBackgroundCopyCallback2> };
}
std::vector<mbi_structure> bits_structures() { return { mbi::structure<BG_FILE_INFO>, mbi::structure<BG_AUTH_CREDENTIALS> }; }
