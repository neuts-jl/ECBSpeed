#include "SSD1306.h"
#if defined(ECB_HAS_DISPLAY)

bool SSD1306Display::init()
{
    if (!beginBus())
        return false;

    sendCommand(0xAE); // Display OFF
    sendCommand(0xD5);
    sendCommand(0x80);
    sendCommand(0xA8);
    sendCommand(_height - 1); // 0x1F for 32 pixels, 0x3F for 64
    sendCommand(0xD3);
    sendCommand(0x00);
    sendCommand(0x40); // Start line 0
    sendCommand(0x8D);
    sendCommand(0x14); // Charge pump ON
    sendCommand(0x20);
    sendCommand(0x00); // Horizontal addressing mode
    sendCommand(0xA1); // Segment remap
    sendCommand(0xC8); // COM scan direction
    sendCommand(0xDA);
    sendCommand(_height == 32 ? 0x02 : 0x12);
    sendCommand(0x81);
    sendCommand(0x8F); // Contraste
    sendCommand(0xD9);
    sendCommand(0xF1);
    sendCommand(0xDB);
    sendCommand(0x40);
    sendCommand(0xA4); // Output follows RAM
    sendCommand(0xA6); // Normal display
    sendCommand(0xAF); // Display ON

    fillScreen(0x0000);
    display();
    return true;
}

void SSD1306Display::display()
{
    if (!_wire)
        return;

    // Write window = whole screen
    sendCommand(0x21);
    sendCommand(0);
    sendCommand(_width - 1);
    sendCommand(0x22);
    sendCommand(0);
    sendCommand((_height / 8) - 1);

    sendData(_buffer, _bufferSize);
}

#endif // ECB_HAS_DISPLAY
