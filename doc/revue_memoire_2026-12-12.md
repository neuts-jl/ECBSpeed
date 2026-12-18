# Revue mémoire / robustesse du firmware (2026-12-12)

Sauvegarde du code avant modification : `F:\c\Applications\2026\ecbspeed_backup_2026-12-12` (303 fichiers, identique à l'original).

**Rien de ce qui suit n'a été testé sur une carte.** Les deux cibles ont été compilées (ESP32-WROOM avec BT : OK, 79 % de la flash ; Pico W2 avec BT : OK, 55 % de la flash). Les builds sont dans un dossier temporaire : le dossier `binary` n'a pas été touché, il faut relancer `ecbspeedCompil.bat` pour produire les fichiers à flasher.

## Corrigé

| # | Fichier | Problème | Correction |
|---|---------|----------|------------|
| 1 | `ecbspeed_task.cpp` | Les tâches système natives (httpd, mqtt, udp, espnow, gps, rcswitch, dio...) étaient appelées directement depuis `loop()`. Elles poussent des valeurs sur la pile Lua (table de requête, payload MQTT...). Une erreur « not enough memory » de Lua n'avait alors aucun appel protégé pour la rattraper : panic Lua, abort, **reboot de la carte**. | Chaque tâche native passe par `lua_pcall` (`runNativeProtected`). L'erreur est affichée, la carte continue. |
| 2 | `ecbspeed_httpd.cpp` | `Content-Length` sans limite : un gros POST pouvait épuiser le tas. Le corps grossissait octet par octet (fragmentation). Les buffers (corps, chemin) d'un client terminé restaient alloués jusqu'à la connexion suivante. | Corps limité à 16 Ko (réponse 413), `reserve` en une fois, libération du slot dès la fin de la requête. |
| 3 | `serial.read`, `file:read`, `bluetooth.read`, `i2c.readBytes`, `spi.transferBytes`, `encoder.toBase64/fromBase64/fromHex/crypt/fromCrypt` | Buffer `malloc` puis `lua_pushlstring`. Si Lua n'a plus de mémoire pour la chaîne, l'erreur saute le `free` : **fuite** d'un buffer entier, au pire moment. | Le buffer est un userdata Lua (`lua_newuserdatauv`) : libéré par le GC dans tous les cas. |
| 4 | `linky.lua` | Une erreur Lua dans `scan()` supprime la tâche (le firmware libère toute tâche qui échoue) et avec elle le watchdog de reboot : la carte répond au ping mais ne publie plus rien. Si l'UART ne s'ouvrait pas au démarrage, le script s'arrêtait sans aucun watchdog. | `safe_scan()` : `pcall`, erreur journalisée (`[SCAN-ERROR]`, une seule fois), reboot si l'échec dure plus longtemps que la limite du watchdog. La tâche démarre même sans UART. |

## Vérifié, sans défaut trouvé

- `webdav_server` : tous les `malloc` sont libérés sur tous les chemins (pas de Lua appelé entre les deux).
- `luaL_ref` / `luaL_unref` : callbacks gpio, mqtt, gps, hx711, rcswitch, dio, gui, task. Chaque référence est libérée au remplacement, à l'arrêt ou à la suppression.
- `new` / `delete` : i2c, spi, lcd, touch, gps, bluetooth, webdav, éditeur de texte, formulaires gui. Libérés à l'arrêt.
- `console_logs` : limité à 4 Ko. `strcpy` de `wifi.cpp` : protégé par un test de longueur.
- `ide_server` / `ide_ws` : détruits avant recréation.

## Risques restants (non corrigés)

1. **`fs.run`** garde tout le texte du script en RAM pendant son exécution, au lieu de le compiler puis de le libérer. Pour un script qui ne rend pas la main, c'est de la RAM perdue. Piste : compiler, libérer le texte, puis exécuter.
2. **Sauvegarde IDE** : le contenu existe en 3 ou 4 exemplaires en RAM (corps du POST, `arg("content")`, copie, compilation de vérification). C'est la cause la plus probable des sauvegardes ratées sur un gros fichier. Piste : limiter la taille avec un message clair.
3. **`hx711.new`** : `new RawHX711()` suivi de `if (!dev)` n'a aucun effet si l'exception est désactivée (comportement indéfini à l'échec).
4. **WebDAV GET** : si le `malloc` du buffer échoue après l'envoi des en-têtes, le client attend un corps qui n'arrive pas jusqu'au timeout.
5. **MQTT** : la taille de paquet par défaut de PubSubClient (256 octets) n'est pas changée. Un `publish` plus gros échoue.
6. **GC Lua** : aucun réglage ni `collectgarbage` périodique. Si la mémoire libre baisse au fil des heures, ajouter un `collectgarbage()` dans un script et mesurer `collectgarbage("count")`.
7. Un `.luac` est lié à la version de Lua et à l'architecture : à recompiler après chaque mise à jour du firmware.

## Cause du « ping OK mais plus de HTTP »

Non identifiée avec certitude. Hypothèses, de la plus probable à la moins probable :
- tas libre trop bas pendant une requête (maintenant rattrapé par le correctif 1 au lieu d'un reboot) ;
- tâche Linky morte, donc plus de watchdog (correctif 4) ;
- serveur `WiFiServer` bloqué après une longue coupure Wi-Fi.
Pour la suite : relever `sys.freemem()` toutes les minutes dans `linky.log` quand `DEBUG = true`.
