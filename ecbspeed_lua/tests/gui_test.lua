-- Test du module "gui"  (src/api/ecbspeed_gui.cpp)
-- Lancement : fs.run("/tests/gui_test.lua")   ou   require("tests.gui_test")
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

if not gui then print("%s indisponible sur cette carte") return summary("gui") end
local ready = lcd and lcd.init({ driver = "ILI9341", mosi = 23, miso = 19, sclk = 18, cs = 15, dc = 2, rst = 4, bl = 32 })
if not ready then print("== gui : LCD non initialise, tests ignores") return summary("gui") end

gui.init()
gui.createForm("ut", lcd.BLACK)

test("createForm / showForm", function()
  eq(gui.showForm("ut"), true)
  check(fails(gui.showForm, "absent"), "formulaire inconnu")
end)

test("addLabel / getProperty / setProperty", function()
  eq(gui.addLabel("lbl", "Texte", 5, 5, lcd.WHITE), true)
  eq(gui.getProperty("lbl", "x"), 5)
  eq(gui.setProperty("lbl", "x", 20), true)
  eq(gui.getProperty("lbl", "x"), 20)
  eq(gui.setProperty("lbl", "label", "Autre"), true)
  eq(gui.getProperty("lbl", "label"), "Autre")
end)

test("id dupliques refuses", function()
  check(fails(gui.addLabel, "lbl", "Doublon", 0, 0), "id deja utilise")
end)

test("addButton + onClick", function()
  eq(gui.addButton("btn", "OK", 5, 30, 60, 24), true)
  eq(gui.onClick("btn", function() end), true)
end)

test("checkbox : valeur initiale et setValue", function()
  gui.addCheckbox("chk", "Option", 5, 60, true)
  eq(gui.getValue("chk"), true)
  gui.setValue("chk", false)
  eq(gui.getValue("chk"), false)
end)

test("toggle / radio", function()
  eq(gui.addToggle("tgl", "T", 5, 80, false), true)
  eq(gui.addRadioButton("r1", "g", "A", 5, 100, true), true)
  eq(gui.addRadioButton("r2", "g", "B", 5, 118, false), true)
  eq(gui.getValue("tgl"), false)
end)

test("slider / progress / gauge : valeurs", function()
  gui.addSlider("sld", 5, 140, 120, 16, 0, 100, 25)
  gui.addProgressBar("bar", 5, 160, 120, 10, 0, 100, 10)
  gui.addGauge("gau", 150, 140, 60, 0, 100, 40)
  eq(gui.getValue("sld"), 25)
  gui.setValue("sld", 75); eq(gui.getValue("sld"), 75)
  gui.setValue("bar", 60); eq(gui.getValue("bar"), 60)
  gui.setValue("gau", 90); eq(gui.getValue("gau"), 90)
  eq(gui.onChange("sld", function() end), true)
end)

test("dropdown : index selectionne", function()
  eq(gui.addDropdown("dd", 150, 5, 120, 22, { "A", "B", "C" }, 2), true)
  local v = gui.getValue("dd")
  check(v == 2 or v == "B", "valeur: " .. tostring(v))
end)

test("textfield / spinner", function()
  eq(gui.addTextField("txt", "Nom", 150, 30, 120, 22, "alpha"), true)
  eq(gui.addNumericSpinner("spn", 150, 60, 80, 26, 0, 99, 5, 2), true)
  eq(gui.getValue("spn"), 5)
end)

test("formes", function()
  for _, kind in ipairs({ "rect", "roundrect", "circle", "ellipse" }) do
    eq(gui.addShape("sh_" .. kind, kind, 220, 140, 40, 30, true, lcd.RED, 4), true, kind)
  end
  check(fails(gui.addShape, "bad", "hexagone", 0, 0, 10, 10), "forme inconnue")
end)

test("onglets : TabControl + setWidgetTab", function()
  eq(gui.addTabControl("tabs", 5, 180, 200, 50, { "Un", "Deux" }, 1), true)
  eq(gui.setWidgetTab("lbl", "tabs", 1), true)
end)

test("graphique et image", function()
  eq(gui.addGraph("gr", 220, 180, 90, 50, { 1, 5, 2, 8, 3 }, "line"), true)
  local px = {}
  for i = 1, 4 * 4 do px[i] = lcd.RED end
  eq(gui.addImage("img", 280, 5, 4, 4, px), true)
end)

test("repaint", function()
  eq(gui.showCurrentForm(), true)
  eq(gui.redrawWidget("lbl"), true)
end)

test("clavier : azerty / qwerty", function()
  eq(gui.setKeyboard("azerty"), true)
  eq(gui.setKeyboard("qwerty"), true)
end)

test("start / stop du traitement tactile", function()
  eq(gui.start(), true)
  eq(gui.stop(), true)
end)

test("widget inconnu", function()
  check(fails(gui.getValue, "n_existe_pas"), "getValue")
  check(fails(gui.setValue, "n_existe_pas", 1), "setValue")
end)

gui.done()

return summary("gui")
