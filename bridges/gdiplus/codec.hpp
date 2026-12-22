// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Image files: what one has in it, and writing one.
#pragma once
#include "bytes.hpp"

enum FileKind : int { FileBMP, FileJPEG, FileGIF, FileEMF, FileWMF, FileTIFF, FilePNG, FileICO, FileUnknown };
GUID raw_format(FileKind k);
constexpr GUID DIMENSION_TIME = mbi::guid_of("6AEDBD6D-3FB5-418A-83A6-7F45229DC872"), DIMENSION_RESOLUTION = mbi::guid_of("84236F7B-3BD3-428F-8DAB-4EA1439CA315"), DIMENSION_PAGE = mbi::guid_of("7462DC86-6180-4C7E-8E3F-EE7333A7A483");

struct Picture {
    FileKind kind;
    Bytes bytes;                        // as they are in the file
    GUID dimension = DIMENSION_PAGE;
    UINT frames = 1;
    std::mutex lock;                    // copies of an image share it, perhaps in other threads
    explicit Picture(FileKind k, Bytes b) : kind(k), bytes(std::move(b)) {}
    virtual ~Picture() = default;
    virtual std::unique_ptr<Bitmap> load(UINT frame) = 0;       // with its properties, or nothing
};
std::shared_ptr<Picture> open_gif(Bytes b), open_with_mac(FileKind k, Bytes b);
std::unique_ptr<Bitmap> read_png(const Bytes &b);
FileKind kind_of(const Bytes &b);

const Property *property(const Image &i, uint32_t id);
void set_property(Image &i, uint32_t id, uint16_t type, const void *value, size_t size);
bool read_exif(const uint8_t *p, size_t n, Image &to, size_t *thumbnail = nullptr);
Bytes write_exif(const Image &i);
uint32_t write_directory(Writer &w, const Image &i, int part);     // 1 Exif's own tags, 2 GPS': where it is, or 0 without any

struct EncoderParameter { GUID what; ULONG count, type; const void *value; };
struct EncoderParameters { UINT count; EncoderParameter at[1]; };
// The program's list has 28 bytes for each and 4 before the first in a 32-bit one, and 32 and 8 in another.
inline size_t parameters_size(size_t n) { return host->narrow ? 4 + 28 * n : 8 + 32 * n; }
inline EncoderParameter parameter_at(const EncoderParameters *p, size_t i) {
    EncoderParameter e{};
    memcpy(&e, reinterpret_cast<const uint8_t *>(p) + parameters_size(i), host->narrow ? 28 : 32);
    return e;
}
struct Options {
    int quality = 75, compression = 0, depth = 0, flag = 0;     // EncoderValue's numbers, 0 being none given
    std::vector<int> transforms;
    explicit Options(const EncoderParameters *p);
    Options() = default;
};
// A file that is being written, with one picture or more.
struct Encoding {
    FileKind kind;
    std::u16string file;
    Ref<IStream> stream;
    struct Page { std::shared_ptr<Bitmap> image; Options o; };
    std::vector<Page> pages;
    bool open = false;
    ~Encoding();
    Status finish();
};
bool encode(FileKind k, const std::vector<Encoding::Page> &pages, Bytes &out);
Bytes write_tiff(const std::vector<Encoding::Page> &pages);
