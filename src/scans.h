// Photo-scanned surfaces from the textures folder, mixed into the painted ones.
#pragma once
#include "core.h"
#include <string>

struct Jpeg { int w = 0, h = 0; std::vector<uint8_t> rgb; };
bool readJpeg(const std::string& file, Jpeg& out);  // plain (baseline) files only

struct ScanUse {
    const char* name = nullptr;
    int times = 1;        // how often the photo fits across a tile
    bool swap = false;    // true: the photo replaces the paint. false: it only adds its grain
    float grain = 1;      // strength of the photo's light and dark
    float slope = 1;      // strength of its bumps
    float relief = 0;     // height of its relief in steps of 1/512 tile (swap only)
    float hue = 0.5f;     // 0: colours of the photo, 1: colours of the paint
    float light = 1;      // brightness compared to the paint
    bool loose = false;   // no pattern: hide the repeats by mixing two shifted copies
    int cells = 0;        // a photo of this many by this many floor tiles: lay them in a new order
    bool turn = false;    // turn the photo a quarter, for grain that runs upright
};
struct ScanDot { vec3 c; float dx = 0, dy = 0, h = 0, ao = 1, r = 0.8f, m = 0; };
struct Scan { ScanUse use; int size = 0; std::vector<ScanDot> p; vec3 mean; float lum = 1, rough = 0.8f; };

void scanFolder(const std::string& dir);  // call before the textures are made
bool loadScan(int tex, int size, Scan& out);
bool scanned(int tex);  // is there a photo for this surface
