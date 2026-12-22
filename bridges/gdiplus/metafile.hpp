// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Metafiles: their records as [MS-WMF], [MS-EMF] and [MS-EMFPLUS] have them. emfplus.cpp plays EMF+, emf.cpp the records
// of GDI's that EMF and WMF have, record.cpp writes, and metafile.cpp has the files and the flat API.
#pragma once
#include "bytes.hpp"

enum : INT { TypeInvalid, TypeWmf, TypePlaceable, TypeEmf, TypePlusOnly, TypeDual };
enum : uint32_t { PlusMark = 0x2B464D45, EmfComment = 70 };     // "EMF+"

Status container(Graphics *g, const RectF *to, const RectF *from, INT unit, UINT *out);
Status restore(Graphics *g, UINT id);

// A bitmap or a metafile as an object of EMF+'s.
void write_image(Writer &w, Image &i, const ImageAttributes *a);
void write_brush(Writer &w, const Brush &b);
void write_pen(Writer &w, const Pen &p);
void write_font(Writer &w, const Font &f);
void write_format(Writer &w, const StringFormat &f);
std::shared_ptr<Brush> read_brush(Reader &r);
std::shared_ptr<Image> read_image(Reader &r);

// Plays records on a Graphics whose base leads from the metafile's pixels to the device.
struct PlusPlayer {
    Graphics &g;
    struct Slot { std::shared_ptr<Brush> brush; std::shared_ptr<Pen> pen; std::shared_ptr<Path> path; std::shared_ptr<Region> region; std::shared_ptr<Image> image; std::shared_ptr<Font> font; std::shared_ptr<StringFormat> format; std::shared_ptr<ImageAttributes> attributes; };
    std::array<Slot, 256> slots;
    std::map<uint32_t, UINT> kept;                      // the states' numbers in the file, and in the Graphics
    Bytes joined;                                       // of an object that goes on in the next record
    const ImageAttributes *change = nullptr;            // what the whole picture is drawn with
    bool gdi = false;                                   // whether GDI's records count, after GetDC
    explicit PlusPlayer(Graphics &g) : g(g) {}
    void play(uint16_t type, uint16_t flags, const uint8_t *data, size_t size);
private:
    void object(uint16_t flags, Reader &r);
    std::shared_ptr<Brush> brush(uint16_t flags, uint32_t v) const;
};

struct GdiPlayer {
    explicit GdiPlayer(Graphics &g);
    ~GdiPlayer();
    void emf(uint32_t type, const uint8_t *data, size_t size);      // `data` is after the type and the size
    void wmf(uint16_t function, const uint8_t *data, size_t size);
    void window(const RectF &r);                                    // what a WMF's window is unless it sets one
    void device(double x, double y, double mx, double my);          // pixels, and how many of them a millimeter has
    const ImageAttributes *change = nullptr;
private:
    struct Impl;
    std::unique_ptr<Impl> i;
};

// One record of a metafile, numbered as EmfPlusRecordType does.
struct Record { INT type; UINT flags; const BYTE *data; UINT size; };
// The records in order. Of a file with EMF+ those of GDI's come only where they count, after GetDC.
void each_record(const Metafile &f, const std::function<bool(const Record &)> &visit);
bool read_header(const Bytes &b, MetafileHeader &h);
// Begins a recording, of which `finish` makes the file.
std::shared_ptr<Recorder> new_recorder(Metafile &f, INT type, double dpi_x, double dpi_y, const INT (&device)[2], const INT (&micrometers)[2], std::optional<RectF> frame, const std::u16string &description);
void abandon(Recorder &r);              // its metafile goes
