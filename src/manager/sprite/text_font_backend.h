#pragma once
// Font-drawn text (PC upgrade): the
// sealed string packs and fonts in assets/text/ beside the exe (text_pack_backend.h), rasterised with
// stb_truetype into textures that stand in for a caption strip or a menu cell. Every failure (no
// pack, no font, a missing glyph, a {TOKEN} picture) returns an invalid result, and the caller then
// draws the original art.
#include <bgfx/bgfx.h>

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace manager {

struct TextPackCell {
    uint32_t hash;
    int u, v, w, h;
};

struct TextPackGroup {
    std::string id;
    std::vector<TextPackCell> cells;
};

// A save-screen message's new wording (P record, setting pc_save_ui) as one layout draws it: its rows of
// cells in reading order; a cell with w == 0 is the card-slot digit, whichever digit cell is drawn there.
struct TextPackSaveMessage {
    std::string id, text;
    std::vector<std::vector<TextPackCell>> rows;
};

// A popup layer's table row (Y record). Sprite coordinates of the
// English layout, before the layer origin. A layer with no row is not redrawn.
struct TextPackLayerChoice {
    int id = 0;          // the game's selectable id: it carries no meaning, display order is the vector's
    std::string text;    // string id; empty: a part's value picks the string through values
    std::string values;  // TextPack::layerValues name
};

struct TextPackLayerContent {
    std::string kind;      // slot kb time count meter icon dim place file_time file_number file_letter ...
    uint32_t part = 0;     // part name hash (part +4); 0: no part
    std::string forId;     // the string whose {TOKEN} this fills
    int absentValue = -1;  // the part's value on a boot whose layout lacks it; -1: every layout has it
};

struct TextPackLayer {
    std::string menu, layer, tier;  // tier: alert, host, list or boot
    uint32_t layerHash = 0;
    uint32_t markHash = 0;  // the menu also holds a layer of this name: tells apart menus sharing a layer name
    float cx = 0, top = 0, bottom = 0, pitch = 0, left = 0;
    bool leftAligned = false;
    bool growDown = false;     // the window grows down from top; else up from bottom
    std::vector<float> sideX;  // the choices' x when they sit side by side
    std::vector<std::string> messages;
    std::vector<TextPackLayerChoice> choices;
    std::vector<TextPackLayerContent> content;
};

// A script entry of the port credits (R record), inserted into the disc's StaffRollDef in order.
struct TextPackRollEntry {
    uint32_t type = 0;
    std::string raw;  // as the disc stores it: '_' for a space
};

struct TextPack {
    std::string lang;
    std::string font;        // file name in assets/text/
    std::string menuFont;    // the menu cells' font (PAL); empty: font
    std::string creditFont;  // the staff roll's font; empty: the staff roll keeps its glyph art
    bool outline = false;
    std::unordered_map<std::string, std::string> strings;   // textCaptionKey / textMenuKey / textGroupKey
    std::unordered_map<std::string, std::string> category;  // caption key -> subtitle, hint, other, ...
    // CA records: "<character>|<caption key>" -> {the C text it was made from, the text while player 1 plays that
    // character}: worded for that character's gender
    std::unordered_map<std::string, std::pair<std::string, std::string>> characterCaptions;
    std::vector<TextPackGroup> groups;
    // A group drawn over another language's menus: id -> the booted language's text it replaces (E)
    std::unordered_map<std::string, std::string> groupEn;
    std::unordered_map<std::string, std::string> cellEn;  // textMenuKey of such a group's cell -> its text (W)
    std::unordered_map<std::string, char> glyphs;         // textMenuKey of a digit-set glyph -> its character
    std::unordered_map<std::string, char> creditAlign;    // textCreditKey -> 'c', 'l' or 'r'
    std::vector<TextPackRollEntry> rollEntries;           // R records, in file order
    uint32_t rollTail = 0;                                // RT: the disc entries after the port credits
    // TexListDef hash -> its art's capital height and baseline (from the cell's top), texels
    std::unordered_map<uint32_t, std::pair<float, float>> capLine;
    std::vector<TextPackSaveMessage> saveMessages;               // PAL P records
    std::unordered_map<std::string, std::string> saveGroupText;  // Japanese P records: G id -> PC text
    std::unordered_map<std::string, std::string> legends;        // L records: G id -> button legend
    std::unordered_set<std::string> hiddenCells;                 // H records: cells font text draws as nothing
    std::unordered_map<std::string, std::string> fontCells;      // F records: textMenuKey -> word drawn in font
    std::vector<TextPackLayer> layers;                           // Y records whose strings all resolve
    // V records: "<values name>:<key>" -> string id; T records: string id -> text, and its pc_save_ui wording if any
    std::unordered_map<std::string, std::string> layerValues;
    std::unordered_map<std::string, std::string> layerText;
    std::unordered_map<std::string, std::string> layerPcText;
};

std::string textCaptionKey(uint32_t pageHash, int row);
std::string textMenuKey(uint32_t texHash, int u, int v, int w, int h);
std::string textGroupKey(const std::string& id);
// A staff-roll line: the string its glyphs spell.
std::string textCreditKey(const std::string& drawn);
// A host-drawn string by id (N record: save.header, save.page).
std::string textNamedKey(const std::string& id);

// The assets/text/ folder beside the exe, with a trailing separator.
std::string textFolder();

// subtitle_font: the PAL packs' caption font loads Almendra, Lato or a
// player's font file in its place; Macondo when that file is missing or does not load, and for a string with a
// letter it lacks.
constexpr const char* kTextCaptionFont = "Macondo-Regular.ttf";
constexpr const char* kTextCaptionFontAlmendra = "Almendra-Regular.ttf";
constexpr const char* kTextCaptionFontLato = "Lato-Bold.ttf";
// Where the player's fonts are looked for, in order: "fonts" in the data location, and in the Android app also in
// its shared files folder.
std::vector<std::string> textPlayerFontFolders();
// Makes those folders at start, so the player finds where to put a font; one that cannot be made is left out.
void textMakePlayerFontFolders();
// A player's font: the .ttf, .otf or .ttc file subtitle_font saves (a name in textPlayerFontFolders(); the first
// folder's wins) and the name to list it by.
struct TextPlayerFont {
    std::string file;
    std::string label;  // its family (name ID 16, else 1), with " (file)" when it is not the only one of that name
};
// The player's fonts that load, read from the folders on every call, sorted by family case-blind; a file that
// does not load is left out (logged once).
std::vector<TextPlayerFont> textPlayerFonts();
// The subtitle_font value in force as a list entry: macondo, almendra, lato or a player font's file name; own gives
// the file it takes (macondo when it takes none). A saved file name stays as saved when the file is gone.
std::string textSubtitleFontChoice();
// The bytes of a font file are a font the list would hold. Safe on any thread.
bool textFontLoads(const std::vector<unsigned char>& data);
// A file in textPlayerFontFolders() was put in, replaced or deleted: what was read of them is read again.
void textPlayerFontsChanged();
// Changes whenever the font kTextCaptionFont loads changes.
std::uint32_t textCaptionFontGeneration();

// The language to draw: text_language (en fr de it es ja), read on every call, else gameLang (empty: the
// booted language). Any of them draws over any booted PAL language.
std::string textLanguage(const char* gameLang);

// assets/text/<lang>.txt, read once; nullptr when it is missing or malformed.
const TextPack* textPack(const std::string& lang);
// A caption's text: the pack's string for key, or the CA record's while player 1 plays `character` (any case; empty:
// Wander) and no mod has set the key. nullptr when the pack has no string for key.
const std::string* textCaptionString(const TextPack& pack, const std::string& key, const std::string& character);
// Mods' game text (kernel/platform/mod_interface_backend.h): lang's string for key set to *text, or with nullptr the
// pack's own put back (a key the pack lacks goes). False when lang has no pack.
bool textSetModString(const std::string& lang, const std::string& key, const std::string* text);

// The table row of a layer named layerHash in a menu for which menuHasLayer(markHash) holds; nullptr: not redrawn.
const TextPackLayer* textPackLayer(const TextPack& pack, uint32_t layerHash,
                                   const std::function<bool(uint32_t)>& menuHasLayer);

struct TextRaster {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;  // straight alpha; white text, dark outline
    bool valid() const { return w > 0 && h > 0; }
};

// Lays out utf8 ('\n' = line break) centred in a boxW x boxH box drawn at scale host pixels per box
// unit: lines nominalPx box units tall, shrunk to fit, wrapped only when a line still does not fit
// at the smallest size. Returns an invalid raster on any failure.
TextRaster textRasterize(const std::string& fontFile, const std::string& utf8, int boxW, int boxH, float scale,
                         float nominalPx, bool outline);

// The pack string for key in lang, rasterised and uploaded as an RGBA8 texture of boxW*scale x
// boxH*scale; cached by (key, lang, scale), and a new scale drops every cached texture. Invalid
// handle when the string or its raster is unavailable.
bgfx::TextureHandle textTexture(const std::string& key, const std::string& lang, int boxW, int boxH, float scale,
                                float nominalPx);

// Button pictures for the {CROSS}-style tokens: the provider fills an RGBA picture (straight alpha) for
// a token name without braces ("CROSS"), or returns false while the art is not available.
struct TextIcon {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
};
using TextIconSource = bool (*)(const std::string& token, TextIcon& out);
void textSetIconSource(TextIconSource source);
// Rewrites a string's {TOKEN} names before textTextureString lays it out and caches it (the pad's
// button family); nullptr: as written.
using TextTokenMap = std::string (*)(const std::string& utf8);
void textSetTokenMap(TextTokenMap map);

// textRasterize with {TOKEN} button pictures drawn inline at the line height, and the text in ink
// (0xRRGGBB) instead of white; leftAlign starts each line at the box edge instead of centring it.
// wrapAt: the shrink below which a line wraps instead; 1: wrap rather than shrink, and a text with a
// line too wide is re-flowed whole into balanced lines. Invalid when a token has no picture.
TextRaster textRasterizeRich(const std::string& fontFile, const std::string& utf8, int boxW, int boxH, float scale,
                             float nominalPx, bool outline, uint32_t ink, bool leftAlign = false, float wrapAt = 0.6f);

// textTexture for a pack string that may hold {TOKEN} pictures (white ink).
bgfx::TextureHandle textTextureIcons(const std::string& key, const std::string& lang, int boxW, int boxH, float scale,
                                     float nominalPx, float wrapAt = 0.6f, int outline = -1);

// The box height the pack string for key needs at nominalPx box units per line in a boxW-wide box,
// laid out as textRasterizeRich with wrapAt 1 lays it out unshrunk; 0 when unavailable.
float textWrappedHeight(const std::string& key, const std::string& lang, int boxW, float scale, float nominalPx,
                        int outline = -1);

// textWrappedHeight for a literal string in lang's font (menu: its menu font), as textTextureString
// with wrapAt 1 lays it out; 0 when unavailable.
float textStringWrappedHeight(const std::string& utf8, const std::string& lang, int boxW, float scale, float nominalPx,
                              bool menu = false, int outline = -1);

// The width of the widest line textStringWrappedHeight's layout breaks the string into, its padding included, in
// boxW's units: a box this wide draws the same lines. 0 when unavailable.
float textStringWrappedWidth(const std::string& utf8, const std::string& lang, int boxW, float scale, float nominalPx,
                             bool menu = false, int outline = -1);

// Bumped each time textTexture's cache or the rich-text one (textTextureString, textTextureCredit) destroys its
// textures: a draw kept to submit again (the photo album's, link/bridges/photo_album.h) holds handles dead past it.
std::uint32_t textTexturesDestroyed();

// A literal string (not a pack key) in lang's font (menu: its menu font), through textRasterizeRich;
// outline: -1 the pack's, 0 none, 1 the dark outline. Cached like textTexture. A result that failed for want of a button picture is retried after a second.
bgfx::TextureHandle textTextureString(const std::string& utf8, const std::string& lang, int boxW, int boxH, float scale,
                                      float nominalPx, uint32_t ink, bool leftAlign = false, bool menu = false,
                                      float wrapAt = 0.6f, int outline = -1);

// textTextureString's raster made on a worker ahead of the string's first draw, for the same arguments. True
// once the string needs no more work (its texture is made, or it cannot be drawn).
bool textPrepareString(const std::string& utf8, const std::string& lang, int boxW, int boxH, float scale,
                       float nominalPx, uint32_t ink, bool leftAlign = false, bool menu = false, float wrapAt = 0.6f,
                       int outline = -1);
// Once a frame: at most one raster of textPrepareString that is ready becomes its texture.
void textPreparedTextures();

// The advance width of utf8's widest line, spaces at either end included, in the units of nominalPx
// (the line height, as textTextureString takes it); -1 on any failure.
float textStringWidth(const std::string& utf8, const std::string& lang, float nominalPx, bool menu = false);

// A font's line (ascent to descent) over its cap height (the 'H' glyph); 0 when it cannot be read.
float textLineCapRatio(const std::string& fontFile);

// The ink height of utf8's glyphs together (highest top to lowest bottom) over the font's line
// (ascent to descent); 0 when a glyph is missing.
float textInkHeight(const std::string& fontFile, const std::string& utf8);
// One staff-roll line in lang's creditfont, sized to a cap height of capPx box units and rasterised
// left-aligned in a boxW x boxH box (textRasterizeRich, white, no outline). The metrics say where
// that raster puts it, in box units: the pen start (left), the baseline from the top, and the
// advance width. width < 0: no font, a glyph the font lacks, or more than one line.
struct TextLineMetrics {
    float width = -1, left = 0, baseline = 0;
    bool valid() const { return width >= 0; }
};
TextLineMetrics textCreditMetrics(const std::string& utf8, const std::string& lang, int boxH, float scale, float capPx);
TextRaster textRasterizeCredit(const std::string& utf8, const std::string& lang, int boxW, int boxH, float scale,
                               float capPx);
// textRasterizeCredit as a texture, cached like textTextureString.
bgfx::TextureHandle textTextureCredit(const std::string& utf8, const std::string& lang, int boxW, int boxH, float scale,
                                      float capPx);
// A font's ascent over its line (ascent to descent); 0 when it cannot be read.
float textAscentRatio(const std::string& fontFile);

// One line of utf8 in fontFile at emPx pixels to the em (SVG's font-size), white, kerned, for a caller that places
// it itself: the pen starts at penX and the baseline lies at row edge `baseline`, advance wide. Invalid raster when a
// glyph is missing.
struct TextLine {
    TextRaster r;
    float penX = 0, baseline = 0, advance = 0;
};
TextLine textRasterizeLine(const std::string& fontFile, const std::string& utf8, float emPx);

// Called by textTextureString on a string holding {TOKEN} pictures: a number that changes when the pictures do,
// so a raster baked with old pictures is not reused. nullptr: none.
using TextIconEpoch = uint32_t (*)();
void textSetIconEpoch(TextIconEpoch epoch);

}  // namespace manager
