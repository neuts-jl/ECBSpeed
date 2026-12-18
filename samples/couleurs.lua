mycyd=require("mycyd")
mycyd.init()

-- =====================================================================
-- Diagnostic complet des couleurs pour écran CYD / ESP32
-- =====================================================================

local function pack565(r, g, b)
    local r5 = math.floor((r * 31) / 255)
    local g6 = math.floor((g * 63) / 255)
    local b5 = math.floor((b * 31) / 255)
    return r5, g6, b5
end

local function swap16(val)
    return ((val % 256) * 256) + math.floor(val / 256)
end

-- 6 Formats de permutation des canaux
local function mode1(r, g, b) -- RGB swap
    local r5, g6, b5 = pack565(r, g, b)
    return swap16((r5 * 2048) + (g6 * 64) + b5)
end

local function mode2(r, g, b) -- BGR swap
    local r5, g6, b5 = pack565(r, g, b)
    return swap16((b5 * 2048) + (g6 * 64) + r5)
end

local function mode3(r, g, b) -- GRB swap
    local r5, g6, b5 = pack565(r, g, b)
    local g5 = math.floor((g * 31) / 255)
    local r6 = math.floor((r * 63) / 255)
    return swap16((g5 * 2048) + (r6 * 64) + b5)
end

local function mode4(r, g, b) -- BRG swap
    local r5, g6, b5 = pack565(r, g, b)
    return swap16((b5 * 2048) + (r5 * 64) + math.floor((g * 31) / 255))
end

local function mode5(r, g, b) -- RGB brut (sans swap)
    local r5, g6, b5 = pack565(r, g, b)
    return (r5 * 2048) + (g6 * 64) + b5
end

local function mode6(r, g, b) -- BGR brut (sans swap)
    local r5, g6, b5 = pack565(r, g, b)
    return (b5 * 2048) + (g6 * 64) + r5
end

-- Init CYD
cyd.init({
    mosi = 13, miso = 12, sclk = 14,
    cs = 15, dc = 2, rst = -1, bl = 21,
    touch_cs = 33, touch_int = 36
})

cyd.fillScreen(0x0000)

local modes = { mode1, mode2, mode3, mode4, mode5, mode6 }
local test_colors = {
    {255, 0, 0},    -- ROUGE
    {0, 255, 0},    -- VERT
    {0, 0, 255},    -- BLEU
    {255, 255, 0},  -- JAUNE
    {255, 255, 255} -- BLANC
}

-- Affichage des 6 lignes de test
for m_idx, fn in ipairs(modes) do
    local y = (m_idx - 1) * 35 + 5
    for c_idx, col in ipairs(test_colors) do
        local x = (c_idx - 1) * 55 + 40
        local c565 = fn(col[1], col[2], col[3])
        cyd.fillRect(x, y, 50, 28, c565)
    end
    cyd.setTextColor(modes[5](255, 255, 255), 0)
    cyd.drawString(tostring(m_idx), 10, y + 8, 2)
end