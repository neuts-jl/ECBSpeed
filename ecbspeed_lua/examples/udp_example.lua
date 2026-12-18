-- Exemple : module udp (pair a pair)
-- Necessite le Wi-Fi. Lancer le meme script sur deux cartes.
local PORT = 4210

udp.start(PORT)
print("mon IP :", udp.ip())

udp.onReceive(function(ip, port, data)
  print(string.format("recu de %s:%d -> %s", ip, port, data))
end)

-- Diffusion a tout le reseau local
udp.broadcast(PORT, "hello a tous")

-- Message cible, toutes les 5 s
task.add(function()
  udp.send("192.168.1.50", PORT, "ping " .. sys.millis())
end, 5000)

-- Pour arreter : task.stopAll() ; task.removeUserTasks() ; udp.stop()
