-- ===================================================================
-- TEST SUITE : MODULE FILE (Stream Operations)
-- ===================================================================

local TEST_PATH = "/stream_test.txt"

local function test_call(name, fn, ...)
    print(string.format("\r\n[TEST] Executing: %s...", name))
    local ok, res1, res2 = pcall(fn, ...)
    
    if ok then
        if res1 == false then
            print("  -> FAILED  (false)")
            print("     Error msg:", res2 or "No error message provided")
        else
            print("  -> SUCCESS")
            if res1 ~= nil then print("     Return 1:", res1) end
            if res2 ~= nil then print("     Return 2:", res2) end
        end
    else
        print("  -> EXCEPTION (lua_error)")
        print("     Error msg:", res1)
    end
    return ok, res1, res2
end

print("===================================================================")
print("              DEBUT DU TEST DU MODULE LUA 'file'                   ")
print("===================================================================")

-- Montage initial requis pour ouvrir un fichier
fs.mount("internal", "/")

-- Nettoyage préalable
if fs.exists(TEST_PATH) then
    fs.remove(TEST_PATH)
end

-- 1. Test Ouverture en écriture ("w")
print("\r\n--- 1. Ouverture d'un fichier en ecriture ---")
local f = file.open(TEST_PATH, "w")

if type(f) ~= "userdata" then
    print("X Erreur: Impossible d'ouvrir le fichier en ecriture")
    return
end
print("  Handle recu :", tostring(f))

-- 2. Test f:isOpen() (Méthode booléenne pure)
print("\r\n--- 2. Test f:isOpen() ---")
print("  Fichier ouvert ? :", f:isOpen(), "(Attendu: true)")

-- 3. Ecriture de données
print("\r\n--- 3. Ecriture dans le flux ---")
local bytes_written = f:write("Hello ESP32 Stream World!\nLine 2 Data")
print("  Octets ecrits :", bytes_written)

-- 4. Test f:tell() et f:size()
print("\r\n--- 4. Test f:tell() et f:size() ---")
print("  Position actuelle (tell) :", f:tell())
print("  Taille du fichier (size) :", f:size())

-- 5. Test f:flush()
print("\r\n--- 5. Test f:flush() ---")
test_call("f:flush()", function() return f:flush() end)

-- 6. Fermeture
print("\r\n--- 6. Test f:close() ---")
test_call("f:close()", function() return f:close() end)
print("  Fichier ouvert apres close ? :", f:isOpen(), "(Attendu: false)")

-- 7. Réouverture en lecture ("r")
print("\r\n--- 7. Reouverture en lecture ---")
f = file.open(TEST_PATH, "r")
print("  Handle recu :", tostring(f))

-- 8. Test f:seek()
print("\r\n--- 8. Test du positionnement avec f:seek() ---")
local pos = f:seek("set", 6)
print("  Seek 'set' offset 6 -> Position actuelle :", pos)

local part = f:read(5)
print("  Lecture de 5 octets depuis l'offset 6 :", string.format("%q", part), "(Attendu: \"ESP32\")")

print("  Position apres lecture :", f:tell())

f:seek("set", 0)
local full_content = f:read()
print("  Lecture complete du fichier :")
print("  ---------------------------------")
print(full_content)
print("  ---------------------------------")

f:close()

-- 9. Tests des erreurs d'ouverture et cas limites
print("\r\n--- 9. Tests de gestion d'erreurs (Erreurs attendues) ---")

-- Test d'ouverture d'un fichier inexistant
print("\n[TEST] Ouverture d'un fichier inexistant en lecture...")
local bad_f, err_msg = file.open("/inexistant_xyz.txt", "r")
if not bad_f then
    print("  -> FAILED  (false)")
    print("     Error msg:", err_msg)
end

-- Test de fermeture sur un handle déjà fermé
print("\n[TEST] Double fermeture sur handle...")
test_call("f:close()", function() return f:close() end)

-- Test de flush sur un fichier fermé
print("\n[TEST] Flush sur un fichier ferme...")
test_call("f:flush()", function() return f:flush() end)

-- Nettoyage final
fs.remove(TEST_PATH)

print("\r\n===================================================================")
print("                   FIN DU TEST DU MODULE 'file'                    ")
print("===================================================================")