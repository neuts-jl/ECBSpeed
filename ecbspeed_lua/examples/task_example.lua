-- Exemple : module task (planificateur cooperatif)
-- Les taches s'executent entre deux tours de la boucle principale,
-- donc apres la fin de ce script (ne pas bloquer avec while true).

local n = 0

-- 1) Tache fonction, toutes les secondes
local id1 = task.add(function()
  n = n + 1
  print("tick", n)
end, 1000)

-- 2) Tache code (chaine Lua), toutes les 2 s
local id2 = task.add('print("code string, uptime", sys.millis())', 2000)

-- 3) Tache qui s'arrete seule apres 5 ticks
local id3
local count = 0
id3 = task.add(function()
  count = count + 1
  if count >= 5 then
    print("fin de la tache", id3)
    task.remove(id3)
  end
end, 500)

-- 4) Tache nommee : le nom apparait dans task.showAll() et remplace l'ID
task.add(function() print("blink") end, 3000, "blink")
-- task.stop("blink") ; task.start("blink") ; task.remove("blink")

print("taches creees :", id1, id2, id3)
task.showAll()          -- liste systeme + utilisateur, avec temps moyen/max

-- Pour tout arreter plus tard :
-- task.remove(id1)
-- task.remove('print("code string, uptime", sys.millis())')
-- task.stopAll(); task.removeUserTasks()
