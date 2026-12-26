// Every texture in the game is painted by code at start-up.
#pragma once
#include "core.h"

enum Tex : int {
    T_ASPHALT, T_SIDEWALK, T_CONCRETE, T_CONCRETE_PANEL, T_CINDER, T_BRICK_RED, T_BRICK_TAN, T_BRICK_DARK,
    T_STUCCO, T_ROOF_GRAVEL, T_ROOF_TAR, T_METAL, T_METAL_DARK, T_CORRUGATED, T_CHROME, T_RUST, T_DIAMOND,
    T_WOOD_FLOOR, T_WOOD_PANEL, T_WOOD_PLANK, T_WOOD_DARK, T_CARPET_CINEMA, T_CARPET_ARCADE, T_CARPET_GREY, T_CARPET_HOTEL,
    T_CARPET_BLUE, T_TILE_CHECK, T_TILE_WHITE, T_TILE_SUBWAY, T_LINO, T_MARBLE, T_MARBLE_DARK, T_WALLPAPER, T_WALLPAPER2,
    T_PLASTER, T_CEILING, T_LIGHT_PANEL, T_LIGHT_WARM, T_FAC_BRICK, T_FAC_GLASS, T_FAC_DECO, T_FAC_CONCRETE, T_FAC_TAN,
    T_DOOR_WOOD, T_DOOR_METAL, T_DOOR_GLASS, T_ELEV_DOOR, T_SHUTTER, T_CURTAIN, T_SEAT_RED, T_LEATHER_RED, T_FABRIC, T_COUNTER,
    T_VHS, T_VHS_COVERS, T_COOLER, T_SNACKS, T_PLASTIC, T_PLASTIC_BLACK, T_KEYBOARD, T_CUBICLE, T_PAPER, T_BOOKS,
    T_GRASS, T_DIRT, T_HEDGE, T_PALM_BARK, T_PALM_LEAF, T_CHAINLINK, T_RAIL, T_GRATE, T_CARDBOARD, T_CRATE, T_BARREL, T_HAZARD,
    T_PAINT, T_CAR_FRONT, T_CAR_REAR, T_TIRE, T_CARGLASS, T_MANHOLE, T_GRAFFITI1, T_GRAFFITI2, T_CRACK, T_CAB_SIDE, T_CAB_PANEL,
    T_JUKEBOX, T_VENDING, T_VENDING2, T_NEWS, T_FELT, T_POPCORN, T_GLASS, T_LED, T_WHITE, T_GLOW,
    T_SCALES, T_SCALES_PURPLE, T_FLESH, T_ARMOR, T_LEATHER, T_BONE, T_EYE, T_GUNMETAL, T_GLOVE, T_SKIN, T_CAMO, T_STONE,
    T_MEDKIT, T_AMMO, T_KEYCARD, T_BULLETHOLE, T_BLOOD, T_SCORCH, T_SHADOW, T_WINDOW_FAKE, T_GAUGE, T_SERVER, T_TRAIN, T_MAP, T_STEEL, T_PACKS, T_DRINKS, T_HUMAN, T_HAIR,
    T_COUNT
};
// Signs live in a second, wider array. Layer = SIGN_BASE + Sign.
constexpr int SIGN_BASE = 1000;
enum Sign : int {
    S_GALAXY = SIGN_BASE, S_GALAXY_V, S_MARQUEE, S_ARCADE, S_DINER, S_VIDEO, S_APTS, S_TOWER, S_METRO, S_STATION, S_GAS, S_GASPRICE,
    S_SNAK, S_CLUB, S_OPEN24, S_BB_COLA, S_BB_NET, S_BB_SNEAKER, S_BB_LAWYER, S_HOTEL, S_PAWN, S_PIZZA, S_LIQUOR, S_ST_VICE, S_ST_5TH,
    S_STOP, S_ONEWAY, S_NOPARK, S_POSTER1, S_POSTER2, S_POSTER3, S_POSTER4, S_POSTER5, S_POSTER6, S_EXIT, S_TICKETS, S_SNACKBAR,
    S_NEWREL, S_STAFF, S_AUTHORIZED, S_PRIZES, S_HELIPAD, S_BUS, S_POLICE, S_TAXI, S_EVAC, S_LOGO, S_RESTROOM, S_PHONE, S_MENU, S_MARQUEE_S, S_CAT_ACTION, S_CAT_HORROR, S_CAT_COMEDY, S_CAB_INVADERS, S_CAB_RACER, S_CAB_MAZE, S_CAB_FIGHTER, S_PLATES, S_COLD, S_LINEMAP, S_END
};
constexpr int SIGN_COUNT = S_END - SIGN_BASE;
// Procedural animated screens drawn in the fragment shader. Layer = SCREEN_BASE + Screen.
constexpr int SCREEN_BASE = 2000;
enum Screen : int {
    SC_STATIC = SCREEN_BASE, SC_CINEMA, SC_INVADERS, SC_RACER, SC_MAZE, SC_FIGHTER, SC_TERMINAL, SC_DANCE, SC_NEWS, SC_LOTTERY, SC_SECURITY, SC_FLASH
};

constexpr int TEX_SIZE = 512;   // the grid textures are described in, and the size of the shared detail and noise maps
inline int TILE_SIZE = 1024;     // pixels across one surface: 512 on machines with little memory
void surfaceSize(int pixels);
constexpr int SIGN_W = 1024, SIGN_H = 256;
constexpr int POSTER_W = 512, POSTER_H = 768, POSTERS = 6;  // S_POSTER1..6 have a sharper, upright picture of their own
struct TextureData {
    std::vector<uint8_t> tiles;  // T_COUNT * TILE_SIZE^2 * 4, colour and emission
    std::vector<uint8_t> norm;   // same size: normal x, normal y, roughness, metalness
    std::vector<uint8_t> high;   // T_COUNT * TILE_SIZE^2, how far each spot stands out, 255 on top
    std::vector<uint8_t> detail; // DETAILS * 512*512*4: what a surface is like within half a metre: normal, colour, roughness
    std::vector<float> layer;    // T_COUNT * 2: depth of the relief in texture widths (0: draw it flat), kind of detail
    std::vector<uint8_t> noise;  // 512*512*4, stains, streaks, grain, hairlines
    std::vector<uint8_t> signs;  // SIGN_COUNT * 1024*256*4
    std::vector<uint8_t> posters;  // POSTERS * 512*768*4
    std::vector<vec3> avg;       // linear average albedo per tile layer, used by the light baker
};
// The slow drawings (posters, cars) are kept in `cache` and made again when `key` changes. No key, no cache.
void generateTextures(TextureData& out, const std::string& cache = "", uint64_t key = 0);
enum Detail : int { DET_MINERAL, DET_BRICK, DET_ASPHALT, DET_METAL, DET_FIBRE, DET_CLOTH, DET_SMOOTH, DET_WEAVE, DET_HIDE, DETAILS };
int detailOf(int id);
void buildDetail(int kind, uint8_t* out);
float buildSurface(int id, const std::vector<float>& painted, uint8_t* rgba, uint8_t* normal, uint8_t* high);  // surfaces.cpp
void buildNoise(std::vector<uint8_t>& out);
vec3 textureAverage(const TextureData& t, int tex);
