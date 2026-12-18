-- Exemple : module hx711 (cellule de charge, lectures asynchrones non bloquantes)
-- Les callbacks sont appeles par la boucle principale : ne pas attendre avec while.
local scale = hx711.new({ dout = 16, sck = 17, gain = 128 })

scale:setScale(420.0)                    -- ajuster apres calibration (valeur brute / unite)

-- 1) Tarer (moyenne de 10 mesures), puis lire en unites
hx711.tare(scale, function(ok, v)
  if not ok then print("tare KO :", v) return end
  print("tare OK, offset =", scale:getOffset())

  hx711.getUnits(scale, function(ok2, units)
    if ok2 then print(string.format("poids : %.2f", units))
    else print("lecture KO :", units) end
  end, 5)                                 -- moyenne de 5 mesures
end, 10)

-- 2) Lecture brute simple, timeout 2 s
hx711.read(scale, function(ok, raw)
  print("brut :", ok and raw or ("erreur: " .. tostring(raw)))
end, 2000)

print("pret ?", select(2, scale:isReady()), "occupe ?", select(2, scale:isBusy()))

-- Plus tard : scale:powerDown() ; scale:close()
