// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// source NAME: a virtual MIDI source of the Mac's for tests/audio/run.sh, seen by no program that doesn't ask for its name.
// It is made at once, sends its messages when there is a file `go` in the folder, and goes when there is one `bye`, or after 40 seconds.
#include <CoreMIDI/MIDIServices.h>
#include <stdio.h>
#include <unistd.h>

static MIDIEndpointRef source;
static void send(ByteCount n, const UInt32 *words) {
    MIDIEventList list;
    MIDIEventPacket *p = MIDIEventListInit(&list, kMIDIProtocol_1_0);
    MIDIEventListAdd(&list, sizeof list, p, 0, n, words);
    MIDIReceivedEventList(source, &list);
    usleep(20000);
}
int main(int count, char **names) {
    MIDIClientRef client;
    if (count < 2) return 2;
    CFStringRef name = CFStringCreateWithCString(NULL, names[1], kCFStringEncodingUTF8);
    if (MIDIClientCreateWithBlock(CFSTR("Mast's test"), &client, NULL) || MIDISourceCreateWithProtocol(client, name, kMIDIProtocol_1_0, &source)) return 1;
    puts("there");
    fflush(stdout);
    for (int i = 0, sent = 0; i < 4000 && access("bye", F_OK); i++) {
        if (!sent && !access("go", F_OK)) {
            sent = 1;
            send(1, (UInt32[]){ 0x20903C64 });                      // a note, and its end
            send(1, (UInt32[]){ 0x20803C40 });
            send(1, (UInt32[]){ 0x20C10500 });                      // a program
            send(1, (UInt32[]){ 0x10FA0000 });                      // the system's start
            send(2, (UInt32[]){ 0x30047E7F, 0x06010000 });          // F0 7E 7F 06 01 F7
            send(2, (UInt32[]){ 0x30160102, 0x03040506 });          // a long one in two parts
            send(2, (UInt32[]){ 0x30330708, 0x09000000 });
        }
        usleep(10000);
    }
    MIDIEndpointDispose(source);
    MIDIClientDispose(client);
    return 0;
}
