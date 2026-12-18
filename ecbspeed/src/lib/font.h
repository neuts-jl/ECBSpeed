#ifndef FONT_H
#define FONT_H

#include <cstdint>

struct Font {
    const char* name;
    uint8_t glyphWidth;   // max (or indicative) width
    uint8_t glyphHeight;  // exact height in pixels (e.g. 11)
    uint8_t firstChar;    // first ASCII character (e.g. 32 for ' ')
    uint8_t lastChar;     // last ASCII character (e.g. 126 or 127)
    const uint8_t* bitmap;
};

// Finds the glyph, returns the pointer to the pixel bytes and the character width via &pWidth
const uint8_t* findGlyph(const Font& font, char c, uint8_t &pWidth);

#endif // FONT_H