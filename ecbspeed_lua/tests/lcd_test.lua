-- Test du module "lcd"  (src/api/ecbspeed_lcd.cpp)
-- Lancement : fs.run("/tests/lcd_test.lua")   ou   require("tests.lcd_test")
-- Sortie    : [ OK ] / [FAIL] / [SKIP] par test, puis un resume ; renvoie true si aucun echec.
-- Les tests dependant du materiel ou du reseau sont ignores (SKIP) s'ils ne sont pas disponibles.
-- ---------------------------------------------------------------------
-- Mini harness (autonome, aucune dependance)
-- ---------------------------------------------------------------------
local pass, fail, skipped = 0, 0, 0
local prev_break = sys.getBreakError()
sys.setBreakError(false) -- les API renvoient (false, "msg") au lieu de lever une erreur

local function skip(why) error({ skip = why }, 0) end
local function check(cond, msg) if not cond then error(msg or "assertion failed", 0) end end
local function eq(got, want, msg)
  if got ~= want then
    error((msg or "eq") .. ": attendu " .. tostring(want) .. ", obtenu " .. tostring(got), 0)
  end
end
-- true si l'appel leve une erreur OU renvoie false en premier resultat
local function fails(f, ...)
  local r = table.pack(pcall(f, ...))
  if not r[1] then return true end
  return r[2] == false
end
local function test(name, fn)
  local okp, err = pcall(fn)
  if okp then
    pass = pass + 1; print("[ OK ]  " .. name)
  elseif type(err) == "table" and err.skip then
    skipped = skipped + 1; print("[SKIP]  " .. name .. " (" .. err.skip .. ")")
  else
    fail = fail + 1; print("[FAIL]  " .. name .. " -> " .. tostring(err))
  end
end
local function summary(mod)
  sys.setBreakError(prev_break)
  print(string.format("== %s : %d ok, %d echec(s), %d ignore(s)", mod, pass, fail, skipped))
  return fail == 0
end
-- ---------------------------------------------------------------------

if not lcd then print("%s indisponible sur cette carte") return summary("lcd") end
local CFG = { driver = "ILI9341", mosi = 23, miso = 19, sclk = 18, cs = 15, dc = 2, rst = 4, bl = 32 }
local W, H

test("init", function()
  local ok, err = lcd.init(CFG)
  if not ok then error("init impossible: " .. tostring(err), 0) end
  W, H = lcd.getScreenWidth(), lcd.getScreenHeight()
end)
if not W then print("== lcd : ecran non initialise, tests suivants ignores") return summary("lcd") end

test("dimensions plausibles", function()
  check(W >= 128 and H >= 128, W .. "x" .. H)
end)

test("rgb : composition RGB565", function()
  eq(lcd.rgb(0, 0, 0), 0)
  eq(lcd.rgb(255, 255, 255), 0xFFFF)
  check(lcd.rgb(255, 0, 0) ~= lcd.rgb(0, 255, 0), "rouge = vert")
end)

test("constantes de couleur", function()
  for _, c in ipairs({ "BLACK", "WHITE", "RED", "GREEN", "BLUE", "YELLOW", "CYAN", "MAGENTA",
    "ORANGE", "NAVY", "DARKGREEN", "DARKCYAN", "MAROON", "PURPLE", "OLIVE", "LIGHTGREY", "DARKGREY" }) do
    check(type(lcd[c]) == "number", "lcd." .. c .. " manquante")
  end
end)

test("constantes de police", function()
  for _, f in ipairs({ "FONT_3X5", "NEATO_5X7", "FIXED_FONT_5X8", "BALLY_FONT_5X8", "ROBOTRON_FONT_7X11" }) do
    check(lcd[f] ~= nil, "lcd." .. f .. " manquante")
  end
end)

test("primitives graphiques", function()
  eq(lcd.fillScreen(lcd.BLACK), true)
  eq(lcd.drawPixel(1, 1, lcd.WHITE), true)
  eq(lcd.drawLine(0, 0, W - 1, H - 1, lcd.RED), true)
  eq(lcd.drawRect(5, 5, 50, 30, lcd.GREEN), true)
  eq(lcd.fillRect(10, 10, 20, 20, lcd.BLUE), true)
  eq(lcd.drawRoundRect(5, 40, 50, 30, 6, lcd.CYAN), true)
  eq(lcd.fillRoundRect(10, 45, 40, 20, 4, lcd.MAGENTA), true)
  eq(lcd.drawTriangle(100, 10, 140, 10, 120, 50, lcd.YELLOW), true)
  eq(lcd.fillTriangle(100, 60, 140, 60, 120, 100, lcd.ORANGE), true)
  eq(lcd.drawCircle(180, 40, 20, lcd.WHITE), true)
  eq(lcd.fillCircle(180, 40, 10, lcd.RED), true)
end)

test("dessin hors ecran sans erreur", function()
  lcd.drawPixel(-10, -10, lcd.WHITE)
  lcd.fillRect(W - 5, H - 5, 50, 50, lcd.WHITE)
end)

test("texte : police, taille, couleurs, mesures", function()
  eq(lcd.setFont(lcd.ROBOTRON_FONT_7X11), true)
  eq(lcd.setFontSize(1), true)
  eq(lcd.setTextColor(lcd.WHITE, lcd.BLACK), true)
  local w1, h1 = lcd.getTextWidth("Hello"), lcd.getTextHeight()
  lcd.setFontSize(2)
  local w2, h2 = lcd.getTextWidth("Hello"), lcd.getTextHeight()
  eq(w2, w1 * 2); eq(h2, h1 * 2)
  eq(lcd.drawString("Hello", 10, 150), true)
  lcd.setFontSize(1)
end)

test("largeur du texte proportionnelle a la longueur", function()
  lcd.setFont(lcd.FIXED_FONT_5X8); lcd.setFontSize(1)
  eq(lcd.getTextWidth("abcd"), lcd.getTextWidth("ab") * 2)
end)

test("rotation / retroeclairage / decalage", function()
  for m = 0, 3 do eq(lcd.setRotation(m), true) end
  lcd.setRotation(1)
  eq(lcd.setLight(50), true)
  eq(lcd.setLight(100), true)
  eq(lcd.setOffset(0, 0), true)
end)

test("drawBmp : fichier absent echoue", function()
  check(fails(lcd.drawBmp, "/__absent__.bmp", 0, 0), "bmp absent")
  check(fails(lcd.drawPng, "/__absent__.png", 0, 0), "png absent")
  check(fails(lcd.drawJpg, "/__absent__.jpg", 0, 0), "jpg absent")
end)

test("arguments invalides", function()
  check(fails(lcd.fillRect, 1, 2, 3), "fillRect incomplet")
  check(fails(lcd.drawString), "drawString()")
end)

return summary("lcd")
