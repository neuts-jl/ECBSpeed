-- ===================================================================
-- TEST SUITE : MODULE WIFI
-- ===================================================================

local TEST_SSID = "NeutSSoftware"  -- Remplace par ton SSID
local TEST_PASS = "gaspard62"  -- Remplace par ton mot de passe

-- Helper pour formater et valider les résultats de fonctions
local function test_call(name, fn, ...)
    print(string.format("\r\n[TEST] Executing: %s...", name))
    local ok, res1, res2, res3 = fn(...)
    
    if ok then
        print(string.format("  -> SUCCESS (true)"))
        if res1 ~= nil then print("     Return 1:", res1) end
        if res2 ~= nil then print("     Return 2:", res2) end
        if res3 ~= nil then print("     Return 3:", res3) end
    else
        print(string.format("  -> FAILED  (false)"))
        print("     Error msg:", res1 or "No error message provided")
    end
    return ok, res1
end

print("===================================================================")
print("              DEBUT DU TEST DU MODULE LUA 'wifi'                   ")
print("===================================================================")

-- 1. Test Affichage Aide
print("\r\n--- 1. Verification de la variable _help ---")
if wifi._help then
    print("Aide disponible:\r\n" .. wifi._help)
else
    print("X Erreur: wifi._help n'est pas defini")
end

-- 2. Test fonction booleenne pure
print("\r\n--- 2. Test wifi.isConnected() (Fonction booleenne pure) ---")
local is_conn = wifi.isConnected()
print("  Statut initial :", is_conn, "(Attendu: true ou false)")

-- 3. Test de recup d'IP avant connexion (doit retourner false + err)
print("\r\n--- 3. Test wifi.ip() hors ligne (Doit echouer si deconnecte) ---")
if not is_conn then
    test_call("wifi.ip()", wifi.ip)
end

-- 4. Test wifi.scan()
print("\r\n--- 4. Test wifi.scan() (Console Output) ---")
test_call("wifi.scan()", wifi.scan)

-- 5. Test wifi.aps() (Table Lua)
print("\r\n--- 5. Test wifi.aps() (Retour de Table) ---")
local ok, aps_table = test_call("wifi.aps()", wifi.aps)
if ok and type(aps_table) == "table" then
    print(string.format("  -> %d reseau(x) trouve(s) :", #aps_table))
    for i, ap in ipairs(aps_table) do
        print(string.format("     %d. SSID: %-20s | RSSI: %d dBm | Ch: %d | Auth: %s", 
              i, ap.ssid, ap.rssi, ap.channel, ap.auth))
    end
end

-- 6. Test Connexion avec mauvais identifiants (Doit retourner false + err)
print("\r\n--- 6. Test wifi.connect() avec echec intentionnel ---")
test_call("wifi.connect('SSID_Inexistant_1234', 'badpassword')", wifi.connect)

-- 7. Test Connexion Réelle
print("\r\n--- 7. Test wifi.connect() valide ---")
local conn_ok = test_call("wifi.connect('" .. TEST_SSID .. "', '" .. TEST_PASS .. "')", wifi.connect, TEST_SSID, TEST_PASS)

if conn_ok then
    -- 8. Test Status
    print("\r\n--- 8. Test wifi.status() ---")
    test_call("wifi.status()", wifi.status)

    -- 9. Test Info (Table)
    print("\r\n--- 9. Test wifi.info() ---")
    local info_ok, info = test_call("wifi.info()", wifi.info)
    if info_ok and type(info) == "table" then
        print("  Infos de connexion :")
        print("    - Connecte :", info.connected)
        print("    - SSID     :", info.ssid)
        print("    - IP       :", info.ip)
        print("    - RSSI     :", info.rssi)
        print("    - MAC      :", info.mac)
    end

    -- 10. Test IP (Valide)
    print("\r\n--- 10. Test wifi.ip() en ligne ---")
    test_call("wifi.ip()", wifi.ip)
end

-- 11. Test Deconnexion
print("\r\n--- 11. Test wifi.disconnect() ---")
test_call("wifi.disconnect()", wifi.disconnect)

-- 12. Verification statut apres deconnexion
print("\r\n--- 12. Verification wifi.isConnected() apres deconnexion ---")
print("  Statut final :", wifi.isConnected(), "(Attendu: false)")

print("\r\n===================================================================")
print("                    FIN DU TEST DU MODULE 'wifi'                   ")
print("===================================================================")