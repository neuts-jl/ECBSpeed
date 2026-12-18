-- Exemple : module spi (bus SPI materiel)
spi.begin({ sclk = 18, miso = 19, mosi = 23, ss = 5 })

spi.beginTransaction(1000000, 1, 0)   -- freq, bitOrder (1=MSBFIRST), dataMode (0=MODE0)
local _, b  = spi.transfer(0xA5)                          -- 8 bits
local _, w  = spi.transfer16(0x1234)                      -- 16 bits
local _, d  = spi.transfer32(0xDEADBEEF)                  -- 32 bits
local _, rx = spi.transferBytes("\x01\x02\x03\x04", 4)    -- ecrit 4 octets, lit 4 octets
spi.endTransaction()

print(string.format("8b=0x%02X 16b=0x%04X", b, w))
print("32b :", d)
print("bloc :", #rx, "octets")

spi["end"]()
