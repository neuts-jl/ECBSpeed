-- Exemple : module serial (UART)
-- Relier TX2 (17) a RX2 (16) pour un test en boucle.
local port = serial.open(2, 115200, 16, 17)   -- uart, baud, rx, tx

port:write("bonjour\n")
port:flush()                                    -- attend la fin d'emission
sys.delay(50)

print("octets disponibles :", port:available())
print("ligne :", port:readLine(500))            -- jusqu'a \n ou timeout (ms)

port:write("ABCDEF")
sys.delay(50)
print("lecture 3 octets :", port:read(3))
print("reste             :", port:read())       -- tout ce qui est disponible
port:clear()                                    -- vide le tampon de reception

print("ouvert ?", port:isOpen())
port:close()
print("ouvert ?", port:isOpen())
