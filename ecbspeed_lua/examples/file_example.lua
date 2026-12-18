-- Exemple : module file (flux de fichiers)
-- Chaque objet fichier accepte aussi la syntaxe f:method(...)

if #fs.list() == 0 then fs.mount("internal") end
local path = "/demo_file.txt"

-- Ecriture
local f = file.open(path, "w")
f:write("ligne 1\n")
f:write("ligne 2\n")
f:write("ligne 3\n")
print("taille apres ecriture :", f:size())
f:flush()
f:close()

-- Lecture complete
f = file.open(path, "r")
print("contenu :\n" .. f:read())
f:close()

-- Lecture par blocs
f = file.open(path, "r")
while true do
  local chunk = f:read(4)         -- nil en fin de fichier
  if not chunk then break end
  print("bloc :", chunk)
end
f:close()

-- Positionnement
f = file.open(path, "r")
f:seek("set", 8)                   -- debut de la ligne 2
print("position :", f:tell(), "->", f:read(7))
f:seek("end", 0)
print("fin de fichier a", f:tell())
f:close()

-- Ajout
f = file.open(path, "a")
f:write("ligne 4\n")
f:close()
print("taille finale :", fs.info(path).size)

-- Style fonctionnel
f = file.open(path, "r")
print("ouvert ?", file.isOpen(f))
file.close(f)
print("ouvert ?", file.isOpen(f))

fs.remove(path)
