-- Exemple : module bluetooth (SPP classique, ESP32 uniquement)
-- Appairer le telephone avec "ESP32-ECB" puis ouvrir un terminal Bluetooth serie.
local bt = bluetooth.open("ESP32-ECB")

print("en attente de connexion...")
task.add(function()
  if not bt:connected() then return end
  if bt:available() > 0 then
    local line = bt:readLine(200)
    if line then
      print("recu :", line)
      bt:write("echo: " .. line .. "\n")
    end
  end
end, 50)

-- Arret : task.stopAll() ; task.removeUserTasks() ; bt:close()
