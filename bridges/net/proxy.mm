// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Proxies: the Mac's own settings and scripts by CFNetwork, and lists as programs give them.
#import <CFNetwork/CFNetwork.h>
#import <Foundation/Foundation.h>
#include <arpa/inet.h>
// Objective-C has a BOOL of its own.
#define BOOL WindowsBOOL
#include "net.hpp"
#undef BOOL

namespace net {

static NSURL *url_of(const Url &u) { return [NSURL URLWithString:@(u.text().c_str())] ?: [NSURL URLWithString:@((u.scheme + "://" + u.authority() + "/").c_str())]; }

// A script's answer comes through a run loop, here one of this thread alone.
static NSArray *script_proxies(NSURL *script, NSURL *url, bool &good) {
    struct Wait { NSArray *list; bool done, good; } w = { nil, false, false };
    CFStreamClientContext context = { 0, &w, nullptr, nullptr, nullptr };
    CFRunLoopSourceRef source = CFNetworkExecuteProxyAutoConfigurationURL((__bridge CFURLRef)script, (__bridge CFURLRef)url, [](void *p, CFArrayRef list, CFErrorRef e) {
        auto *wait = static_cast<Wait *>(p);
        wait->done = true;
        wait->good = list && !e;
        if (wait->good) wait->list = [(__bridge NSArray *)list copy];
        CFRunLoopStop(CFRunLoopGetCurrent());
    }, &context);
    if (!source) { good = false; return nil; }
    CFStringRef mode = CFSTR("mast.proxy");
    CFRunLoopAddSource(CFRunLoopGetCurrent(), source, mode);
    auto end = CFAbsoluteTimeGetCurrent() + 30;
    while (!w.done && CFAbsoluteTimeGetCurrent() < end) CFRunLoopRunInMode(mode, 1, true);
    CFRunLoopSourceInvalidate(source);
    CFRelease(source);
    good = w.good;
    return w.list;
}
static bool add(NSArray *list, NSURL *url, std::vector<Hop> &out, bool scripts) {
    for (NSDictionary *p in list) {
        NSString *kind = p[(__bridge id)kCFProxyTypeKey];
        auto host = std::string([p[(__bridge id)kCFProxyHostNameKey] UTF8String] ?: "");
        auto port = static_cast<uint16_t>([p[(__bridge id)kCFProxyPortNumberKey] intValue]);
        if ([kind isEqual:(__bridge id)kCFProxyTypeHTTP] || [kind isEqual:(__bridge id)kCFProxyTypeHTTPS]) out.push_back({ Hop::http, host, port ? port : uint16_t(80) });
        else if ([kind isEqual:(__bridge id)kCFProxyTypeSOCKS]) out.push_back({ Hop::socks, host, port ? port : uint16_t(1080) });
        else if ([kind isEqual:(__bridge id)kCFProxyTypeNone]) out.push_back({});
        else if ([kind isEqual:(__bridge id)kCFProxyTypeAutoConfigurationURL] && scripts) {
            bool good = false;
            NSArray *more = script_proxies(p[(__bridge id)kCFProxyAutoConfigurationURLKey], url, good);
            if (!good) return false;
            add(more, url, out, false);
        }
    }
    return true;
}
DWORD run_proxy_script(const std::string &script, const Url &url, std::vector<Hop> &out) {
    @autoreleasepool {
        NSURL *at = [NSURL URLWithString:@(script.c_str())];
        if (!at) return INVALID_URL;
        bool good = false;
        NSArray *list = script_proxies(at, url_of(url), good);
        if (!good) return NO_PROXY_SCRIPT;
        add(list, url_of(url), out, false);
        return OK;
    }
}

// "http=a:1;https=b:2;socks=c:3", "a:1" for all, "http://a:1"; the parts between semicolons or blanks.
static std::vector<Hop> named(const std::string &servers, const Url &url) {
    std::vector<Hop> own, all, socks, others;
    for (auto &part : split(servers, "; \t\r\n")) {
        auto text = part;
        std::string kind;
        size_t eq = text.find('=');
        if (eq != std::string::npos) { kind = lower(text.substr(0, eq)); text = text.substr(eq + 1); }
        Hop h{ Hop::http, "", 80 };
        size_t s = text.find("://");
        if (s != std::string::npos) { if (lower(text.substr(0, s)).starts_with("socks")) h.kind = Hop::socks; text = text.substr(s + 3); }
        if (kind == "socks") h.kind = Hop::socks;
        if (h.kind == Hop::socks) h.port = 1080;
        text = text.substr(0, text.find('/'));
        size_t c = text.rfind(':');
        if (c != std::string::npos && text.find(']', c) == std::string::npos) { h.port = static_cast<uint16_t>(atoi(text.c_str() + c + 1)); text = text.substr(0, c); }
        if (text.size() > 2 && text[0] == '[') text = text.substr(1, text.size() - 2);
        h.host = text;
        if (h.host.empty()) continue;
        (kind.empty() ? all : kind == "socks" ? socks : kind == url.scheme ? own : others).push_back(h);
    }
    return !own.empty() ? own : !all.empty() ? all : socks;
}
static bool bypassed(const std::string &list, const Url &url) {
    auto name = lower(url.host);
    for (auto &p : split(list, "; \t\r\n")) {
        auto one = lower(p);
        if (one == "<local>") { if (name.find('.') == std::string::npos && name.find(':') == std::string::npos) return true; continue; }
        if (one == "<-loopback>") continue;
        size_t s = one.find("://");
        if (s != std::string::npos) { if (one.substr(0, s) != url.scheme) continue; one = one.substr(s + 3); }
        if (matches(one, name) || matches(one, name + ":" + std::to_string(url.port))) return true;
    }
    return false;
}
std::vector<Hop> hops(const ProxyChoice &c, const Url &url) {
    std::vector<Hop> out;
    if (c.how == ProxyChoice::named) { if (!bypassed(c.bypass, url)) out = named(c.servers, url); }
    else if (c.how == ProxyChoice::system) @autoreleasepool {
        if (NSDictionary *settings = CFBridgingRelease(CFNetworkCopySystemProxySettings())) {
            NSURL *u = url_of(url);
            if (u) add(CFBridgingRelease(CFNetworkCopyProxiesForURL((__bridge CFURLRef)u, (__bridge CFDictionaryRef)settings)), u, out, true);
        }
    }
    if (out.empty()) out.push_back({});
    return out;
}

SystemProxy system_proxy() {
    SystemProxy p;
    @autoreleasepool {
        NSDictionary *s = CFBridgingRelease(CFNetworkCopySystemProxySettings());
        auto on = [&](NSString *k) { return [s[k] intValue] != 0; };
        // The keys of kinds that iOS doesn't have are only in SystemConfiguration's names.
        p.detect = on(@"ProxyAutoDiscoveryEnable");
        if (on(@"ProxyAutoConfigEnable")) p.script = [s[@"ProxyAutoConfigURLString"] UTF8String] ?: "";
        auto one = [&](NSString *kind, const char *name) {
            if (!on([kind stringByAppendingString:@"Enable"])) return;
            NSString *h = s[[kind stringByAppendingString:@"Proxy"]];
            int port = [s[[kind stringByAppendingString:@"Port"]] intValue];
            if (h.length) p.servers += (p.servers.empty() ? "" : ";") + std::string(name) + "=" + h.UTF8String + (port ? ":" + std::to_string(port) : "");
        };
        one(@"HTTP", "http");
        one(@"HTTPS", "https");
        one(@"SOCKS", "socks");
        if (!p.servers.empty()) {
            for (NSString *e in s[@"ExceptionsList"]) p.bypass += (p.bypass.empty() ? "" : ";") + std::string(e.UTF8String);
            if (on(@"ExcludeSimpleHostnames")) p.bypass += p.bypass.empty() ? "<local>" : ";<local>";
        }
    }
    return p;
}

} // namespace net
