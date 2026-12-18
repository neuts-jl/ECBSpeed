-- ===================================================================
-- TEST SUITE : MODULE FS (File System)
-- ===================================================================

local TEST_DIR  = "/test_dir"
local TEST_FILE = "/test_dir/hello.txt"
local RENAME_FILE = "/test_dir/hello_renamed.txt"
local COPY_FILE = "/test_dir/hello_copy.txt"

-- Helper pour formater et exécuter les tests d'API standard (true, res) ou (false, err)
local function test_call(name, fn, ...)
    print(string.format("\r\n[TEST] Executing: %s...", name))
    local ok, res1, res2 = fn(...)
    
    if ok then
        print("  -> SUCCESS (true)")
        if res1 ~= nil then print("     Return 1:", res1) end
        if res2 ~= nil then print("     Return 2:", res2) end
    else
        print("  -> FAILED  (false)")
        print("     Error msg:", res1 or "No error message provided")
    end
    return ok, res1
end

print("===================================================================")
print("               DEBUT DU TEST DU MODULE LUA 'fs'                    ")
print("===================================================================")

-- 1. Test du système de montage
print("\r\n--- 1. Montage du système de fichiers interne ---")
test_call("fs.mount('internal', '/')", fs.mount, "internal", "/")

-- 2. Test fs.exists() (Fonction booléenne pure)
print("\r\n--- 2. Test fs.exists() (Booléen pur) ---")
local exists_before = fs.exists(TEST_FILE)
print("  Existence initiale de " .. TEST_FILE .. " :", exists_before, "(Attendu: true ou false)")

-- 3. Nettoyage préalable au cas où
if fs.exists(TEST_FILE) then fs.remove(TEST_FILE) end
if fs.exists(RENAME_FILE) then fs.remove(RENAME_FILE) end
if fs.exists(COPY_FILE) then fs.remove(COPY_FILE) end
if fs.exists(TEST_DIR) then fs.rmdir(TEST_DIR) end

-- 4. Test Création de Dossier
print("\r\n--- 3. Test fs.mkdir() ---")
test_call("fs.mkdir('" .. TEST_DIR .. "')", fs.mkdir, TEST_DIR)

-- 5. Test Ecriture de Fichier
print("\r\n--- 4. Test fs.write() ---")
test_call("fs.write('" .. TEST_FILE .. "', 'Hello ESP32 Lua!')", fs.write, TEST_FILE, "Hello ESP32 Lua!")

-- 6. Test Lecture de Fichier
print("\r\n--- 5. Test fs.read() ---")
local ok_read, content = test_call("fs.read('" .. TEST_FILE .. "')", fs.read, TEST_FILE)
if ok_read then
    print("     Contenu lu :", content)
end

-- 7. Test Copie de Fichier
print("\r\n--- 6. Test fs.copy() ---")
test_call("fs.copy('" .. TEST_FILE .. "', '" .. COPY_FILE .. "')", fs.copy, TEST_FILE, COPY_FILE)

-- 8. Test Renommage de Fichier
print("\r\n--- 7. Test fs.rename() ---")
test_call("fs.rename('" .. TEST_FILE .. "', '" .. RENAME_FILE .. "')", fs.rename, TEST_FILE, RENAME_FILE)

-- 9. Test fs.list() (Retourne une Table)
print("\r\n--- 8. Test fs.list() (Table Lua) ---")
local ok_list, file_list = test_call("fs.list('" .. TEST_DIR .. "')", fs.list, TEST_DIR)
if ok_list and type(file_list) == "table" then
    print("     Contenu du répertoire :")
    for i, item in ipairs(file_list) do
        print(string.format("     %d. %s [%s] (%d octets)", i, item.name, item.isDir and "DIR" or "FILE", item.size or 0))
    end
end

-- 10. Test fs.dir() (Affichage console)
print("\r\n--- 9. Test fs.dir() (Console) ---")
test_call("fs.dir('" .. TEST_DIR .. "')", fs.dir, TEST_DIR)

-- 11. Test Métadonnées et Espace Disque
print("\r\n--- 10. Test fs.info(), freeSpace() et hasSpace() ---")
test_call("fs.info('/')", fs.info, "/")
test_call("fs.freeSpace('/')", fs.freeSpace, "/")
test_call("fs.hasSpace(1024, '/')", fs.hasSpace, 1024, "/")

-- 12. Tests des Echecs Intentionnels (Doivent retourner false + message)
print("\r\n--- 11. Tests de gestion d'erreurs (Erreurs attendues) ---")
test_call("fs.read('/fichier_inexistant.txt')", fs.read, "/fichier_inexistant.txt")
test_call("fs.remove('/fichier_inexistant.txt')", fs.remove, "/fichier_inexistant.txt")
test_call("fs.rmdir('" .. TEST_DIR .. "')", fs.rmdir, TEST_DIR) -- Doit échouer car non vide

-- 13. Nettoyage final
print("\r\n--- 12. Nettoyage des fichiers de test ---")
test_call("fs.remove('" .. RENAME_FILE .. "')", fs.remove, RENAME_FILE)
test_call("fs.remove('" .. COPY_FILE .. "')", fs.remove, COPY_FILE)
test_call("fs.rmdir('" .. TEST_DIR .. "')", fs.rmdir, TEST_DIR)

print("\r\n===================================================================")
print("                    FIN DU TEST DU MODULE 'fs'                     ")
print("===================================================================")