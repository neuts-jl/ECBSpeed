#include "sh1106.h"

SH1106Display::SH1106Display(int8_t sda, int8_t scl, uint8_t addr, uint16_t width, uint16_t height)
    : DriverLCD(width, height), _sda(sda), _scl(scl), _addr(addr) {
    _bufferSize = (_width * _height) / 8;
    _buffer = new uint8_t[_bufferSize];
    memset(_buffer, 0, _bufferSize);
}

SH1106Display::~SH1106Display() {
    if (_buffer) delete[] _buffer;
}

void SH1106Display::sendCommand(uint8_t cmd) {
    Wire.beginTransmission(_addr);
    Wire.write(0x00);
    Wire.write(cmd);
    Wire.endTransmission();
}

void SH1106Display::init() {
    Wire.begin(_sda, _scl, 400000);

    sendCommand(0xAE); // Display OFF
    sendCommand(0xD5); sendCommand(0x80);
    sendCommand(0xA8); sendCommand(_height - 1); // 0x3F pour 64px
    sendCommand(0xD3); sendCommand(0x00);
    sendCommand(0x40); // Start line 0
    sendCommand(0x8D); sendCommand(0x14); // Charge Pump
    sendCommand(0xA1); // Segment Remap
    sendCommand(0xC8); // COM Scan Direction
    sendCommand(0xDA); sendCommand(0x12);
    sendCommand(0x81); sendCommand(0x8F); // Contraste
    sendCommand(0xD9); sendCommand(0xF1);
    sendCommand(0xDB); sendCommand(0x40);
    sendCommand(0xA4);
    sendCommand(0xA6);
    sendCommand(0xAF); // Display ON

    fillScreen(0x0000);
    display();
}

void SH1106Display::drawPixel(int16_t x, int16_t y, uint16_t color) {
    if (x < 0 || x >= _width || y < 0 || y >= _height) return;
    uint16_t idx = x + (y / 8) * _width;
    uint8_t bit = y % 8;
    if (color != 0) _buffer[idx] |= (1 << bit);
    else _buffer[idx] &= ~(1 << bit);
}

void SH1106Display::fillScreen(uint16_t color) {
    memset(_buffer, color != 0 ? 0xFF : 0x00, _bufferSize);
}

void SH1106Display::setRotation(uint8_t m) {
    if (m == 0) { sendCommand(0xA1); sendCommand(0xC8); }
    else if (m == 2) { sendCommand(0xA0); sendCommand(0xC0); }
}

void SH1106Display::setLight(uint8_t percent) {
    sendCommand(0x81);
    sendCommand((percent * 255) / 100);
}

// C'est cette méthode qui gère l'écriture page par page + l'offset de 2 pixels
void SH1106Display::display() {
    uint8_t pages = _height / 8;
    for (uint8_t p = 0; p < pages; p++) {
        sendCommand(0xB0 + p); // Sélection de la page (0xB0 à 0xB7)
        sendCommand(0x02);     // Colonne basse : 0x02 = Décalage de 2 pixels !
        sendCommand(0x10);     // Colonne haute : 0x00

        // Envoi de la ligne de 128 octets par blocs I2C de 32 octets
        const size_t chunkSize = 32;
        uint8_t* pageBuffer = &_buffer[p * _width];
        for (size_t i = 0; i < _width; i += chunkSize) {
            Wire.beginTransmission(_addr);
            Wire.write(0x40);
            Wire.write(&pageBuffer[i], chunkSize);
            Wire.endTransmission();
        }
    }
}