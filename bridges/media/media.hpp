// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What the files of the bridge have of each other.
#pragma once
#include "kit.hpp"
#include "player.hpp"

constexpr HRESULT MF_E_INVALID_WORKQUEUE = hr(0xC00D36FF);

// The class objects of all the bridge's DLLs, for DllGetClassObject.
struct Class { GUID id; HRESULT (*make)(const GUID &iid, mbi::any out); };

IMFByteStream *new_byte_stream(std::shared_ptr<media::Bytes> bytes);
// A path of the program's from a URL of a file or a path; empty for another scheme.
std::u16string path_of(const WCHAR *url);

HRESULT make_read_write(const GUID &iid, mbi::any out);
HRESULT make_engine_factory(const GUID &iid, mbi::any out);
std::vector<Class> transform_classes(), show_classes(), device_classes();
Ref<IMFSample> packed_sample(const AVPacket *p);
extern const std::vector<mbi_export> platform_exports, source_exports, reader_exports, transform_exports, session_exports, play_exports, show_exports;

// The player's lines for a source: which tracks a program chose of it goes by the ids of its streams.
int track_of(IMFMediaSource *source, IMFStreamDescriptor *stream);
// The first track of a kind that there is a decoder for, or -1; `error` says when there was one without.
int first_track(const media::Feed &f, bool video, HRESULT &error);
// The bridge's decoder for a compressed type as a transform, if it has one.
IMFTransform *decoder_for(IMFMediaType *type);
