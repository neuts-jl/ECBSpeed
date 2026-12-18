#include "SH1106.h"
#if defined(ECB_HAS_DISPLAY)

bool SH1106Display::init()
{
    if (!beginBus())
        return false;

    sendCommand(0xAE); // Display OFF
    sendCommand(0xD5);
    sendCommand(0x80); // Horloge
    sendCommand(0xA8);
    sendCommand(_height - 1); // Multiplex ratio
    sendCommand(0xD3);
    sendCommand(0x00); // Display offset
    sendCommand(0x40); // Start line 0
    sendCommand(0xAD);
    sendCommand(0x8B); // DC-DC converter ON (equivalent of the charge pump)
    sendCommand(0xA1); // Segment remap
    sendCommand(0xC8); // COM scan direction
    sendCommand(0xDA);
    sendCommand(_height == 32 ? 0x02 : 0x12);
    sendCommand(0x81);
    sendCommand(0x8F); // Contraste
    sendCommand(0xD9);
    sendCommand(0x22); // Pre-charge
    sendCommand(0xDB);
    sendCommand(0x35); // VCOM deselect
    sendCommand(0x32); // Pump voltage 8.0V
    sendCommand(0xA4); // Output follows RAM
    sendCommand(0xA6); // Normal display
    sendCommand(0xAF); // Display ON

    fillScreen(0x0000);
    display();
    return true;
}

void SH1106Display::display()
{
    if (!_wire)
        return;

    // The SH1106 has no horizontal mode: send page by page.
    const uint8_t pages = _height / 8;
    for (uint8_t p = 0; p < pages; p++)
    {
        sendCommand(0xB0 | p);                       // page
        sendCommand(0x00 | (_colOffset & 0x0F));     // low column
        sendCommand(0x10 | (_colOffset >> 4));       // high column
        sendData(&_buffer[(size_t)p * _width], _width);
    }
}

#endif // ECB_HAS_DISPLAY
