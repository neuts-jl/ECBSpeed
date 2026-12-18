#include "font.h"

const uint8_t* findGlyphOld(const Font& font, char c, uint8_t &pWidth) {
    if (c >= 'a' && c <= 'z') c -= 32; // Normalisation minuscules -> majuscules[cite: 1, 2, 5]
    
    if (c < font.firstChar || c > font.lastChar) {
        c = ' '; // default replacement character
    }

    // Bytes needed per column from the height (e.g. 11px -> 2 bytes per column)
    uint8_t bytesPerCol = (font.glyphHeight + 7) / 8; 
    uint16_t offset = 0;

    for (uint16_t i = font.firstChar; i <= font.lastChar; i++) {
        uint8_t w = font.bitmap[offset]; // first byte of the block = real character width
        if (i == (uint8_t)c) {
            pWidth = w;
            return &font.bitmap[offset + 1]; // returns the pointer to the start of the pixel data
        }
        // Skip the width byte + (width * bytes per column)
        offset += 1 + (w * bytesPerCol);
    }

    pWidth = font.glyphWidth;
    return nullptr;
}

#include "font.h"

const uint8_t* findGlyph(const Font& font, char c, uint8_t &pWidth) {
    if (c >= 'a' && c <= 'z') c -= 32; // Normalisation minuscules -> majuscules[cite: 1, 2, 5, 16]
    
    if (c < font.firstChar || c > font.lastChar) {
        c = ' '; // default character
    }

    uint8_t bytesPerCol = (font.glyphHeight + 7) / 8; // 1 byte if h<=8, 2 bytes if h>8 (e.g. Robotron)
    uint16_t offset = 0;

    // CASE 1: Robotron and fixed-grid fonts with metadata (1 width byte + reserved max size)
    if (font.glyphHeight > 8) {
        // In 7x11 (Robotron) each block is ALWAYS 15 bytes (1 width byte + 7 columns * 2 bytes)
        uint16_t bytesPerChar = 1 + (font.glyphWidth * bytesPerCol);
        offset = (uint16_t)(c - font.firstChar) * bytesPerChar;
    } 
    // CASE 2: Bally, Neato, Font3x5 (1 width byte + N column bytes)
    else {
        uint16_t bytesPerChar = 1 + (font.glyphWidth * bytesPerCol);
        offset = (uint16_t)(c - font.firstChar) * bytesPerChar;
    }

    // Real width stored at the start of the block
    pWidth = font.bitmap[offset]; 

    // Returns the pointer to the first pixel byte
    return &font.bitmap[offset + 1]; 
}