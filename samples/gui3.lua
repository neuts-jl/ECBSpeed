mycyd=require("mycyd")
mycyd.init()
require("gui")

-- ============================================================================
-- 1. Initialisation de l'interface graphique
-- ============================================================================
gui.init()               -- Réinitialise l'état de la GUI
gui.setKeyboard("azerty") -- Définition du clavier virtuel en AZERTY

-- Couleur prédéfinie RGB565 (Optionnelle)
local BG_DARK = 0x10A2 

-- ============================================================================
-- 2. Création du Formulaire Principal
-- ============================================================================
gui.createForm("mainForm", BG_DARK)

-- Forme décorative d'arrière-plan du titre
gui.addShape("headerBg", "roundrect", 5, 5, 310, 30, true, 0x18E3, 5)
gui.addLabel("lblTitle", "TABLEAU DE BORD ESP32", 15, 12, 0xFFFF)

-- Contrôleur d'onglets (TabControl) - L'onglet sélectionné par défaut est le 1
local tabs = {"Mesures", "Config", "Graphique"}
gui.addTabControl("tabsMain", 5, 40, 310, 25, tabs, 1, 0xFFFF, 0x2104)

-- ============================================================================
-- 3. Ajout des Widgets sur l'Onglet 1 : "Mesures" (index 1)
-- ============================================================================

-- Jauge circulaire (Gauge)
gui.addGauge("gaugeSpeed", 10, 75, 100, 0, 100, 45, 0x07E0)
gui.setWidgetTab("gaugeSpeed", "tabsMain", 1)

-- Barre de progression
gui.addProgressBar("pbarBattery", 120, 80, 180, 20, 0, 100, 75, 0x07E0)
gui.setWidgetTab("pbarBattery", "tabsMain", 1)

-- Spinner numérique (NumericSpinner)
gui.addLabel("lblSpin", "Consigne :", 120, 115, 0xFFFF)
gui.setWidgetTab("lblSpin", "tabsMain", 1)
gui.addNumericSpinner("spinSetPoint", 190, 110, 110, 30, 0, 250, 22, 3, 0xFFFF, 0x39E7)
gui.setWidgetTab("spinSetPoint", "tabsMain", 1)

-- Interrupteur (Toggle)
gui.addToggle("togVentil", "Ventilateur", 120, 150, true, 0x07E0, 0x7800)
gui.setWidgetTab("togVentil", "tabsMain", 1)

-- Bouton d'action
gui.addButton("btnReset", "RAZ Valeurs", 120, 190, 180, 35, false, 0xFFFF, 0xF800)
gui.setWidgetTab("btnReset", "tabsMain", 1)

gui.onClick("btnReset", function(formId)
    gui.confirm("Confirmation", "Voulez-vous remettre a zero ?", function(res)
        if res then
            gui.setValue("gaugeSpeed", 0)
            gui.setValue("pbarBattery", 0)
        end
    end, "Oui", "Non")
end)

-- ============================================================================
-- 4. Ajout des Widgets sur l'Onglet 2 : "Config" (index 2)
-- ============================================================================

-- Champ de texte avec clavier virtuel
gui.addLabel("lblWifi", "SSID WiFi :", 10, 75, 0xFFFF)
gui.setWidgetTab("lblWifi", "tabsMain", 2)
gui.addTextField("txtWifi", "Saisir le SSID", 90, 70, 210, 28, "alpha", true, 0xFFFF, 0x2104)
gui.setWidgetTab("txtWifi", "tabsMain", 2)

-- Slider (Curseur)
gui.addLabel("lblLuminosite", "Luminosite :", 10, 110, 0xFFFF)
gui.setWidgetTab("lblLuminosite", "tabsMain", 2)
gui.addSlider("sldBrightness", 110, 110, 190, 30, 0, 100, 80, 0xFFE0)
gui.setWidgetTab("sldBrightness", "tabsMain", 2)
gui.onChange("sldBrightness", function(formId)
    local value=gui.getValue("sldBrightness")
    lcd.setLight(value)
end)
-- Menu déroulant (Dropdown)
local modes = {"Automatique", "Manuel", "Eco", "Veille"}
gui.addDropdown("dropMode", 110, 150, 190, 28, modes, 1, 0xFFFF, 0x2104, 3)
gui.setWidgetTab("dropMode", "tabsMain", 2)

-- Case à cocher et Boutons radio
gui.addCheckbox("chkAlerts", "Alertes SMS", 10, 185, true, 0xFFFF)
gui.setWidgetTab("chkAlerts", "tabsMain", 2)

gui.addRadioButton("radOpt1", "group1", "Mode A", 150, 185, true, 0xFFFF)
gui.setWidgetTab("radOpt1", "tabsMain", 2)
gui.addRadioButton("radOpt2", "group1", "Mode B", 230, 185, false, 0xFFFF)
gui.setWidgetTab("radOpt2", "tabsMain", 2)

-- ============================================================================
-- 5. Ajout des Widgets sur l'Onglet 3 : "Graphique" (index 3)
-- ============================================================================

-- Graphique (Graph)
local dataPoints = {10, 25, 40, 35, 55, 70, 65, 80, 95, 85, 60, 75}
gui.addGraph("graphTemp", 10, 75, 290, 140, dataPoints, "bar", 0x07FF, 0x1082)
gui.setWidgetTab("graphTemp", "tabsMain", 3)

-- ============================================================================
-- 6. Affichage et Boucle d'événements
-- ============================================================================

gui.showForm("mainForm")

