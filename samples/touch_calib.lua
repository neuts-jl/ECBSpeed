-- ==========================================
-- Calibrage tactile XPT2046
-- ==========================================
-- Touche successivement les 4 croix affichees dans les coins.
-- Le script calcule xmin/xmax/ymin/ymax bruts et les affiche
-- (a copier dans touch.setCalib(...) ou dans ton touch.init({...})
-- si tu geres la calibration ailleurs).

mycyd=require("mycyd")
mycyd.init()

local W = lcd.getScreenWidth()
local H = lcd.getScreenHeight()
local MARGIN = 20

-- Position ecran des 4 cibles (coins, avec marge)
local targets = {
    { name = "HAUT-GAUCHE",  x = MARGIN,     y = MARGIN     },
    { name = "HAUT-DROITE",  x = W - MARGIN, y = MARGIN     },
    { name = "BAS-DROITE",   x = W - MARGIN, y = H - MARGIN },
    { name = "BAS-GAUCHE",   x = MARGIN,     y = H - MARGIN },
}

local function drawCross(x, y, color)
    lcd.drawLine(x - 8, y, x + 8, y, color)
    lcd.drawLine(x, y - 8, x, y + 8, color)
end

local function waitRelease()
    -- Attend que le doigt soit leve avant de continuer,
    -- pour eviter de re-declencher la meme mesure.
    local touched = true
    while touched do
        touched = touch.readRaw()
        sys.delay(20)
    end
    sys.delay(150) -- petit debounce
end

local function sampleCorner(target)
    lcd.fillScreen(lcd.BLACK)
    lcd.setTextColor(lcd.YELLOW, lcd.BLACK)
    lcd.drawString("Touche : " .. target.name, 10, 10, 2)
    drawCross(target.x, target.y, lcd.CYAN)

    -- Moyenne de plusieurs echantillons pour stabilite
    local nsamples = 10
    local sumX, sumY, count = 0, 0, 0

    while count < nsamples do
        local touched, rawX, rawY = touch.readRaw()
        if touched then
            sumX = sumX + rawX
            sumY = sumY + rawY
            count = count + 1
        end
        sys.delay(20)
    end

    waitRelease()
    return math.floor(sumX / nsamples), math.floor(sumY / nsamples)
end

-- ==========================================
-- Sequence de calibrage
-- ==========================================
local xValues, yValues = {}, {}

for i, target in ipairs(targets) do
    local rx, ry = sampleCorner(target)
    xValues[i] = rx
    yValues[i] = ry
    print(string.format("%-14s rawX=%4d  rawY=%4d", target.name, rx, ry))
end

local xmin, xmax = xValues[1], xValues[1]
local ymin, ymax = yValues[1], yValues[1]
for i = 2, #xValues do
    if xValues[i] < xmin then xmin = xValues[i] end
    if xValues[i] > xmax then xmax = xValues[i] end
    if yValues[i] < ymin then ymin = yValues[i] end
    if yValues[i] > ymax then ymax = yValues[i] end
end

-- ==========================================
-- Extrapolation des bornes
-- ==========================================
-- Les croix sont touchees a MARGIN pixels du bord, pas au bord (0/W-1
-- ou 0/H-1). getTouch() traite pourtant xmin/xmax/ymin/ymax comme les
-- bords absolus de l'ecran. Sans extrapolation, la plage utile est donc
-- compressee et decalee : on etend ici les bornes brutes mesurees pour
-- qu'elles correspondent aux vrais bords 0 et W/H.
local function extrapolate(vmin, vmax, margin, dim)
    local span = vmax - vmin
    local usable = dim - 2 * margin
    local pad = margin * span / usable
    return math.floor(vmin - pad), math.floor(vmax + pad)
end

-- swap_xy = true (voir touch.init ci-dessus) : le canal ADC "X" du
-- controleur varie en realite avec la position Y a l'ecran, et le canal
-- "Y" avec la position X ecran. L'extrapolation doit donc utiliser la
-- dimension ecran correspondante (H pour le canal X, W pour le canal Y),
-- sinon le pad est mal proportionne sur un ecran non carre (320x240).
xmin, xmax = extrapolate(xmin, xmax, MARGIN, H)
ymin, ymax = extrapolate(ymin, ymax, MARGIN, W)

-- ==========================================
-- Resultat
-- ==========================================
touch.setCalib(xmin, xmax, ymin, ymax)

lcd.fillScreen(lcd.BLACK)
lcd.setTextColor(lcd.GREEN, lcd.BLACK)
lcd.drawString("Calibrage termine !", 10, 10, 2)
lcd.setTextColor(lcd.WHITE, lcd.BLACK)
lcd.drawString(string.format("xmin=%d xmax=%d", xmin, xmax), 10, 35, 2)
lcd.drawString(string.format("ymin=%d ymax=%d", ymin, ymax), 10, 55, 2)
lcd.drawString("Voir console sÃ©rie", 10, 80, 2)

print("========================================")
print("Resultat du calibrage :")
print(string.format("touch.setCalib(%d, %d, %d, %d)", xmin, xmax, ymin, ymax))
print("========================================")

-- ==========================================
-- Verification : touche l'ecran pour voir le point
-- s'afficher au bon endroit avec la calibration appliquee
-- ==========================================
sys.delay(1000)
lcd.fillScreen(lcd.BLACK)
lcd.setTextColor(lcd.YELLOW, lcd.BLACK)
lcd.drawString("Verification tactile", 10, 10, 2)

while true do
    local touched, x, y = touch.read()
    if touched then
        lcd.fillCircle(x, y, 3, lcd.CYAN)
        print("Touch verifie -> X:", x, "Y:", y)
    end
    sys.delay(20)
end