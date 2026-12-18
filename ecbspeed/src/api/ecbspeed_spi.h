#ifndef ECBSPEED_SPI_H
#define ECBSPEED_SPI_H

#include <SPI.h>
#include "../../ecbspeed.h"

extern SPIClass* spi_bus;
extern const char *spi_help_text;

void luaRegisterSpi(lua_State *L);

#endif // ECBSPEED_SPI_H