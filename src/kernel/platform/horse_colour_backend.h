#pragma once
// Online co-op (setting online): the colours a player's horse can have. The game's own coat is textures of the disc; a
// colour here is a range from dark to light that takes the place of the texture's own shades as it is drawn
// (manager/asset/horse_coat_backend.h), so every machine draws it with the textures it has.
#include <cstdint>

namespace kernel {
namespace platform {

struct HorseColour {
    const char* key;   // of the menu text "horse_colour_<key>"
    const char* name;  // in the Online co-op window
    std::uint8_t dark[3], light[3], maneDark[3], maneLight[3];
};

inline constexpr HorseColour kHorseColours[] = {
    {"own", "Agro's own", {}, {}, {}, {}},
    {"black", "Black", {3, 3, 5}, {44, 44, 52}, {2, 2, 3}, {34, 34, 40}},
    {"bay", "Bay", {28, 13, 7}, {112, 62, 38}, {8, 6, 6}, {52, 42, 38}},
    {"chestnut", "Chestnut", {58, 20, 8}, {188, 90, 40}, {70, 26, 10}, {200, 108, 54}},
    {"palomino", "Palomino", {112, 74, 28}, {232, 186, 108}, {168, 156, 134}, {252, 246, 232}},
    {"buckskin", "Buckskin", {104, 82, 48}, {226, 200, 150}, {20, 14, 10}, {76, 58, 42}},
    {"grey", "Grey", {52, 54, 60}, {172, 176, 184}, {26, 27, 32}, {112, 114, 122}},
    {"white", "White", {128, 128, 132}, {252, 252, 250}, {146, 146, 148}, {255, 255, 254}},
    {"red", "Red", {48, 4, 4}, {200, 28, 22}, {18, 3, 3}, {92, 14, 12}},
    {"blue", "Blue", {6, 14, 48}, {44, 92, 206}, {4, 8, 28}, {24, 50, 128}},
    {"green", "Green", {6, 34, 14}, {48, 150, 70}, {4, 20, 8}, {24, 84, 38}},
    {"purple", "Purple", {28, 8, 48}, {132, 58, 190}, {16, 5, 28}, {74, 32, 112}},
    {"pink", "Pink", {112, 40, 72}, {244, 148, 194}, {150, 70, 104}, {255, 196, 222}},
    {"gold", "Gold", {92, 60, 6}, {240, 192, 48}, {64, 38, 4}, {190, 136, 28}},
};
inline constexpr int kHorseColourCount = static_cast<int>(sizeof kHorseColours / sizeof kHorseColours[0]);
static_assert(kHorseColourCount <= 16, "a snapshot holds a colour in 4 bits");

}  // namespace platform
}  // namespace kernel
