-- Exemple : module fs (systeme de fichiers LittleFS / SD)

-- Monter la memoire interne si besoin
if #fs.list() == 0 then fs.mount("internal") end
fs.showList()

local dir = "/demo"
if not fs.exists(dir) then fs.mkdir(dir) end

-- Ecriture / lecture / ajout
fs.write(dir .. "/hello.txt", "Bonjour\n")
fs.write(dir .. "/hello.txt", "Deuxieme ligne\n", "a")
print(fs.read(dir .. "/hello.txt"))

-- Copie, renommage
fs.copy(dir .. "/hello.txt", dir .. "/copie.txt")
fs.rename(dir .. "/copie.txt", dir .. "/renomme.txt")

-- Listing
fs.showDir(dir)
for _, f in ipairs(fs.dir(dir)) do
  print(f.name, f.size, f.isDir and "<dir>" or "")
end

-- Infos
local info = fs.info(dir .. "/hello.txt")
print("type:", info.type, "taille:", info.size)
print("espace libre :", fs.freeSpace("/"), "octets")
print("1 Mo dispo ?", fs.hasSpace(1024 * 1024))

-- Executer un script Lua stocke sur le FS
fs.write(dir .. "/run_me.lua", 'print("script execute depuis fs.run")')
fs.run(dir .. "/run_me.lua")

-- Nettoyage
fs.remove(dir .. "/hello.txt")
fs.remove(dir .. "/renomme.txt")
fs.remove(dir .. "/run_me.lua")
fs.rmdir(dir)
print("demo supprime :", not fs.exists(dir))
