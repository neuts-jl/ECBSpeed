-- Exemple : module sys (console, trace, temps, infos puce)

print("== Puce ==")
print("ESP32     :", sys.isESP32())
print("Modele    :", sys.getChipModel(), "rev", sys.getChipRevision())
print("Coeurs    :", sys.getChipCores())
print("CPU (MHz) :", sys.getCpuFreqMHz())
print("Flash (o) :", sys.getFlashChipSize())
print("RAM libre :", sys.freemem())

print("== Temps ==")
local t0 = sys.millis()
sys.delay(250)
print("delay(250) a dure ~", sys.millis() - t0, "ms")

print("Date  :", sys.date())                 -- YYYY-MM-DD
print("Heure :", sys.time("%H:%M:%S"))
print("Perso :", sys.date("%d/%m/%Y"))
local d = sys.date("*t")                     -- table {year,month,day,hour,min,sec,wday,yday}
print(string.format("Table : %04d-%02d-%02d %02d:%02d", d.year, d.month, d.day, d.hour, d.min))
print("Timestamp UNIX :", sys.time())

-- Regler l'horloge manuellement (decommenter pour l'utiliser) :
-- sys.date({ year = 2026, month = 10, day = 2 })
-- sys.time({ hour = 14, min = 30, sec = 0 })

print("== Trace ==")
print("Niveau actuel :", sys.getTraceStr())
sys.setTrace(sys.TL.INFO)
sys.trace(sys.TL.INFO,  "message INFO (affiche)")
sys.trace(sys.TL.DEBUG, "message DEBUG (masque a ce niveau)")
sys.setTrace(sys.TL.DEBUG)
sys.trace(sys.TL.DEBUG, "message DEBUG (maintenant affiche)")

print("== Gestion d'erreurs ==")
local old = sys.getBreakError()
sys.setBreakError(false)                      -- les API renvoient false,"msg"
local ok, err = sys.delay(-1)
print("delay(-1) ->", ok, err)
sys.setBreakError(true)                       -- les API levent une erreur Lua
print("pcall ->", pcall(sys.delay, -1))
sys.setBreakError(old)

-- sys.reboot()  -- redemarre la carte
