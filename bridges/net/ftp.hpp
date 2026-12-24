// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// FTP, from RFC 959 and 2428, for wininet.dll. As for exchanges the functions block, and `cancel` ends them.
//
// The data's connection is always this side's to open, whether the program asks for INTERNET_FLAG_PASSIVE or not, as a
// server seldom gets through to the Mac. It goes to the server itself, whatever address the server names.
#pragma once
#include "net.hpp"

namespace net {

enum : DWORD { NO_MORE_FILES = 18, SERVER_SAYS_NO = 12003, WRONG_USER = 12013, WRONG_PASSWORD = 12014, FTP_BUSY = 12110, FTP_DROPPED = 12111, FTP_NOT_PASSIVE = 12112 };

class Ftp {
public:
    struct File { std::string name; uint64_t size = 0; int64_t time = 0; bool folder = false; };
    Ftp(Events &events, Settings settings) : settings(std::move(settings)), events(events) {}
    ~Ftp();
    // The server's last answer, with its number, and what a function says of it: 0 or an error's.
    std::string text;
    int code = 0;

    DWORD open(const std::string &host, uint16_t port, const std::string &user, const std::string &pass);
    DWORD command(const std::string &line);
    // Sends a command that has data, by the bytes as they are or as text, and gives their connection.
    DWORD transfer(const std::string &line, bool as_text, std::shared_ptr<Wire> &data);
    DWORD read(Wire &data, void *to, DWORD n, DWORD *got, bool fill);
    DWORD done(Wire &data);                                     // after the data's end: the server's last word on them
    DWORD list(const std::string &what, std::vector<File> &out);
    uint64_t size_of(const std::string &name);                  // or UNKNOWN
    static constexpr uint64_t UNKNOWN = ~0ull;
    void cancel();
    void drop_data();                                           // ends what waits for the data alone

private:
    Settings settings;
    Events &events;
    std::mutex lock;                                            // of the two connections, for `cancel`
    std::shared_ptr<Wire> control, busy;
    bool stopped = false;
    char type = 0;                                              // that the server was told last
    DWORD answer();
    DWORD say(const std::string &line);
    DWORD judge() const { return code < 400 ? static_cast<DWORD>(OK) : SERVER_SAYS_NO; }
    std::shared_ptr<Wire> make(const std::string &host, uint16_t port);
};
// One line of a listing, in the way of Unix or of DOS. False if it isn't a file's. `now` is in the same local time.
bool list_line(const std::string &line, int64_t now, Ftp::File &out);
// With * and ?, whatever the case. *.* is all, as in DOS.
bool file_matches(const std::string &pattern, const std::string &name);

} // namespace net
