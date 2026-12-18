#include "ecbspeed_gui.h"
#include "ecbspeed_lcd.h"
#include "ecbspeed_touch.h"
#include <map>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <climits>

const char *gui_help_text =
    "gui        : Graphical User Interface Manager for LCD\r\n"
    "gui.init() : Call gui.done() and reset GUI state to defaults\r\n"
    "gui.done() : Free all allocated forms and widgets memory\r\n"
    "gui.start() : Start then touc process\r\n"
    "gui.stop() : Stop the touch process\r\n"
    "gui.createForm(\"id\", [bgColor])\r\n"
    "gui.showForm(\"id\") : Switch to an existing form and render it\r\n"
    "gui.setKeyboard(\"azerty\"|\"qwerty\") : Set virtual keyboard layout\r\n"
    "gui.addLabel(\"id\", \"text\", x, y, [fgColor])\r\n"
    "gui.addButton(\"id\", \"label\", x, y, w, h, [isSubmit], [fgColor], [bgColor])\r\n"
    "gui.addCheckbox(\"id\", \"label\", x, y, [checked], [fgColor])\r\n"
    "gui.addRadioButton(\"id\", \"group\", \"label\", x, y, [checked], [fgColor])\r\n"
    "gui.addToggle(\"id\", \"label\", x, y, [checked], [activeColor], [inactiveColor])\r\n"
    "gui.addDropdown(\"id\", x, y, w, h, optiodhnsTable, [selectedIndex], [fgColor], [bgColor])\r\n"
    "gui.addTextField(\"id\", \"placeholder\", x, y, w, h, [\"alpha\"|\"num\"|\"email\"|\"password\"], [required], [fgColor], [bgColor])\r\n"
    "gui.addProgressBar(\"id\", x, y, w, h, min, max, [val], [fgColor])\r\n"
    "gui.addGauge(\"id\", x, y, size, min, max, [val], [fgColor])\r\n"
    "gui.addSlider(\"id\", x, y, w, h, min, max, [val], [fgColor])\r\n"
    "gui.addNumericSpinner(\"id\", x, y, w, h, min, max, [val], [digitCount], [fgColor], [bgColor])\r\n"
    "gui.addShape(\"id\", \"rect\"|\"roundrect\"|\"circle\"|\"ellipse\", x, y, w, h, [filled], [fgColor], [cornerRadius])\r\n"
    "gui.addTabControl(\"id\", x, y, w, h, tabsTable, [selectedIndex], [fgColor], [bgColor])\r\n"
    "gui.setWidgetTab(\"widgetId\", \"tabControlId\", tabIndex, [\"formId\"]) : Assign a widget to a tab page\r\n"
    "gui.addDropdown(\"id\", x, y, w, h, optionsTable, [selectedIndex], [fgColor], [bgColor], [maxVisibleItems])\r\n"
    "gui.addGraph(\"id\", x, y, w, h, dataTable, [\"line\"|\"bar\"], [fgColor], [bgColor])\r\n"
    "gui.addImage(\"id\", x, y, w, h, pixelDataTable) : pixelDataTable is a flat w*h array of RGB565 values\r\n"
    "gui.setValue(\"id\", value, [\"formId\"]) : formId defaults to current form\r\n"
    "gui.getValue(\"id\", [\"formId\"]) : Returns value/status of widget\r\n"
    "gui.setProperty(\"id\", \"property\", value, [\"formId\"]) : property = x|y|w|h|label|fgColor|bgColor|minVal|maxVal|digitCount|group|required|visible|enabled|filled|cornerRadius\r\n"
    "gui.getProperty(\"id\", \"property\", [\"formId\"]) : Returns the requested widget property\r\n"
    "gui.onClick(\"widgetId\", function(formId)) : Register click callback for a specific widget (all)\r\n"
    "gui.onChange(\"widgetId\", function(formId)) : Register change callback for a specific widget (slider)\r\n"
    "gui.showCurrentForm() : Full repaint of the current form (clears screen and redraws every widget)\r\n"
    "gui.redrawWidget(\"id\") : Redraw only the given widget's area on the current form\r\n"
    "gui.showMessage(\"title\", \"message\") : Displays modal dialog box\r\n"
    "gui.confirm(\"title\", \"message\", function(result) ... end, [\"yesLabel\"], [\"noLabel\"]) : Modal Yes/No dialog\r\n";

extern DriverLCD *tft;

static std::map<std::string, GUIForm *> formList;
static GUIForm *currentForm = nullptr;
static bool keyboardActive = false;
static Widget *targetTextField = nullptr;
static std::string keyboardBuffer = "";
static bool keyboardShowPassword = false;
static bool creating_form = false;
static bool gui_started = false;

// Mode shared by showMessage (info, 1 button) and confirm (2 buttons)
enum MsgBoxMode
{
  MSGBOX_INFO,
  MSGBOX_CONFIRM
};

struct MessageBox
{
  bool active = false;
  MsgBoxMode mode = MSGBOX_INFO;

  int btn1X = 0, btn1Y = 0, btn1W = 0, btn1H = 0; // OK, or Yes/left in confirm mode
  int btn2X = 0, btn2Y = 0, btn2W = 0, btn2H = 0; // No/right in confirm mode
  bool hasBtn2 = false;

  lua_State *cbState = nullptr;
  int cbRef = LUA_NOREF;

  // Shared rendering: box, title, message, then 1 or 2 buttons depending on label2 (nullptr => one button).
  void showInternal(const char *title, const char *msg, MsgBoxMode m,
                    const char *label1, const char *label2)
  {
    if (!tft)
      return;
    mode = m;
    hasBtn2 = (label2 != nullptr);

    int screenW = tft->width();
    int screenH = tft->height();
    int boxW = (screenW / 3) * 2;
    int boxH = (screenH / 3) * 2;
    int boxX = (screenW - boxW) / 2;
    int boxY = (screenH - boxH) / 2;
    uint16_t boxBg = color565(40, 40, 40);

    tft->fillRect(boxX, boxY, boxW, boxH, boxBg);
    tft->drawRect(boxX, boxY, boxW, boxH, color565(255, 255, 255));

    int fontH = tft->getTextHeight();

    tft->setTextColor(color565(255, 255, 0), boxBg);
    int titleW = tft->getTextWidth(title);
    tft->drawString(title, boxX + (boxW - titleW) / 2, boxY + 15);

    tft->setTextColor(color565(255, 255, 255), boxBg);
    int msgW = tft->getTextWidth(msg);
    tft->drawString(msg, boxX + (boxW - msgW) / 2, boxY + 55);

    int btnH = 35;
    int btnY = boxY + boxH - btnH - 15;

    if (hasBtn2)
    {
      int btnW = (boxW - 30) / 2;
      btn1X = boxX + 10;
      btn1Y = btnY;
      btn1W = btnW;
      btn1H = btnH;
      btn2X = boxX + boxW - 10 - btnW;
      btn2Y = btnY;
      btn2W = btnW;
      btn2H = btnH;

      uint16_t bg1 = color565(0, 128, 0);
      tft->fillRect(btn1X, btn1Y, btn1W, btn1H, bg1);
      tft->setTextColor(color565(255, 255, 255), bg1);
      int l1W = tft->getTextWidth(label1);
      tft->drawString(label1, btn1X + (btn1W - l1W) / 2, btn1Y + (btn1H - fontH) / 2);

      uint16_t bg2 = color565(128, 0, 0);
      tft->fillRect(btn2X, btn2Y, btn2W, btn2H, bg2);
      tft->setTextColor(color565(255, 255, 255), bg2);
      int l2W = tft->getTextWidth(label2);
      tft->drawString(label2, btn2X + (btn2W - l2W) / 2, btn2Y + (btn2H - fontH) / 2);
    }
    else
    {
      int btnW = 100;
      btn1X = boxX + (boxW - btnW) / 2;
      btn1Y = btnY;
      btn1W = btnW;
      btn1H = btnH;

      uint16_t bg1 = color565(0, 128, 0);
      tft->fillRect(btn1X, btn1Y, btn1W, btn1H, bg1);
      tft->setTextColor(color565(255, 255, 255), bg1);
      int l1W = tft->getTextWidth(label1);
      tft->drawString(label1, btn1X + (btn1W - l1W) / 2, btn1Y + (btn1H - fontH) / 2);
    }

    active = true;
  }

  // gui.showMessage: info box, single "OK" button, no callback
  void show(const char *title, const char *msg)
  {
    cbState = nullptr;
    cbRef = LUA_NOREF;
    showInternal(title, msg, MSGBOX_INFO, "OK", nullptr);
  }

  // gui.confirm: 2-button box, result returned through a Lua callback
  void showConfirm(const char *title, const char *msg, const char *yesLabel, const char *noLabel,
                   lua_State *L, int callbackRef)
  {
    cbState = L;
    cbRef = callbackRef;
    showInternal(title, msg, MSGBOX_CONFIRM, yesLabel, noLabel);
  }

  bool handleClick(int touchX, int touchY)
  {
    if (!active)
      return false;

    bool hitBtn1 = (touchX >= btn1X && touchX <= (btn1X + btn1W) &&
                    touchY >= btn1Y && touchY <= (btn1Y + btn1H));
    bool hitBtn2 = hasBtn2 && (touchX >= btn2X && touchX <= (btn2X + btn2W) &&
                               touchY >= btn2Y && touchY <= (btn2Y + btn2H));

    if (hitBtn1 || hitBtn2)
    {
      active = false;
      bool result = hitBtn1; // true = OK/Yes (button 1), false = No (button 2)

      lua_State *L = cbState;
      int ref = cbRef;
      cbState = nullptr;
      cbRef = LUA_NOREF;

      if (currentForm)
      {
        currentForm->draw();
      }

      if (mode == MSGBOX_CONFIRM && L && ref != LUA_NOREF)
      {
        lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
        if (lua_isfunction(L, -1))
        {
          lua_pushboolean(L, result);
          callLuaFunction(L, 1, 0);
        }
        else
        {
          lua_pop(L, 1);
        }
        luaL_unref(L, LUA_REGISTRYINDEX, ref);
      }
      return true;
    }

    return true;
  }
};

static MessageBox currentMsgBox;

enum KeyboardMode
{
  KEYBOARD_ALPHA,
  KEYBOARD_NUM_SPEC
};
static std::string keyboardLayout = "azerty";
static bool keyboardShift = true;
static KeyboardMode keyboardMode = KEYBOARD_ALPHA;

#define CHECK_TFT_GUI() \
  if (!tft)             \
  return push_error_result(L, "LCD not initialized")
#define CHECK_CURRENT_FORM() \
  if (!currentForm)          \
  return push_error_result(L, "No form created")

// Darkens an RGB565 color for the greyed-out (disabled) look of widgets.
static uint16_t greyed_color(uint16_t c)
{
  uint8_t r = (c >> 11) & 0x1F;
  uint8_t g = (c >> 5) & 0x3F;
  uint8_t b = c & 0x1F;
  r = r / 2;
  g = g / 2;
  b = b / 2;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

// Draws an ellipse (filled or outline) centered on (cx, cy), using drawLine / drawPixel only.
static void draw_ellipse(int cx, int cy, int rx, int ry, uint16_t color, bool fill)
{
  if (!tft || rx <= 0 || ry <= 0)
    return;

  if (fill)
  {
    for (int yy = -ry; yy <= ry; yy++)
    {
      float ratio = 1.0f - ((float)(yy * yy) / (float)(ry * ry));
      if (ratio < 0.0f)
        ratio = 0.0f;
      int dx = (int)((float)rx * sqrt(ratio));
      tft->drawLine(cx - dx, cy + yy, cx + dx, cy + yy, color);
    }
  }
  else
  {
    int steps = 2 * (rx + ry);
    if (steps < 36)
      steps = 36;
    for (int i = 0; i < steps; i++)
    {
      float ang = (2.0f * 3.14159f * i) / steps;
      int x = cx + (int)(rx * cos(ang));
      int y = cy + (int)(ry * sin(ang));
      tft->drawPixel(x, y, color);
    }
  }
}

// Draws a shape (rectangle, rounded rectangle, circle, ellipse), filled or outline.
static void draw_shape(Widget &w)
{
  if (!tft)
    return;

  switch (w.shapeType)
  {
  case SHAPE_RECT:
    if (w.filled)
      tft->fillRect(w.x, w.y, w.w, w.h, w.fgColor);
    else
      tft->drawRect(w.x, w.y, w.w, w.h, w.fgColor);
    break;

  case SHAPE_ROUNDRECT:
    if (w.filled)
      tft->fillRoundRect(w.x, w.y, w.w, w.h, w.cornerRadius, w.fgColor);
    else
      tft->drawRoundRect(w.x, w.y, w.w, w.h, w.cornerRadius, w.fgColor);
    break;

  case SHAPE_CIRCLE:
  {
    int r = (w.w < w.h ? w.w : w.h) / 2;
    int cx = w.x + w.w / 2;
    int cy = w.y + w.h / 2;
    if (w.filled)
      tft->fillCircle(cx, cy, r, w.fgColor);
    else
      tft->drawCircle(cx, cy, r, w.fgColor);
    break;
  }

  case SHAPE_ELLIPSE:
  {
    int cx = w.x + w.w / 2;
    int cy = w.y + w.h / 2;
    draw_ellipse(cx, cy, w.w / 2, w.h / 2, w.fgColor, w.filled);
    break;
  }
  }
}

// Draws the tab control: headers only, the active tab is highlighted.
static void draw_tabcontrol(Widget &w)
{
  if (!tft)
    return;
  int tabCount = (int)w.tabLabels.size();
  if (tabCount <= 0)
    return;

  int tabW = w.w / tabCount;
  int txtH = tft->getTextHeight();

  for (int i = 0; i < tabCount; i++)
  {
    int tx = w.x + i * tabW;
    int tw = (i == tabCount - 1) ? (w.x + w.w - tx) : tabW;
    bool isActive = (i == w.selectedIndex);

    uint16_t tabBg = isActive ? w.bgColor : color565(40, 40, 40);
    tft->fillRect(tx, w.y, tw, w.h, tabBg);
    tft->drawRect(tx, w.y, tw, w.h, w.fgColor);

    tft->setTextColor(w.fgColor, tabBg);
    int txtW = tft->getTextWidth(w.tabLabels[i].c_str());
    tft->drawString(w.tabLabels[i].c_str(), tx + (tw - txtW) / 2, w.y + (w.h - txtH) / 2);

    if (isActive)
    {
      tft->fillRect(tx, w.y + w.h - 3, tw, 3, w.fgColor);
    }
  }
}

// Draws a graph (line or bars) from w.graphData, auto-scaled between the series min and max.
static void draw_graph(Widget &w)
{
  if (!tft || w.graphData.empty())
    return;

  tft->fillRect(w.x + 1, w.y + 1, w.w - 2, w.h - 2, w.bgColor);

  int minV = w.graphData[0];
  int maxV = w.graphData[0];
  for (int v : w.graphData)
  {
    if (v < minV)
      minV = v;
    if (v > maxV)
      maxV = v;
  }
  if (minV == maxV)
  {
    minV -= 1;
    maxV += 1;
  }

  int n = (int)w.graphData.size();
  int plotW = w.w - 4;
  int plotH = w.h - 4;
  int baseX = w.x + 2;
  int baseY = w.y + 2;

  if (w.graphStyle == GRAPH_BAR)
  {
    int barW = n > 0 ? std::max(1, plotW / n) : plotW;
    for (int i = 0; i < n; i++)
    {
      float ratio = (float)(w.graphData[i] - minV) / (float)(maxV - minV);
      int barH = (int)(ratio * plotH);
      int bx = baseX + i * barW;
      int by = baseY + (plotH - barH);
      tft->fillRect(bx, by, barW - 1 > 0 ? barW - 1 : 1, barH, w.fgColor);
    }
  }
  else
  {
    int prevX = 0, prevY = 0;
    bool has = false;
    for (int i = 0; i < n; i++)
    {
      float ratio = (float)(w.graphData[i] - minV) / (float)(maxV - minV);
      int px = baseX + (n > 1 ? (i * plotW / (n - 1)) : 0);
      int py = baseY + (int)((1.0f - ratio) * plotH);
      if (has)
        tft->drawLine(prevX, prevY, px, py, w.fgColor);
      prevX = px;
      prevY = py;
      has = true;
    }
  }
}

// Draws an RGB565 image pixel by pixel from w.imageData (flat array, row by row).
static void draw_image(Widget &w)
{
  if (!tft || w.imageData.empty() || w.w <= 0 || w.h <= 0)
    return;

  size_t expected = (size_t)w.w * (size_t)w.h;
  size_t n = std::min(expected, w.imageData.size());

  for (size_t i = 0; i < n; i++)
  {
    int px = (int)(i % (size_t)w.w);
    int py = (int)(i / (size_t)w.w);
    tft->drawPixel(w.x + px, w.y + py, w.imageData[i]);
  }
}

// Geometry of an open dropdown's list: scrolling (more options than maxVisibleItems) and placement
// (above the field when there is no room below).
static void compute_dropdown_list_geom(Widget &w, int &listY, int &listH,
                                       int &visibleCount, bool &scrollable, int &scrollBarH)
{
  int total = (int)w.options.size();
  int maxItems = (w.maxVisibleItems > 0) ? w.maxVisibleItems : total;
  visibleCount = std::min(total, maxItems);
  if (visibleCount < 1)
    visibleCount = 1;

  scrollable = total > visibleCount;
  scrollBarH = scrollable ? 14 : 0;
  listH = (2 * scrollBarH) + (visibleCount * w.h);

  int screenH = tft ? tft->height() : (w.y + w.h + listH);
  if (w.y + w.h + listH <= screenH)
  {
    listY = w.y + w.h;
  }
  else
  {
    listY = w.y - listH;
    if (listY < 0)
      listY = 0;
  }
}

static void drawArrowDown(int x, int y, int size, uint16_t color)
{
  if (!tft)
    return;
  int half = size / 2;
  for (int i = 0; i <= size; i++)
  {
    int w = size - i; // width: full at the top, tip at the bottom
    int yy = y - half + i;
    tft->drawLine(x - w / 2, yy, x + w / 2, yy, color);
  }
}

static void drawArrowUp(int x, int y, int size, uint16_t color)
{
  if (!tft)
    return;
  int half = size / 2;
  for (int i = 0; i <= size; i++)
  {
    int w = i; // width: tip at the top, full at the bottom
    int yy = y - half + i;
    tft->drawLine(x - w / 2, yy, x + w / 2, yy, color);
  }
}

// Memory cleanup and release of the Lua callback references
static void free_all_forms(lua_State *L = nullptr)
{
  creating_form = false;
  for (auto &pair : formList)
  {
    if (pair.second)
    {
      for (auto &w : pair.second->widgets)
      {
        if (L && w.onClickRef != LUA_NOREF)
        {
          luaL_unref(L, LUA_REGISTRYINDEX, w.onClickRef);
          w.onClickRef = LUA_NOREF;
        }
        if (L && w.onChangeRef != LUA_NOREF)
        {
          luaL_unref(L, LUA_REGISTRYINDEX, w.onChangeRef);
          w.onChangeRef = LUA_NOREF;
        }
      }
      delete pair.second;
    }
  }
  formList.clear();
  currentForm = nullptr;
  keyboardActive = false;
  targetTextField = nullptr;
  keyboardBuffer.clear();
  keyboardShowPassword = false;

  if (L && currentMsgBox.cbState && currentMsgBox.cbRef != LUA_NOREF)
  {
    luaL_unref(L, LUA_REGISTRYINDEX, currentMsgBox.cbRef);
  }
  currentMsgBox.active = false;
  currentMsgBox.cbState = nullptr;
  currentMsgBox.cbRef = LUA_NOREF;
}

static int lua_gui_done(lua_State *L)
{
  free_all_forms(L);
  return push_success_result(L);
}

static int lua_gui_init(lua_State *L)
{
  free_all_forms(L);

  keyboardLayout = "azerty";
  keyboardShift = true;
  keyboardMode = KEYBOARD_ALPHA;

  if (tft)
  {
    tft->fillScreen(0x0000);
  }

  return push_success_result(L);
}

static int lua_gui_start(lua_State *L)
{
  CHECK_TFT_GUI();
  CHECK_CURRENT_FORM();

  if (!touch_dev)
    return push_error_result(L, "touch device not initialized");
  gui_started = true;
  return push_success_result(L);
}

void stopGui(void)
{
  gui_started = false;
}

static int lua_gui_stop(lua_State *L)
{
  stopGui();
  return push_success_result(L);
}

static void trigger_widget_callback(lua_State *L, const std::string &formId, int luaCallBackRef)
{
  if (luaCallBackRef != LUA_NOREF)
  {
    lua_rawgeti(L, LUA_REGISTRYINDEX, luaCallBackRef);
    if (lua_isfunction(L, -1))
    {
      lua_pushstring(L, formId.c_str());
      callLuaFunction(L, 1, 0);
    }
    else
    {
      lua_pop(L, 1);
    }
  }
}

static void trigger_widget_callback_click(lua_State *L, Widget *w, const std::string &formId)
{
  if (!L || !w)
    return;
  trigger_widget_callback(L, formId, w->onClickRef);
}

static void trigger_widget_callback_change(lua_State *L, Widget *w, const std::string &formId)
{
  if (!L || !w)
    return;
  trigger_widget_callback(L, formId, w->onChangeRef);
}

static void compute_gauge_needle(const Widget &w, int val, int cx, int cy, int radius,
                                 int &nx, int &ny, int &bx1, int &by1, int &bx2, int &by2)
{
  float startAngle = 135.0f * 3.14159f / 180.0f;
  float endAngle = 405.0f * 3.14159f / 180.0f;
  float totalAngle = endAngle - startAngle;

  float valRatio = 0.0f;
  if (w.maxVal > w.minVal)
  {
    valRatio = (float)(val - w.minVal) / (float)(w.maxVal - w.minVal);
  }
  float needleAngle = startAngle + valRatio * totalAngle;

  nx = cx + (int)((radius - 10) * cos(needleAngle));
  ny = cy + (int)((radius - 10) * sin(needleAngle));

  float perpAngle = needleAngle + (3.14159f / 2.0f);
  bx1 = cx + (int)(3 * cos(perpAngle));
  by1 = cy + (int)(3 * sin(perpAngle));
  bx2 = cx - (int)(3 * cos(perpAngle));
  by2 = cy - (int)(3 * sin(perpAngle));
}

static void draw_widget_frame(Widget &w)
{
  if (!tft || !w.visible)
    return;

  // Disabled widget: fgColor/bgColor are greyed while drawing, then restored.
  uint16_t savedFg = w.fgColor;
  uint16_t savedBg = w.bgColor;
  if (!w.enabled)
  {
    w.fgColor = greyed_color(w.fgColor);
    w.bgColor = greyed_color(w.bgColor);
  }

  switch (w.type)
  {
  case WIDGET_LABEL:
    break;

  case WIDGET_BUTTON:
    tft->fillRoundRect(w.x, w.y, w.w, w.h, 4, w.bgColor);
    tft->drawRoundRect(w.x, w.y, w.w, w.h, 4, w.fgColor);
    break;

  case WIDGET_CHECKBOX:
    tft->drawRect(w.x, w.y, 20, 20, w.fgColor);
    tft->setTextColor(w.fgColor, w.bgColor);
    tft->drawString(w.label.c_str(), w.x + 26, w.y + 2);
    break;

  case WIDGET_RADIOBUTTON:
    tft->drawCircle(w.x + 10, w.y + 10, 10, w.fgColor);
    tft->setTextColor(w.fgColor, w.bgColor);
    tft->drawString(w.label.c_str(), w.x + 26, w.y + 2);
    break;

  case WIDGET_TOGGLE:
    if (!w.label.empty())
    {
      tft->setTextColor(w.fgColor, w.bgColor);
      int txtH = tft->getTextHeight();
      tft->drawString(w.label.c_str(), w.x + 50, w.y + (22 - txtH) / 2);
    }
    break;

  case WIDGET_DROPDOWN:
    tft->fillRect(w.x, w.y, w.w, w.h, w.bgColor);
    tft->drawRect(w.x, w.y, w.w, w.h, w.fgColor);
    break;

  case WIDGET_PROGRESSBAR:
    tft->drawRect(w.x, w.y, w.w, w.h, w.fgColor);
    break;

  case WIDGET_GAUGE:
  {
    int cx = w.x + w.w / 2;
    int cy = w.y + w.h / 2;
    int radius = w.w / 2 - 2;

    tft->fillRect(w.x, w.y, w.w, w.h, w.bgColor);
    tft->drawCircle(cx, cy, radius, w.fgColor);

    float startAngle = 135.0f * 3.14159f / 180.0f;
    float endAngle = 405.0f * 3.14159f / 180.0f;
    float totalAngle = endAngle - startAngle;

    int numTicks = 8;
    for (int i = 0; i <= numTicks; i++)
    {
      float ratio = (float)i / numTicks;
      float angle = startAngle + ratio * totalAngle;

      int xOuter = cx + (int)((radius - 2) * cos(angle));
      int yOuter = cy + (int)((radius - 2) * sin(angle));

      int tickLen = (i % 2 == 0) ? 6 : 3;
      int xInner = cx + (int)((radius - 2 - tickLen) * cos(angle));
      int yInner = cy + (int)((radius - 2 - tickLen) * sin(angle));

      tft->drawLine(xInner, yInner, xOuter, yOuter, color565(180, 180, 180));

      if (i % 2 == 0)
      {
        int val = w.minVal + (int)(ratio * (w.maxVal - w.minVal));
        char valStr[8];
        snprintf(valStr, sizeof(valStr), "%d", val);
        int xText = cx + (int)((radius - 14) * cos(angle)) - 4;
        int yText = cy + (int)((radius - 14) * sin(angle)) - 4;
        tft->setTextColor(w.fgColor, w.bgColor);
        tft->drawString(valStr, xText, yText);
      }
    }

    tft->fillCircle(cx, cy, 4, color565(255, 255, 255));
    tft->fillCircle(cx, cy, 2, color565(50, 50, 50));

    w.lastRenderedVal = w.intVal;
    break;
  }

  case WIDGET_SLIDER:
  {
    tft->fillRect(w.x, w.y, w.w, w.h, w.bgColor);

    int midY = w.y + (w.h / 3);
    int trackH = 4;
    tft->fillRect(w.x, midY - trackH / 2, w.w, trackH, color565(80, 80, 80));

    int numTicks = 5;
    for (int i = 0; i < numTicks; i++)
    {
      int tx = w.x + (i * (w.w - 1)) / (numTicks - 1);
      int val = w.minVal + (i * (w.maxVal - w.minVal)) / (numTicks - 1);

      tft->drawLine(tx, midY + 4, tx, midY + 8, color565(180, 180, 180));

      char valStr[8];
      snprintf(valStr, sizeof(valStr), "%d", val);
      tft->setTextColor(color565(180, 180, 180), w.bgColor);
      tft->drawString(valStr, tx - 3, midY + 10);
    }
    break;
  }

  case WIDGET_NUMERIC_SPINNER:
  {
    int btnW = w.h;
    int editW = w.w - (2 * btnW);

    int leftBtnX = w.x;
    tft->fillRoundRect(leftBtnX, w.y, btnW, w.h, 3, w.bgColor);
    tft->drawRoundRect(leftBtnX, w.y, btnW, w.h, 3, w.fgColor);
    drawArrowDown(leftBtnX + btnW / 2, w.y + w.h / 2, 10, w.fgColor);

    int editX = w.x + btnW;
    tft->drawRect(editX, w.y, editW, w.h, w.fgColor);

    int rightBtnX = w.x + w.w - btnW;
    tft->fillRoundRect(rightBtnX, w.y, btnW, w.h, 3, w.bgColor);
    tft->drawRoundRect(rightBtnX, w.y, btnW, w.h, 3, w.fgColor);
    drawArrowUp(rightBtnX + btnW / 2, w.y + w.h / 2, 10, w.fgColor);
    break;
  }

  case WIDGET_TEXTFIELD:
    tft->drawRect(w.x, w.y, w.w, w.h, w.fgColor);
    break;

  case WIDGET_SHAPE:
    draw_shape(w);
    break;

  case WIDGET_TABCONTROL:
    // All drawing (static + dynamic) is done in one pass in draw_widget_value.
    break;

  case WIDGET_GRAPH:
    tft->fillRect(w.x, w.y, w.w, w.h, w.bgColor);
    tft->drawRect(w.x, w.y, w.w, w.h, w.fgColor);
    break;

  case WIDGET_IMAGE:
    // No frame: the image fills its whole area (drawn in draw_widget_value).
    break;
  }

  w.fgColor = savedFg;
  w.bgColor = savedBg;
}

static void draw_widget_value(Widget &w)
{
  if (!tft || !w.visible)
    return;

  uint16_t savedFg = w.fgColor;
  uint16_t savedBg = w.bgColor;
  if (!w.enabled)
  {
    w.fgColor = greyed_color(w.fgColor);
    w.bgColor = greyed_color(w.bgColor);
  }

  switch (w.type)
  {
  case WIDGET_LABEL:
  {
    int txtW = tft->getTextWidth(w.label.c_str());
    int txtH = tft->getTextHeight();
    tft->fillRect(w.x, w.y, txtW, txtH, w.bgColor);
    tft->setTextColor(w.fgColor, w.bgColor);
    tft->drawString(w.label.c_str(), w.x, w.y);
    break;
  }

  case WIDGET_BUTTON:
  {
    tft->setTextColor(w.fgColor, w.bgColor);
    int txtW = tft->getTextWidth(w.label.c_str());
    int txtH = tft->getTextHeight();
    int textX = w.x + (w.w - txtW) / 2;
    int textY = w.y + (w.h - txtH) / 2;
    tft->drawString(w.label.c_str(), textX, textY);
    break;
  }

  case WIDGET_CHECKBOX:
    tft->fillRect(w.x + 2, w.y + 2, 16, 16, w.bgColor);
    if (w.checked)
    {
      tft->drawLine(w.x + 2, w.y + 2, w.x + 18, w.y + 18, w.fgColor);
      tft->drawLine(w.x + 2, w.y + 18, w.x + 18, w.y + 2, w.fgColor);
    }
    break;

  case WIDGET_TOGGLE:
  {
    uint16_t trackColor = w.checked ? w.fgColor : color565(100, 100, 100);
    uint16_t thumbColor = color565(255, 255, 255);

    tft->fillRoundRect(w.x, w.y, 44, 22, 11, trackColor);

    int thumbX = w.checked ? (w.x + 23) : (w.x + 3);
    tft->fillCircle(thumbX + 8, w.y + 11, 8, thumbColor);
    break;
  }

  case WIDGET_DROPDOWN:
  {
    int txtH = tft->getTextHeight();

    if (w.isExpanded && !w.options.empty())
    {
      int listY, listH, visibleCount, scrollBarH;
      bool scrollable;
      compute_dropdown_list_geom(w, listY, listH, visibleCount, scrollable, scrollBarH);

      int maxOffset = (int)w.options.size() - visibleCount;
      if (maxOffset < 0)
        maxOffset = 0;
      if (w.scrollOffset > maxOffset)
        w.scrollOffset = maxOffset;
      if (w.scrollOffset < 0)
        w.scrollOffset = 0;

      int curY = listY;
      uint16_t barBg = color565(50, 50, 50);

      if (scrollable)
      {
        tft->fillRect(w.x, curY, w.w, scrollBarH, barBg);
        tft->drawRect(w.x, curY, w.w, scrollBarH, w.fgColor);
        uint16_t upColor = (w.scrollOffset > 0) ? w.fgColor : color565(100, 100, 100);
        drawArrowUp(w.x + w.w / 2, curY + scrollBarH / 2, 8, upColor);
        curY += scrollBarH;
      }

      for (int i = 0; i < visibleCount; i++)
      {
        int optIdx = w.scrollOffset + i;
        int optY = curY + i * w.h;
        uint16_t itemBg = (optIdx == w.selectedIndex) ? color565(60, 60, 180) : w.bgColor;

        tft->fillRect(w.x, optY, w.w, w.h, itemBg);
        tft->drawRect(w.x, optY, w.w, w.h, w.fgColor);

        tft->setTextColor(w.fgColor, itemBg);
        tft->drawString(w.options[optIdx].c_str(), w.x + 5, optY + (w.h - txtH) / 2);
      }
      curY += visibleCount * w.h;

      if (scrollable)
      {
        tft->fillRect(w.x, curY, w.w, scrollBarH, barBg);
        tft->drawRect(w.x, curY, w.w, scrollBarH, w.fgColor);
        uint16_t downColor = (w.scrollOffset < maxOffset) ? w.fgColor : color565(100, 100, 100);
        drawArrowDown(w.x + w.w / 2, curY + scrollBarH / 2, 8, downColor);
      }
    }

    tft->fillRect(w.x + 1, w.y + 1, w.w - 2, w.h - 2, w.bgColor);

    std::string selectedText = "";
    if (!w.options.empty() && w.selectedIndex >= 0 && w.selectedIndex < (int)w.options.size())
    {
      selectedText = w.options[w.selectedIndex];
    }

    tft->setTextColor(w.fgColor, w.bgColor);
    tft->drawString(selectedText.c_str(), w.x + 5, w.y + (w.h - txtH) / 2);

    int arrowX = w.x + w.w - 15;
    int arrowY = w.y + w.h / 2 - 2;
    tft->fillTriangle(arrowX, arrowY, arrowX + 8, arrowY, arrowX + 4, arrowY + 5, w.fgColor);
    break;
  }

  case WIDGET_RADIOBUTTON:
    tft->fillCircle(w.x + 10, w.y + 10, 8, w.bgColor);
    if (w.checked)
    {
      tft->fillCircle(w.x + 10, w.y + 10, 5, w.fgColor);
    }
    break;

  case WIDGET_PROGRESSBAR:
  {
    int fillW = (w.w - 4) * (w.intVal - w.minVal) / (w.maxVal - w.minVal);
    if (fillW < 0)
      fillW = 0;
    if (fillW > w.w - 4)
      fillW = w.w - 4;
    tft->fillRect(w.x + 2, w.y + 2, fillW, w.h - 4, w.fgColor);
    tft->fillRect(w.x + 2 + fillW, w.y + 2, (w.w - 4) - fillW, w.h - 4, w.bgColor);
    break;
  }

  case WIDGET_GAUGE:
  {
    int cx = w.x + w.w / 2;
    int cy = w.y + w.h / 2;
    int radius = w.w / 2 - 2;
    int nx, ny, bx1, by1, bx2, by2;

    if (w.lastRenderedVal != INT_MIN)
    {
      compute_gauge_needle(w, w.lastRenderedVal, cx, cy, radius, nx, ny, bx1, by1, bx2, by2);
      tft->fillTriangle(bx1, by1, bx2, by2, nx, ny, w.bgColor);
    }

    compute_gauge_needle(w, w.intVal, cx, cy, radius, nx, ny, bx1, by1, bx2, by2);
    tft->fillTriangle(bx1, by1, bx2, by2, nx, ny, color565(255, 40, 40));

    tft->fillCircle(cx, cy, 4, color565(255, 255, 255));
    tft->fillCircle(cx, cy, 2, color565(50, 50, 50));

    w.lastRenderedVal = w.intVal;
    break;
  }

  case WIDGET_SLIDER:
  {
    int midY = w.y + (w.h / 3);
    int trackH = 4;

    float ratio = 0.0f;
    if (w.maxVal > w.minVal)
    {
      ratio = (float)(w.intVal - w.minVal) / (float)(w.maxVal - w.minVal);
    }
    int fillW = (int)(w.w * ratio);
    int handleX = w.x + fillW;

    // Previous cursor position (to redraw only what moves)
    int oldHandleX = handleX;
    if (w.lastRenderedVal != INT_MIN)
    {
      float oldRatio = 0.0f;
      if (w.maxVal > w.minVal)
      {
        oldRatio = (float)(w.lastRenderedVal - w.minVal) / (float)(w.maxVal - w.minVal);
      }
      oldHandleX = w.x + (int)(w.w * oldRatio);
    }

    // Affected area = union of the old and new cursor positions
    int zoneL = (oldHandleX < handleX ? oldHandleX : handleX) - 7;
    int zoneR = (oldHandleX > handleX ? oldHandleX : handleX) + 7;
    if (zoneL < w.x)
      zoneL = w.x;
    if (zoneR > w.x + w.w)
      zoneR = w.x + w.w;
    int zoneW = zoneR - zoneL;

    if (zoneW > 0)
    {
      // Erase/redraw only the affected part of the track, not the whole bar
      tft->fillRect(zoneL, midY - 7, zoneW, 15, w.bgColor);
      tft->fillRect(zoneL, midY - trackH / 2, zoneW, trackH, color565(80, 80, 80));

      int fillZoneStart = zoneL > w.x ? zoneL : w.x;
      int fillZoneEnd = zoneR < (w.x + fillW) ? zoneR : (w.x + fillW);
      if (fillZoneEnd > fillZoneStart)
      {
        tft->fillRect(fillZoneStart, midY - trackH / 2, fillZoneEnd - fillZoneStart, trackH, w.fgColor);
      }

      // The local erase above (down to midY+7, for the cursor circle) clips the top of the static ticks
      // (drawn once in draw_widget_frame), so the touched ticks must be restored.
      int numTicks = 5;
      for (int i = 0; i < numTicks; i++)
      {
        int tx = w.x + (i * (w.w - 1)) / (numTicks - 1);
        if (tx >= zoneL && tx <= zoneR)
        {
          tft->drawLine(tx, midY + 4, tx, midY + 8, color565(180, 180, 180));
        }
      }
    }

    tft->fillCircle(handleX, midY, 6, w.fgColor);
    tft->drawCircle(handleX, midY, 6, color565(255, 255, 255));

    w.lastRenderedVal = w.intVal;
    break;
  }

  case WIDGET_NUMERIC_SPINNER:
  {
    int btnW = w.h;
    int editW = w.w - (2 * btnW);
    int editX = w.x + btnW;

    tft->fillRect(editX + 1, w.y + 1, editW - 2, w.h - 2, color565(30, 30, 30));

    char fmtBuf[16];
    char valBuf[16];
    snprintf(fmtBuf, sizeof(fmtBuf), "%%0%dd", w.digitCount > 0 ? w.digitCount : 1);
    snprintf(valBuf, sizeof(valBuf), fmtBuf, w.intVal);

    tft->setTextColor(color565(255, 255, 255), color565(30, 30, 30));
    int txtW = tft->getTextWidth(valBuf);
    int txtH = tft->getTextHeight();
    tft->drawString(valBuf, editX + (editW - txtW) / 2, w.y + (w.h - txtH) / 2);
    break;
  }

  case WIDGET_TEXTFIELD:
  {
    tft->fillRect(w.x + 1, w.y + 1, w.w - 2, w.h - 2, w.bgColor);
    tft->setTextColor(w.fgColor, w.bgColor);

    std::string dispText = w.value.empty() ? w.label : w.value;
    if (w.inputType == INPUT_PASSWORD && !w.value.empty())
    {
      dispText = std::string(w.value.length(), '#');
    }

    // Visually truncate if the text is wider than the widget
    int maxAllowedW = w.w - 8;
    while (!dispText.empty() && tft->getTextWidth(dispText.c_str()) > maxAllowedW)
    {
      dispText.pop_back();
    }

    int txtH = tft->getTextHeight();
    int textY = w.y + (w.h - txtH) / 2;
    tft->drawString(dispText.c_str(), w.x + 4, textY);
    break;
  }

  case WIDGET_SHAPE:
    // Nothing to do: a shape has no dynamic "value", everything is drawn in draw_widget_frame.
    break;

  case WIDGET_TABCONTROL:
    draw_tabcontrol(w);
    break;

  case WIDGET_GRAPH:
    draw_graph(w);
    break;

  case WIDGET_IMAGE:
    draw_image(w);
    break;
  }

  w.fgColor = savedFg;
  w.bgColor = savedBg;
}

static void draw_widget(Widget &w)
{
  if (!tft)
    return;
  draw_widget_frame(w);
  draw_widget_value(w);
}

// Real bounding box of a widget, accounting for an open dropdown list (above or below, with scrollbars).
static void widget_bounds(Widget &w, int &top, int &height)
{
  if (w.type == WIDGET_DROPDOWN && w.isExpanded)
  {
    int listY, listH, visibleCount, scrollBarH;
    bool scrollable;
    compute_dropdown_list_geom(w, listY, listH, visibleCount, scrollable, scrollBarH);
    int t = std::min(w.y, listY);
    int b = std::max(w.y + w.h, listY + listH);
    top = t;
    height = b - t;
  }
  else
  {
    top = w.y;
    height = w.h;
  }
}

static void redraw_region(int rx, int ry, int rw, int rh)
{
  if (!tft || !currentForm)
    return;
  tft->fillRect(rx, ry, rw, rh, currentForm->bgColor);

  for (auto &w : currentForm->widgets)
  {
    int wTop, wh;
    widget_bounds(w, wTop, wh);
    bool intersects = (w.x < rx + rw) && (w.x + w.w > rx) &&
                      (wTop < ry + rh) && (wTop + wh > ry);
    if (intersects)
    {
      draw_widget(w);
    }
  }
}

Widget *GUIForm::findWidget(const std::string &widget_id)
{
  for (auto &w : widgets)
  {
    if (w.id == widget_id)
      return &w;
  }
  return nullptr;
}

void GUIForm::draw()
{
  if (!tft)
    return;
  tft->fillScreen(bgColor);

  for (auto &w : widgets)
  {
    w.lastRenderedVal = INT_MIN;
    draw_widget_frame(w);
  }

  for (auto &w : widgets)
  {
    if (!(w.type == WIDGET_DROPDOWN && w.isExpanded))
    {
      draw_widget_value(w);
    }
  }

  for (auto &w : widgets)
  {
    if (w.type == WIDGET_DROPDOWN && w.isExpanded)
    {
      draw_widget_value(w);
    }
  }
}

static void show_message_box(const char *title, const char *msg)
{
  currentMsgBox.show(title, msg);
}

static int keyboardFieldPrevTextW = 0;

static void draw_keyboard_textfield_frame()
{
  if (!tft)
    return;
  int screenW = tft->width();

  int fieldW = (targetTextField && targetTextField->inputType == INPUT_PASSWORD) ? (screenW - 55) : (screenW - 20);
  int fieldX = 10, fieldY = 10, fieldH = 30;

  tft->fillRect(fieldX, fieldY, fieldW, fieldH, color565(0, 0, 0));
  tft->drawRect(fieldX, fieldY, fieldW, fieldH, color565(0, 200, 255));
  keyboardFieldPrevTextW = 0;

  if (targetTextField && targetTextField->inputType == INPUT_PASSWORD)
  {
    int chkX = screenW - 40;
    int chkY = 10;
    int chkW = 30, chkH = 30;

    uint16_t chkBg = keyboardShowPassword ? color565(0, 150, 200) : color565(50, 50, 50);
    tft->fillRect(chkX, chkY, chkW, chkH, chkBg);
    tft->drawRect(chkX, chkY, chkW, chkH, color565(255, 255, 255));

    tft->drawCircle(chkX + 15, chkY + 15, 7, color565(255, 255, 255));
    tft->fillCircle(chkX + 15, chkY + 15, 3, color565(255, 255, 255));

    if (!keyboardShowPassword)
    {
      tft->drawLine(chkX + 5, chkY + 25, chkX + 25, chkY + 5, color565(255, 50, 50));
    }
  }
}

static void draw_keyboard_textfield()
{
  if (!tft || !targetTextField)
    return;

  int screenW = tft->width();
  int fieldW = (targetTextField->inputType == INPUT_PASSWORD) ? (screenW - 55) : (screenW - 20);
  int fieldX = 10;
  int fieldY = 10;
  int fieldH = 30;

  std::string dispStr = keyboardBuffer;
  if (targetTextField->inputType == INPUT_PASSWORD && !keyboardShowPassword)
  {
    dispStr = std::string(keyboardBuffer.length(), '#');
  }
  dispStr += "|";

  // Scroll left if the text overflows the keyboard input field
  int maxW = fieldW - 16;
  while (!dispStr.empty() && tft->getTextWidth(dispStr.c_str()) > maxW)
  {
    dispStr.erase(0, 1);
  }

  int fontH = tft->getTextHeight();
  int textY = fieldY + (fieldH - fontH) / 2;
  int textX = fieldX + 8;
  int txtW = tft->getTextWidth(dispStr.c_str());

  if (keyboardFieldPrevTextW > txtW)
  {
    tft->fillRect(textX + txtW, fieldY + 1, keyboardFieldPrevTextW - txtW, fieldH - 2, color565(0, 0, 0));
  }

  tft->setTextColor(color565(255, 255, 255), color565(0, 0, 0));
  tft->drawString(dispStr.c_str(), textX, textY);

  keyboardFieldPrevTextW = txtW;
}

static void draw_keyboard(InputType type)
{
  if (!tft)
    return;

  int screenW = tft->width();
  int screenH = tft->height();

  tft->fillScreen(color565(20, 20, 20));
  draw_keyboard_textfield_frame();
  draw_keyboard_textfield();

  int fontH = tft->getTextHeight();
  int startY = 45;
  int kbH = screenH - startY;

  if (type == INPUT_NUMERIC)
  {
    const char *keys[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "<-", "0", "OK"};
    int colW = (screenW - 10) / 4;
    int rowH = (kbH - 45) / 3;

    for (int i = 0; i < 12; i++)
    {
      int row = i / 4;
      int col = i % 4;
      int kx = 5 + col * colW;
      int ky = startY + row * rowH;
      int kw = colW - 4, kh = rowH - 4;

      uint16_t keyBg = (strcmp(keys[i], "OK") == 0) ? color565(0, 150, 0) : ((strcmp(keys[i], "<-") == 0) ? color565(180, 50, 50) : color565(60, 60, 60));

      tft->fillRect(kx, ky, kw, kh, keyBg);
      tft->setTextColor(color565(255, 255, 255), keyBg);

      int txtW = tft->getTextWidth(keys[i]);
      tft->drawString(keys[i], kx + (kw - txtW) / 2, ky + (kh - fontH) / 2);
    }

    int cancelY = startY + 3 * rowH;
    int cancelW = screenW - 10;
    int cancelH = kbH - (3 * rowH) - 10;
    if (cancelH > 15)
    {
      tft->fillRect(5, cancelY, cancelW, cancelH, color565(100, 100, 100));
      tft->setTextColor(color565(255, 255, 255), color565(100, 100, 100));
      int cTxtW = tft->getTextWidth("CANCEL");
      tft->drawString("CANCEL", 5 + (cancelW - cTxtW) / 2, cancelY + (cancelH - fontH) / 2);
    }
  }
  else
  {
    std::string r1, r2, r3;

    if (keyboardMode == KEYBOARD_NUM_SPEC)
    {
      r1 = "1234567890";
      r2 = "-/:;()$&@\"";
      r3 = ".,?!'#%^*+";
    }
    else if (keyboardLayout == "qwerty")
    {
      r1 = keyboardShift ? "QWERTYUIOP" : "qwertyuiop";
      r2 = keyboardShift ? "ASDFGHJKL" : "asdfghjkl";
      r3 = keyboardShift ? "ZXCVBNM" : "zxcvbnm";
    }
    else
    {
      r1 = keyboardShift ? "AZERTYUIOP" : "azertyuiop";
      r2 = keyboardShift ? "QSDFGHJKLM" : "qsdfghjklm";
      r3 = keyboardShift ? "WXCVBN" : "wxcvbn";
    }

    int keyW = (screenW - 4) / 10;
    int keyH = (kbH - 45) / 4;

    for (size_t i = 0; i < r1.length(); i++)
    {
      char str[2] = {r1[i], 0};
      int kx = 2 + i * keyW, ky = startY, kw = keyW - 2, kh = keyH - 2;
      tft->fillRect(kx, ky, kw, kh, color565(60, 60, 60));
      tft->setTextColor(color565(255, 255, 255), color565(60, 60, 60));
      int txtW = tft->getTextWidth(str);
      tft->drawString(str, kx + (kw - txtW) / 2, ky + (kh - fontH) / 2);
    }

    int offsetR2 = (screenW - (r2.length() * keyW)) / 2;
    for (size_t i = 0; i < r2.length(); i++)
    {
      char str[2] = {r2[i], 0};
      int kx = offsetR2 + i * keyW, ky = startY + keyH, kw = keyW - 2, kh = keyH - 2;
      tft->fillRect(kx, ky, kw, kh, color565(60, 60, 60));
      tft->setTextColor(color565(255, 255, 255), color565(60, 60, 60));
      int txtW = tft->getTextWidth(str);
      tft->drawString(str, kx + (kw - txtW) / 2, ky + (kh - fontH) / 2);
    }

    int offsetR3 = (screenW - (r3.length() * keyW)) / 2;
    for (size_t i = 0; i < r3.length(); i++)
    {
      char str[2] = {r3[i], 0};
      int kx = offsetR3 + i * keyW, ky = startY + (keyH * 2), kw = keyW - 2, kh = keyH - 2;
      tft->fillRect(kx, ky, kw, kh, color565(60, 60, 60));
      tft->setTextColor(color565(255, 255, 255), color565(60, 60, 60));
      int txtW = tft->getTextWidth(str);
      tft->drawString(str, kx + (kw - txtW) / 2, ky + (kh - fontH) / 2);
    }

    int yR4 = startY + (keyH * 3);
    int ctrlH = keyH - 2;

    int modeW = keyW * 2 - 2;
    uint16_t shiftBg = keyboardShift ? color565(0, 100, 200) : color565(60, 60, 60);
    tft->fillRect(2, yR4, modeW, ctrlH, shiftBg);
    tft->setTextColor(color565(255, 255, 255), shiftBg);
    const char *modeTxt = (keyboardMode == KEYBOARD_NUM_SPEC) ? "ABC" : (keyboardShift ? "SHIFT" : "shift");
    int mTxtW = tft->getTextWidth(modeTxt);
    tft->drawString(modeTxt, 2 + (modeW - mTxtW) / 2, yR4 + (ctrlH - fontH) / 2);

    int specW = keyW * 1.5 - 2;
    int specX = 2 + modeW + 2;
    tft->fillRect(specX, yR4, specW, ctrlH, color565(80, 80, 80));
    tft->setTextColor(color565(255, 255, 255), color565(80, 80, 80));
    int sTxtW = tft->getTextWidth("12#");
    tft->drawString("12#", specX + (specW - sTxtW) / 2, yR4 + (ctrlH - fontH) / 2);

    int spaceX = specX + specW + 2;
    int spaceW = keyW * 3 - 2;
    tft->fillRect(spaceX, yR4, spaceW, ctrlH, color565(70, 70, 70));
    tft->setTextColor(color565(255, 255, 255), color565(70, 70, 70));
    int spTxtW = tft->getTextWidth("SPACE");
    tft->drawString("SPACE", spaceX + (spaceW - spTxtW) / 2, yR4 + (ctrlH - fontH) / 2);

    int bsX = spaceX + spaceW + 2;
    int bsW = keyW * 1.5 - 2;
    tft->fillRect(bsX, yR4, bsW, ctrlH, color565(180, 50, 50));
    tft->setTextColor(color565(255, 255, 255), color565(180, 50, 50));
    int bsTxtW = tft->getTextWidth("<-");
    tft->drawString("<-", bsX + (bsW - bsTxtW) / 2, yR4 + (ctrlH - fontH) / 2);

    int yR5 = yR4 + ctrlH + 2;
    int actionH = kbH - (yR5 - startY) - 2;
    if (actionH > 15)
    {
      int halfW = (screenW - 6) / 2;

      tft->fillRect(2, yR5, halfW, actionH, color565(120, 50, 50));
      tft->setTextColor(color565(255, 255, 255), color565(120, 50, 50));
      int canTxtW = tft->getTextWidth("CANCEL");
      tft->drawString("CANCEL", 2 + (halfW - canTxtW) / 2, yR5 + (actionH - fontH) / 2);

      tft->fillRect(4 + halfW, yR5, halfW, actionH, color565(0, 150, 0));
      tft->setTextColor(color565(255, 255, 255), color565(0, 150, 0));
      int okTxtW = tft->getTextWidth("OK");
      tft->drawString("OK", 4 + halfW + (halfW - okTxtW) / 2, yR5 + (actionH - fontH) / 2);
    }
  }
}

static bool can_append_keyboard_char(const std::string &currentBuf, char c)
{
  if (!tft || !targetTextField)
    return false;

  int screenW = tft->width();
  int fieldW = (targetTextField->inputType == INPUT_PASSWORD) ? (screenW - 55) : (screenW - 20);
  int maxW = fieldW - 16;

  std::string testStr = currentBuf + c;
  if (targetTextField->inputType == INPUT_PASSWORD && !keyboardShowPassword)
  {
    testStr = std::string(testStr.length(), '#');
  }
  testStr += "|";

  return tft->getTextWidth(testStr.c_str()) <= maxW;
}

static bool handle_keyboard_click(int x, int y)
{
  if (!tft || !targetTextField)
    return false;

  int screenW = tft->width();
  int screenH = tft->height();

  if (targetTextField->inputType == INPUT_PASSWORD && y >= 10 && y <= 40 && x >= (screenW - 40))
  {
    keyboardShowPassword = !keyboardShowPassword;
    draw_keyboard_textfield_frame();
    draw_keyboard_textfield();
    return true;
  }

  int startY = 45;
  int kbH = screenH - startY;

  if (targetTextField->inputType == INPUT_NUMERIC)
  {
    int colW = (screenW - 10) / 4;
    int rowH = (kbH - 45) / 3;

    if (y >= startY && y < startY + (3 * rowH))
    {
      int col = (x - 5) / colW;
      int row = (y - startY) / rowH;
      int idx = row * 4 + col;

      const char *keys[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "<-", "0", "OK"};
      if (idx >= 0 && idx < 12)
      {
        if (strcmp(keys[idx], "<-") == 0)
        {
          if (!keyboardBuffer.empty())
            keyboardBuffer.pop_back();
        }
        else if (strcmp(keys[idx], "OK") == 0)
        {
          targetTextField->value = keyboardBuffer;
          keyboardActive = false;
          if (currentForm)
            currentForm->draw();
          return true;
        }
        else
        {
          if (can_append_keyboard_char(keyboardBuffer, keys[idx][0]))
          {
            keyboardBuffer += keys[idx];
          }
        }
      }
    }
    else if (y >= startY + (3 * rowH))
    {
      keyboardActive = false;
      if (currentForm)
        currentForm->draw();
      return true;
    }
  }
  else
  {
    std::string r1, r2, r3;

    if (keyboardMode == KEYBOARD_NUM_SPEC)
    {
      r1 = "1234567890";
      r2 = "-/:;()$&@\"";
      r3 = ".,?!'#%^*+";
    }
    else if (keyboardLayout == "qwerty")
    {
      r1 = keyboardShift ? "QWERTYUIOP" : "qwertyuiop";
      r2 = keyboardShift ? "ASDFGHJKL" : "asdfghjkl";
      r3 = keyboardShift ? "ZXCVBNM" : "zxcvbnm";
    }
    else
    {
      r1 = keyboardShift ? "AZERTYUIOP" : "azertyuiop";
      r2 = keyboardShift ? "QSDFGHJKLM" : "qsdfghjklm";
      r3 = keyboardShift ? "WXCVBN" : "wxcvbn";
    }

    int keyW = (screenW - 4) / 10;
    int keyH = (kbH - 45) / 4;

    if (y >= startY && y < startY + keyH)
    {
      int idx = (x - 2) / keyW;
      if (idx >= 0 && idx < (int)r1.length())
      {
        if (can_append_keyboard_char(keyboardBuffer, r1[idx]))
        {
          keyboardBuffer += r1[idx];
        }
      }
    }
    else if (y >= startY + keyH && y < startY + (keyH * 2))
    {
      int offsetR2 = (screenW - (r2.length() * keyW)) / 2;
      int idx = (x - offsetR2) / keyW;
      if (idx >= 0 && idx < (int)r2.length())
      {
        if (can_append_keyboard_char(keyboardBuffer, r2[idx]))
        {
          keyboardBuffer += r2[idx];
        }
      }
    }
    else if (y >= startY + (keyH * 2) && y < startY + (keyH * 3))
    {
      int offsetR3 = (screenW - (r3.length() * keyW)) / 2;
      int idx = (x - offsetR3) / keyW;
      if (idx >= 0 && idx < (int)r3.length())
      {
        if (can_append_keyboard_char(keyboardBuffer, r3[idx]))
        {
          keyboardBuffer += r3[idx];
        }
      }
    }
    else if (y >= startY + (keyH * 3) && y < startY + (keyH * 4))
    {
      int modeW = keyW * 2 - 2;
      int specW = keyW * 1.5 - 2;
      int specX = 2 + modeW + 2;
      int spaceX = specX + specW + 2;
      int spaceW = keyW * 3 - 2;
      int bsX = spaceX + spaceW + 2;

      if (x < modeW + 2)
      {
        if (keyboardMode == KEYBOARD_NUM_SPEC)
        {
          keyboardMode = KEYBOARD_ALPHA;
        }
        else
        {
          keyboardShift = !keyboardShift;
        }
        draw_keyboard(targetTextField->inputType);
        return true;
      }
      else if (x >= specX && x < specX + specW)
      {
        keyboardMode = (keyboardMode == KEYBOARD_NUM_SPEC) ? KEYBOARD_ALPHA : KEYBOARD_NUM_SPEC;
        draw_keyboard(targetTextField->inputType);
        return true;
      }
      else if (x >= spaceX && x < spaceX + spaceW)
      {
        if (can_append_keyboard_char(keyboardBuffer, ' '))
        {
          keyboardBuffer += " ";
        }
      }
      else if (x >= bsX)
      {
        if (!keyboardBuffer.empty())
          keyboardBuffer.pop_back();
      }
    }
    else if (y >= startY + (keyH * 4))
    {
      int halfW = (screenW - 6) / 2;
      if (x < halfW + 2)
      {
        keyboardActive = false;
        if (currentForm)
          currentForm->draw();
        return true;
      }
      else
      {
        targetTextField->value = keyboardBuffer;
        keyboardActive = false;
        if (currentForm)
          currentForm->draw();
        return true;
      }
    }
  }

  draw_keyboard_textfield();
  return true;
}

bool GUIForm::handleDown(int touchX, int touchY, lua_State *L)
{
  return false;
}

bool GUIForm::handleMove(int touchX, int touchY, lua_State *L)
{
  if (currentMsgBox.active || keyboardActive)
    return false;
  for (auto &w : widgets)
  {
    if (!w.visible || !w.enabled)
      continue;

    if (touchX >= w.x && touchX <= (w.x + w.w) && touchY >= w.y && touchY <= (w.y + w.h))
    {
      if (w.type == WIDGET_SLIDER)
      {
        int relativeX = touchX - w.x;
        w.intVal = w.minVal + (relativeX * (w.maxVal - w.minVal) / w.w);
        if (w.intVal < w.minVal)
          w.intVal = w.minVal;
        if (w.intVal > w.maxVal)
          w.intVal = w.maxVal;
        draw_widget_value(w);
        trigger_widget_callback_change(L, &w, id);
        return true;
      }
    }
  }
  return false;
}

bool GUIForm::handleUp(int touchX, int touchY, lua_State *L)
{
  return false;
}

bool GUIForm::handleClick(int touchX, int touchY, lua_State *L)
{
  if (currentMsgBox.active)
  {
    return currentMsgBox.handleClick(touchX, touchY);
  }

  if (keyboardActive)
  {
    return handle_keyboard_click(touchX, touchY);
  }

  for (auto &w : widgets)
  {
    if (w.type == WIDGET_DROPDOWN && w.isExpanded)
    {
      int wTop, wh;
      widget_bounds(w, wTop, wh);

      if (touchX >= w.x && touchX <= (w.x + w.w) && touchY >= wTop && touchY <= (wTop + wh))
      {
        int listY, listH, visibleCount, scrollBarH;
        bool scrollable;
        compute_dropdown_list_geom(w, listY, listH, visibleCount, scrollable, scrollBarH);
        int maxOffset = (int)w.options.size() - visibleCount;
        if (maxOffset < 0)
          maxOffset = 0;

        if (touchY >= w.y && touchY < w.y + w.h)
        {
          // Click on the closed field itself: close without selecting.
          w.isExpanded = false;
          redraw_region(w.x, wTop, w.w, wh);
          return true;
        }

        if (touchY >= listY && touchY < listY + listH)
        {
          int rel = touchY - listY;

          if (scrollable && rel < scrollBarH)
          {
            if (w.scrollOffset > 0)
              w.scrollOffset--;
            draw_widget_value(w);
            return true;
          }

          int afterTop = rel - (scrollable ? scrollBarH : 0);
          int itemsH = visibleCount * w.h;

          if (afterTop >= 0 && afterTop < itemsH)
          {
            int idx = w.scrollOffset + (afterTop / w.h);
            if (idx >= 0 && idx < (int)w.options.size())
            {
              w.selectedIndex = idx;
              w.value = w.options[idx];
            }
            w.isExpanded = false;
            redraw_region(w.x, wTop, w.w, wh);
            trigger_widget_callback_click(L, &w, id);
            return true;
          }

          if (scrollable)
          {
            // Bottom scrollbar
            if (w.scrollOffset < maxOffset)
              w.scrollOffset++;
            draw_widget_value(w);
            return true;
          }
        }
      }

      // Click outside: close the list.
      w.isExpanded = false;
      redraw_region(w.x, wTop, w.w, wh);
      return true;
    }
  }

  for (auto &w : widgets)
  {
    if (!w.visible || !w.enabled)
      continue;

    if (touchX >= w.x && touchX <= (w.x + w.w) && touchY >= w.y && touchY <= (w.y + w.h))
    {

      if (w.type == WIDGET_TABCONTROL)
      {
        int tabCount = (int)w.tabLabels.size();
        if (tabCount > 0)
        {
          int tabW = w.w / tabCount;
          int idx = (tabW > 0) ? (touchX - w.x) / tabW : 0;
          if (idx >= tabCount)
            idx = tabCount - 1;
          if (idx < 0)
            idx = 0;

          w.selectedIndex = idx;
          for (auto &other : widgets)
          {
            if (other.parentTab == w.id)
            {
              other.visible = (other.tabIndex == idx);
            }
          }
          draw(); // many widgets change visibility: full form redraw
          trigger_widget_callback_click(L, &w, id);
          return true;
        }
        return true;
      }

      if (w.type == WIDGET_CHECKBOX)
      {
        w.checked = !w.checked;
        draw_widget_value(w);
        trigger_widget_callback_click(L, &w, id);
        return true;
      }

      if (w.type == WIDGET_TOGGLE)
      {
        w.checked = !w.checked;
        draw_widget_value(w);
        trigger_widget_callback_click(L, &w, id);
        return true;
      }

      if (w.type == WIDGET_DROPDOWN)
      {
        w.isExpanded = !w.isExpanded;
        draw_widget_value(w);
        trigger_widget_callback_click(L, &w, id);
        return true;
      }

      if (w.type == WIDGET_RADIOBUTTON)
      {
        for (auto &other : widgets)
        {
          if (other.type == WIDGET_RADIOBUTTON && other.group == w.group)
          {
            if (other.checked)
            {
              other.checked = false;
              draw_widget_value(other);
            }
          }
        }
        w.checked = true;
        draw_widget_value(w);
        trigger_widget_callback_click(L, &w, id);
        return true;
      }

      if (w.type == WIDGET_SLIDER)
      {
        int relativeX = touchX - w.x;
        w.intVal = w.minVal + (relativeX * (w.maxVal - w.minVal) / w.w);
        if (w.intVal < w.minVal)
          w.intVal = w.minVal;
        if (w.intVal > w.maxVal)
          w.intVal = w.maxVal;
        draw_widget_value(w);
        trigger_widget_callback_change(L, &w, id);
        trigger_widget_callback_click(L, &w, id);
        return true;
      }

      if (w.type == WIDGET_NUMERIC_SPINNER)
      {
        int btnW = w.h;
        if (touchX <= (w.x + btnW))
        {
          if (w.intVal > w.minVal)
          {
            w.intVal--;
            draw_widget_value(w);
            trigger_widget_callback_click(L, &w, id);
          }
          return true;
        }
        else if (touchX >= (w.x + w.w - btnW))
        {
          if (w.intVal < w.maxVal)
          {
            w.intVal++;
            draw_widget_value(w);
            trigger_widget_callback_click(L, &w, id);
          }
          return true;
        }
        return true;
      }

      if (w.type == WIDGET_TEXTFIELD)
      {
        keyboardActive = true;
        targetTextField = &w;
        keyboardBuffer = w.value;
        keyboardShowPassword = false;
        keyboardShift = true;
        keyboardMode = KEYBOARD_ALPHA;
        draw_keyboard(w.inputType);
        trigger_widget_callback_click(L, &w, id);
        return true;
      }

      if (w.type == WIDGET_BUTTON)
      {
        if (w.isSubmit)
        {
          for (auto &chk : widgets)
          {
            if (chk.type == WIDGET_TEXTFIELD && chk.required && chk.value.empty())
            {
              show_message_box("Validation Error", ("Required: " + chk.label).c_str());
              return true;
            }
          }
        }
        trigger_widget_callback_click(L, &w, id);
        return true;
      }
    }
  }
  return false;
}

// ----- LUA API IMPLEMENTATION ----- //

static int lua_gui_setKeyboard(lua_State *L)
{
  const char *layout = luaL_checkstring(L, 1);
  if (strcmp(layout, "qwerty") == 0)
  {
    keyboardLayout = "qwerty";
  }
  else
  {
    keyboardLayout = "azerty";
  }
  return push_success_result(L);
}

static GUIForm *resolve_target_form(lua_State *L, int idx, bool &notFound)
{
  notFound = false;
  if (lua_isnoneornil(L, idx))
  {
    return currentForm;
  }
  const char *formId = luaL_checkstring(L, idx);
  auto it = formList.find(formId);
  if (it == formList.end())
  {
    notFound = true;
    return nullptr;
  }
  return it->second;
}

enum WidgetProperty
{
  PROP_UNKNOWN,
  PROP_X,
  PROP_Y,
  PROP_W,
  PROP_H,
  PROP_LABEL,
  PROP_FGCOLOR,
  PROP_BGCOLOR,
  PROP_MINVAL,
  PROP_MAXVAL,
  PROP_DIGITCOUNT,
  PROP_GROUP,
  PROP_REQUIRED,
  PROP_VISIBLE,
  PROP_ENABLED,
  PROP_FILLED,
  PROP_CORNERRADIUS,
  PROP_MAXVISIBLEITEMS
};

static WidgetProperty property_from_string(const char *name)
{
  if (strcmp(name, "x") == 0)
    return PROP_X;
  if (strcmp(name, "y") == 0)
    return PROP_Y;
  if (strcmp(name, "w") == 0)
    return PROP_W;
  if (strcmp(name, "h") == 0)
    return PROP_H;
  if (strcmp(name, "label") == 0)
    return PROP_LABEL;
  if (strcmp(name, "fgColor") == 0)
    return PROP_FGCOLOR;
  if (strcmp(name, "bgColor") == 0)
    return PROP_BGCOLOR;
  if (strcmp(name, "minVal") == 0)
    return PROP_MINVAL;
  if (strcmp(name, "maxVal") == 0)
    return PROP_MAXVAL;
  if (strcmp(name, "digitCount") == 0)
    return PROP_DIGITCOUNT;
  if (strcmp(name, "group") == 0)
    return PROP_GROUP;
  if (strcmp(name, "required") == 0)
    return PROP_REQUIRED;
  if (strcmp(name, "visible") == 0)
    return PROP_VISIBLE;
  if (strcmp(name, "enabled") == 0)
    return PROP_ENABLED;
  if (strcmp(name, "filled") == 0)
    return PROP_FILLED;
  if (strcmp(name, "cornerRadius") == 0)
    return PROP_CORNERRADIUS;
  if (strcmp(name, "maxVisibleItems") == 0)
    return PROP_MAXVISIBLEITEMS;
  return PROP_UNKNOWN;
}

static int lua_gui_createForm(lua_State *L)
{
  const char *id = luaL_checkstring(L, 1);
  uint16_t bg = luaL_optinteger(L, 2, 0x0000);

  if (formList.find(id) == formList.end())
  {
    formList[id] = new GUIForm(id, bg);
  }
  creating_form = true;
  currentForm = formList[id];
  return push_success_result(L);
}

static int lua_gui_showForm(lua_State *L)
{
  CHECK_TFT_GUI();
  const char *id = luaL_checkstring(L, 1);
  if (formList.find(id) != formList.end())
  {
    currentForm = formList[id];
    creating_form = false;
    currentForm->draw();
    return push_success_result(L);
  }
  return push_error_result(L, "Form not found");
}

static int lua_gui_addLabel(lua_State *L)
{
  CHECK_CURRENT_FORM();
  Widget w;
  w.type = WIDGET_LABEL;
  w.id = luaL_checkstring(L, 1);
  w.label = luaL_checkstring(L, 2);
  w.x = luaL_checkinteger(L, 3);
  w.y = luaL_checkinteger(L, 4);
  w.fgColor = luaL_optinteger(L, 5, 0xFFFF);
  w.bgColor = currentForm->bgColor;
  currentForm->addWidget(w);
  return push_success_result(L);
}

static int lua_gui_addButton(lua_State *L)
{
  CHECK_CURRENT_FORM();
  Widget w;
  w.type = WIDGET_BUTTON;
  w.id = luaL_checkstring(L, 1);
  w.label = luaL_checkstring(L, 2);
  w.x = luaL_checkinteger(L, 3);
  w.y = luaL_checkinteger(L, 4);
  w.w = luaL_checkinteger(L, 5);
  w.h = luaL_checkinteger(L, 6);
  w.isSubmit = lua_toboolean(L, 7);
  w.fgColor = luaL_optinteger(L, 8, 0xFFFF);
  w.bgColor = luaL_optinteger(L, 9, 0x001F);
  currentForm->addWidget(w);
  return push_success_result(L);
}

static int lua_gui_addCheckbox(lua_State *L)
{
  CHECK_CURRENT_FORM();
  Widget w;
  w.type = WIDGET_CHECKBOX;
  w.id = luaL_checkstring(L, 1);
  w.label = luaL_checkstring(L, 2);
  w.x = luaL_checkinteger(L, 3);
  w.y = luaL_checkinteger(L, 4);
  w.w = 100;
  w.h = 20;
  w.checked = lua_toboolean(L, 5);
  w.fgColor = luaL_optinteger(L, 6, 0xFFFF);
  w.bgColor = currentForm->bgColor;
  currentForm->addWidget(w);
  return push_success_result(L);
}

static int lua_gui_addToggle(lua_State *L)
{
  CHECK_CURRENT_FORM();
  Widget w;
  w.type = WIDGET_TOGGLE;
  w.id = luaL_checkstring(L, 1);
  w.label = luaL_optstring(L, 2, "");
  w.x = luaL_checkinteger(L, 3);
  w.y = luaL_checkinteger(L, 4);
  w.w = 44;
  w.h = 22;
  w.checked = lua_toboolean(L, 5);
  w.fgColor = luaL_optinteger(L, 6, 0x07E0);
  w.bgColor = currentForm->bgColor;
  currentForm->addWidget(w);
  return push_success_result(L);
}

static int lua_gui_addDropdown(lua_State *L)
{
  CHECK_CURRENT_FORM();
  Widget w;
  w.type = WIDGET_DROPDOWN;
  w.id = luaL_checkstring(L, 1);
  w.x = luaL_checkinteger(L, 2);
  w.y = luaL_checkinteger(L, 3);
  w.w = luaL_checkinteger(L, 4);
  w.h = luaL_checkinteger(L, 5);

  luaL_checktype(L, 6, LUA_TTABLE);
  int len = lua_rawlen(L, 6);
  for (int i = 1; i <= len; i++)
  {
    lua_rawgeti(L, 6, i);
    if (lua_isstring(L, -1))
    {
      w.options.push_back(lua_tostring(L, -1));
    }
    lua_pop(L, 1);
  }

  w.selectedIndex = luaL_optinteger(L, 7, 1) - 1;
  if (w.selectedIndex < 0)
    w.selectedIndex = 0;

  w.fgColor = luaL_optinteger(L, 8, 0xFFFF);
  w.bgColor = luaL_optinteger(L, 9, 0x2104);
  w.isExpanded = false;
  w.maxVisibleItems = luaL_optinteger(L, 10, 5);
  w.scrollOffset = 0;

  if (!w.options.empty() && w.selectedIndex < (int)w.options.size())
  {
    w.value = w.options[w.selectedIndex];
  }

  currentForm->addWidget(w);
  return push_success_result(L);
}

static int lua_gui_addRadioButton(lua_State *L)
{
  CHECK_CURRENT_FORM();
  Widget w;
  w.type = WIDGET_RADIOBUTTON;
  w.id = luaL_checkstring(L, 1);
  w.group = luaL_checkstring(L, 2);
  w.label = luaL_checkstring(L, 3);
  w.x = luaL_checkinteger(L, 4);
  w.y = luaL_checkinteger(L, 5);
  w.w = 100;
  w.h = 20;
  w.checked = lua_toboolean(L, 6);
  w.fgColor = luaL_optinteger(L, 7, 0xFFFF);
  w.bgColor = currentForm->bgColor;
  currentForm->addWidget(w);
  return push_success_result(L);
}

static int lua_gui_addTextField(lua_State *L)
{
  CHECK_CURRENT_FORM();
  Widget w;
  w.type = WIDGET_TEXTFIELD;
  w.id = luaL_checkstring(L, 1);
  w.label = luaL_checkstring(L, 2);
  w.x = luaL_checkinteger(L, 3);
  w.y = luaL_checkinteger(L, 4);
  w.w = luaL_checkinteger(L, 5);
  w.h = luaL_checkinteger(L, 6);

  const char *typeStr = luaL_optstring(L, 7, "alpha");
  if (strcmp(typeStr, "num") == 0)
    w.inputType = INPUT_NUMERIC;
  else if (strcmp(typeStr, "email") == 0)
    w.inputType = INPUT_EMAIL;
  else if (strcmp(typeStr, "password") == 0)
    w.inputType = INPUT_PASSWORD;
  else
    w.inputType = INPUT_ALPHA;

  w.required = lua_toboolean(L, 8);
  w.fgColor = luaL_optinteger(L, 9, 0xFFFF);
  w.bgColor = luaL_optinteger(L, 10, 0x0000);
  currentForm->addWidget(w);
  return push_success_result(L);
}

static int lua_gui_addProgressBar(lua_State *L)
{
  CHECK_CURRENT_FORM();
  Widget w;
  w.type = WIDGET_PROGRESSBAR;
  w.id = luaL_checkstring(L, 1);
  w.x = luaL_checkinteger(L, 2);
  w.y = luaL_checkinteger(L, 3);
  w.w = luaL_checkinteger(L, 4);
  w.h = luaL_checkinteger(L, 5);
  w.minVal = luaL_checkinteger(L, 6);
  w.maxVal = luaL_checkinteger(L, 7);
  w.intVal = luaL_optinteger(L, 8, w.minVal);
  w.fgColor = luaL_optinteger(L, 9, 0x07E0);
  w.bgColor = currentForm->bgColor;
  currentForm->addWidget(w);
  return push_success_result(L);
}

static int lua_gui_addGauge(lua_State *L)
{
  CHECK_CURRENT_FORM();
  Widget w;
  w.type = WIDGET_GAUGE;
  w.id = luaL_checkstring(L, 1);
  w.x = luaL_checkinteger(L, 2);
  w.y = luaL_checkinteger(L, 3);
  w.w = luaL_checkinteger(L, 4);
  w.h = w.w;
  w.minVal = luaL_checkinteger(L, 5);
  w.maxVal = luaL_checkinteger(L, 6);
  w.intVal = luaL_optinteger(L, 7, w.minVal);
  w.fgColor = luaL_optinteger(L, 8, 0xF800);
  w.bgColor = currentForm->bgColor;
  currentForm->addWidget(w);
  return push_success_result(L);
}

static int lua_gui_addSlider(lua_State *L)
{
  CHECK_CURRENT_FORM();
  Widget w;
  w.type = WIDGET_SLIDER;
  w.id = luaL_checkstring(L, 1);
  w.x = luaL_checkinteger(L, 2);
  w.y = luaL_checkinteger(L, 3);
  w.w = luaL_checkinteger(L, 4);
  w.h = luaL_checkinteger(L, 5);
  w.minVal = luaL_checkinteger(L, 6);
  w.maxVal = luaL_checkinteger(L, 7);
  w.intVal = luaL_optinteger(L, 8, w.minVal);
  w.fgColor = luaL_optinteger(L, 9, 0xFFFF);
  w.bgColor = currentForm->bgColor;
  currentForm->addWidget(w);
  return push_success_result(L);
}

static int lua_gui_addNumericSpinner(lua_State *L)
{
  CHECK_CURRENT_FORM();
  Widget w;
  w.type = WIDGET_NUMERIC_SPINNER;
  w.id = luaL_checkstring(L, 1);
  w.x = luaL_checkinteger(L, 2);
  w.y = luaL_checkinteger(L, 3);
  w.w = luaL_checkinteger(L, 4);
  w.h = luaL_checkinteger(L, 5);
  w.minVal = luaL_checkinteger(L, 6);
  w.maxVal = luaL_checkinteger(L, 7);
  w.intVal = luaL_optinteger(L, 8, w.minVal);
  w.digitCount = luaL_optinteger(L, 9, 3);
  w.fgColor = luaL_optinteger(L, 10, 0xFFFF);
  w.bgColor = luaL_optinteger(L, 11, color565(60, 60, 60));
  currentForm->addWidget(w);
  return push_success_result(L);
}

static ShapeType shape_type_from_string(const char *s)
{
  if (strcmp(s, "roundrect") == 0)
    return SHAPE_ROUNDRECT;
  if (strcmp(s, "circle") == 0)
    return SHAPE_CIRCLE;
  if (strcmp(s, "ellipse") == 0)
    return SHAPE_ELLIPSE;
  return SHAPE_RECT;
}

// gui.addShape("id", "rect"|"roundrect"|"circle"|"ellipse", x, y, w, h, [filled], [fgColor], [cornerRadius])
static int lua_gui_addShape(lua_State *L)
{
  CHECK_CURRENT_FORM();
  Widget w;
  w.type = WIDGET_SHAPE;
  w.id = luaL_checkstring(L, 1);
  w.shapeType = shape_type_from_string(luaL_checkstring(L, 2));
  w.x = luaL_checkinteger(L, 3);
  w.y = luaL_checkinteger(L, 4);
  w.w = luaL_checkinteger(L, 5);
  w.h = luaL_checkinteger(L, 6);
  w.filled = lua_isnoneornil(L, 7) ? true : (bool)lua_toboolean(L, 7);
  w.fgColor = luaL_optinteger(L, 8, 0xFFFF);
  w.bgColor = currentForm->bgColor;
  w.cornerRadius = luaL_optinteger(L, 9, 4);
  currentForm->addWidget(w);
  return push_success_result(L);
}

// gui.addTabControl("id", x, y, w, h, tabsTable, [selectedIndex], [fgColor], [bgColor])
static int lua_gui_addTabControl(lua_State *L)
{
  CHECK_CURRENT_FORM();
  Widget w;
  w.type = WIDGET_TABCONTROL;
  w.id = luaL_checkstring(L, 1);
  w.x = luaL_checkinteger(L, 2);
  w.y = luaL_checkinteger(L, 3);
  w.w = luaL_checkinteger(L, 4);
  w.h = luaL_checkinteger(L, 5);

  luaL_checktype(L, 6, LUA_TTABLE);
  int len = lua_rawlen(L, 6);
  for (int i = 1; i <= len; i++)
  {
    lua_rawgeti(L, 6, i);
    if (lua_isstring(L, -1))
    {
      w.tabLabels.push_back(lua_tostring(L, -1));
    }
    lua_pop(L, 1);
  }

  w.selectedIndex = luaL_optinteger(L, 7, 1) - 1;
  if (w.selectedIndex < 0)
    w.selectedIndex = 0;
  w.fgColor = luaL_optinteger(L, 8, 0xFFFF);
  w.bgColor = luaL_optinteger(L, 9, currentForm->bgColor);
  currentForm->addWidget(w);
  return push_success_result(L);
}

// gui.setWidgetTab("widgetId", "tabControlId", tabIndex, ["formId"])
// Attaches an existing widget to a tabcontrol page: visible only when that page is selected.
static int lua_gui_setWidgetTab(lua_State *L)
{
  const char *id = luaL_checkstring(L, 1);
  const char *tabControlId = luaL_checkstring(L, 2);
  int tabIndex = luaL_checkinteger(L, 3) - 1; // received 1-based from Lua

  bool notFound = false;
  GUIForm *form = resolve_target_form(L, 4, notFound);
  if (notFound)
    return push_error_result(L, "Form not found");
  if (!form)
    return push_error_result(L, "No form created");

  Widget *w = form->findWidget(id);
  if (!w)
    return push_error_result(L, "Widget not found");

  Widget *tc = form->findWidget(tabControlId);
  if (!tc || tc->type != WIDGET_TABCONTROL)
    return push_error_result(L, "TabControl not found");

  w->parentTab = tabControlId;
  w->tabIndex = tabIndex;
  w->visible = (tabIndex == tc->selectedIndex);

  if (form == currentForm && !creating_form)
  {
    int wTop, wh;
    widget_bounds(*w, wTop, wh);
    redraw_region(w->x, wTop, w->w, wh);
  }
  return push_success_result(L);
}

// gui.addGraph("id", x, y, w, h, dataTable, ["line"|"bar"], [fgColor], [bgColor])
static int lua_gui_addGraph(lua_State *L)
{
  CHECK_CURRENT_FORM();
  Widget w;
  w.type = WIDGET_GRAPH;
  w.id = luaL_checkstring(L, 1);
  w.x = luaL_checkinteger(L, 2);
  w.y = luaL_checkinteger(L, 3);
  w.w = luaL_checkinteger(L, 4);
  w.h = luaL_checkinteger(L, 5);

  if (lua_istable(L, 6))
  {
    int len = lua_rawlen(L, 6);
    for (int i = 1; i <= len; i++)
    {
      lua_rawgeti(L, 6, i);
      w.graphData.push_back((int)luaL_optinteger(L, -1, 0));
      lua_pop(L, 1);
    }
  }

  const char *styleStr = luaL_optstring(L, 7, "line");
  w.graphStyle = (strcmp(styleStr, "bar") == 0) ? GRAPH_BAR : GRAPH_LINE;
  w.fgColor = luaL_optinteger(L, 8, 0x07E0);
  w.bgColor = luaL_optinteger(L, 9, color565(20, 20, 20));
  currentForm->addWidget(w);
  return push_success_result(L);
}

// gui.addImage("id", x, y, w, h, pixelDataTable)
// pixelDataTable: flat array of w*h RGB565 values, row by row.
static int lua_gui_addImage(lua_State *L)
{
  CHECK_CURRENT_FORM();
  Widget w;
  w.type = WIDGET_IMAGE;
  w.id = luaL_checkstring(L, 1);
  w.x = luaL_checkinteger(L, 2);
  w.y = luaL_checkinteger(L, 3);
  w.w = luaL_checkinteger(L, 4);
  w.h = luaL_checkinteger(L, 5);

  if (lua_istable(L, 6))
  {
    int len = lua_rawlen(L, 6);
    w.imageData.reserve(len);
    for (int i = 1; i <= len; i++)
    {
      lua_rawgeti(L, 6, i);
      w.imageData.push_back((uint16_t)luaL_optinteger(L, -1, 0));
      lua_pop(L, 1);
    }
  }

  w.bgColor = currentForm->bgColor;
  currentForm->addWidget(w);
  return push_success_result(L);
}

static int lua_gui_setValue(lua_State *L)
{
  const char *id = luaL_checkstring(L, 1);

  bool notFound = false;
  GUIForm *form = resolve_target_form(L, 3, notFound);
  if (notFound)
    return push_error_result(L, "Form not found");
  if (!form)
    return push_error_result(L, "No form created");

  Widget *w = form->findWidget(id);
  if (!w)
    return push_error_result(L, "Widget not found");

  if (w->type == WIDGET_DROPDOWN)
  {
    if (lua_isnumber(L, 2))
    {
      int idx = lua_tointeger(L, 2) - 1;
      if (idx >= 0 && idx < (int)w->options.size())
      {
        w->selectedIndex = idx;
        w->value = w->options[idx];
      }
    }
    else if (lua_isstring(L, 2))
    {
      std::string val = lua_tostring(L, 2);
      for (size_t i = 0; i < w->options.size(); i++)
      {
        if (w->options[i] == val)
        {
          w->selectedIndex = i;
          w->value = val;
          break;
        }
      }
    }
  }
  else if (w->type == WIDGET_GRAPH)
  {
    if (lua_istable(L, 2))
    {
      w->graphData.clear();
      int len = lua_rawlen(L, 2);
      for (int i = 1; i <= len; i++)
      {
        lua_rawgeti(L, 2, i);
        w->graphData.push_back((int)luaL_optinteger(L, -1, 0));
        lua_pop(L, 1);
      }
    }
  }
  else if (w->type == WIDGET_IMAGE)
  {
    if (lua_istable(L, 2))
    {
      w->imageData.clear();
      int len = lua_rawlen(L, 2);
      w->imageData.reserve(len);
      for (int i = 1; i <= len; i++)
      {
        lua_rawgeti(L, 2, i);
        w->imageData.push_back((uint16_t)luaL_optinteger(L, -1, 0));
        lua_pop(L, 1);
      }
    }
  }
  else
  {
    if (lua_isboolean(L, 2))
    {
      w->checked = lua_toboolean(L, 2);
    }
    else if (lua_isnumber(L, 2))
    {
      w->intVal = lua_tointeger(L, 2);
    }
    else if (lua_isstring(L, 2))
    {
      w->value = lua_tostring(L, 2);
    }
  }

  if (form == currentForm)
  {
    draw_widget_value(*w);
  }
  return push_success_result(L);
}

static int lua_gui_getValue(lua_State *L)
{
  const char *id = luaL_checkstring(L, 1);

  bool notFound = false;
  GUIForm *form = resolve_target_form(L, 2, notFound);
  if (notFound)
    return push_error_result(L, "Form not found");
  if (!form)
    return push_error_result(L, "No form created");

  Widget *w = form->findWidget(id);
  if (!w)
    return push_error_result(L, "Widget not found");

  if (w->type == WIDGET_CHECKBOX || w->type == WIDGET_RADIOBUTTON || w->type == WIDGET_TOGGLE)
  {
    lua_pushboolean(L, w->checked);
  }
  else if (w->type == WIDGET_TEXTFIELD || w->type == WIDGET_DROPDOWN)
  {
    lua_pushstring(L, w->value.c_str());
  }
  else if (w->type == WIDGET_TABCONTROL)
  {
    lua_pushinteger(L, w->selectedIndex + 1); // 1-based index on the Lua side
  }
  else if (w->type == WIDGET_GRAPH)
  {
    lua_newtable(L);
    for (size_t i = 0; i < w->graphData.size(); i++)
    {
      lua_pushinteger(L, w->graphData[i]);
      lua_rawseti(L, -2, (int)i + 1);
    }
  }
  else
  {
    lua_pushinteger(L, w->intVal);
  }
  return 1;
}

static int lua_gui_setProperty(lua_State *L)
{
  const char *id = luaL_checkstring(L, 1);
  const char *propName = luaL_checkstring(L, 2);

  bool notFound = false;
  GUIForm *form = resolve_target_form(L, 4, notFound);
  if (notFound)
    return push_error_result(L, "Form not found");
  if (!form)
    return push_error_result(L, "No form created");

  Widget *w = form->findWidget(id);
  if (!w)
    return push_error_result(L, "Widget not found");

  switch (property_from_string(propName))
  {
  case PROP_X:
    w->x = luaL_checkinteger(L, 3);
    break;
  case PROP_Y:
    w->y = luaL_checkinteger(L, 3);
    break;
  case PROP_W:
    w->w = luaL_checkinteger(L, 3);
    break;
  case PROP_H:
    w->h = luaL_checkinteger(L, 3);
    break;
  case PROP_LABEL:
    w->label = luaL_checkstring(L, 3);
    break;
  case PROP_FGCOLOR:
    w->fgColor = (uint16_t)luaL_checkinteger(L, 3);
    break;
  case PROP_BGCOLOR:
    w->bgColor = (uint16_t)luaL_checkinteger(L, 3);
    break;
  case PROP_MINVAL:
    w->minVal = luaL_checkinteger(L, 3);
    break;
  case PROP_MAXVAL:
    w->maxVal = luaL_checkinteger(L, 3);
    break;
  case PROP_DIGITCOUNT:
    w->digitCount = luaL_checkinteger(L, 3);
    break;
  case PROP_GROUP:
    w->group = luaL_checkstring(L, 3);
    break;
  case PROP_REQUIRED:
    w->required = lua_toboolean(L, 3);
    break;
  case PROP_VISIBLE:
    w->visible = lua_toboolean(L, 3);
    break;
  case PROP_ENABLED:
    w->enabled = lua_toboolean(L, 3);
    break;
  case PROP_FILLED:
    w->filled = lua_toboolean(L, 3);
    break;
  case PROP_CORNERRADIUS:
    w->cornerRadius = luaL_checkinteger(L, 3);
    break;
  case PROP_MAXVISIBLEITEMS:
    w->maxVisibleItems = luaL_checkinteger(L, 3);
    break;
  default:
    return push_error_result(L, "Unknown property");
  }
  if (form == currentForm)
  {
    // Go through redraw_region (not draw_widget directly): some changes (visible=false, x/y/w/h, open
    // dropdown...) must erase the old area before redrawing.
    int wTop, wh;
    widget_bounds(*w, wTop, wh);
    redraw_region(w->x, wTop, w->w, wh);
  }

  return push_success_result(L);
}

static int lua_gui_getProperty(lua_State *L)
{
  const char *id = luaL_checkstring(L, 1);
  const char *propName = luaL_checkstring(L, 2);

  bool notFound = false;
  GUIForm *form = resolve_target_form(L, 3, notFound);
  if (notFound)
    return push_error_result(L, "Form not found");
  if (!form)
    return push_error_result(L, "No form created");

  Widget *w = form->findWidget(id);
  if (!w)
    return push_error_result(L, "Widget not found");

  switch (property_from_string(propName))
  {
  case PROP_X:
    lua_pushinteger(L, w->x);
    break;
  case PROP_Y:
    lua_pushinteger(L, w->y);
    break;
  case PROP_W:
    lua_pushinteger(L, w->w);
    break;
  case PROP_H:
    lua_pushinteger(L, w->h);
    break;
  case PROP_LABEL:
    lua_pushstring(L, w->label.c_str());
    break;
  case PROP_FGCOLOR:
    lua_pushinteger(L, w->fgColor);
    break;
  case PROP_BGCOLOR:
    lua_pushinteger(L, w->bgColor);
    break;
  case PROP_MINVAL:
    lua_pushinteger(L, w->minVal);
    break;
  case PROP_MAXVAL:
    lua_pushinteger(L, w->maxVal);
    break;
  case PROP_DIGITCOUNT:
    lua_pushinteger(L, w->digitCount);
    break;
  case PROP_GROUP:
    lua_pushstring(L, w->group.c_str());
    break;
  case PROP_REQUIRED:
    lua_pushboolean(L, w->required);
    break;
  case PROP_VISIBLE:
    lua_pushboolean(L, w->visible);
    break;
  case PROP_ENABLED:
    lua_pushboolean(L, w->enabled);
    break;
  case PROP_FILLED:
    lua_pushboolean(L, w->filled);
    break;
  case PROP_CORNERRADIUS:
    lua_pushinteger(L, w->cornerRadius);
    break;
  case PROP_MAXVISIBLEITEMS:
    lua_pushinteger(L, w->maxVisibleItems);
    break;
  default:
    return push_error_result(L, "Unknown property");
  }

  return 1;
}

static int lua_gui_on_click(lua_State *L)
{
  CHECK_CURRENT_FORM();
  const char *widgetId = luaL_checkstring(L, 1);
  luaL_checktype(L, 2, LUA_TFUNCTION);

  Widget *w = currentForm->findWidget(widgetId);
  if (!w)
    return push_error_result(L, "Widget not found");

  if (w->onClickRef != LUA_NOREF)
  {
    luaL_unref(L, LUA_REGISTRYINDEX, w->onClickRef);
  }

  lua_pushvalue(L, 2);
  w->onClickRef = luaL_ref(L, LUA_REGISTRYINDEX);

  return push_success_result(L);
}

static int lua_gui_on_change(lua_State *L)
{
  CHECK_CURRENT_FORM();
  const char *widgetId = luaL_checkstring(L, 1);
  luaL_checktype(L, 2, LUA_TFUNCTION);

  Widget *w = currentForm->findWidget(widgetId);
  if (!w)
    return push_error_result(L, "Widget not found");

  if (w->onChangeRef != LUA_NOREF)
  {
    luaL_unref(L, LUA_REGISTRYINDEX, w->onChangeRef);
  }

  lua_pushvalue(L, 2);
  w->onChangeRef = luaL_ref(L, LUA_REGISTRYINDEX);

  return push_success_result(L);
}

static int lua_gui_showCurrentForm(lua_State *L)
{
  CHECK_TFT_GUI();
  CHECK_CURRENT_FORM();
  currentForm->draw();
  return push_success_result(L);
}

static int lua_gui_redrawWidget(lua_State *L)
{
  CHECK_TFT_GUI();
  CHECK_CURRENT_FORM();
  const char *id = luaL_checkstring(L, 1);
  Widget *w = currentForm->findWidget(id);
  if (!w)
    return push_error_result(L, "Widget not found");

  int top, height;
  widget_bounds(*w, top, height);
  redraw_region(w->x, top, w->w, height);
  return push_success_result(L);
}

bool processGui(void)
{
  static bool lastTouchState = false;
  static uint16_t lastTouchX = 0;
  static uint16_t lastTouchY = 0;
  if (!gui_started)
    return false;
  lua_State *L = get_global_lua_state();
  uint16_t touchX = 0, touchY = 0;
  bool isTouched = touch_dev->getTouch(touchX, touchY);
  if (isTouched)
  {
    if (!lastTouchState)
      // TRANSITION: finger just touched down (Event: DOWN)
      currentForm->handleDown(touchX, touchY, L);
    else
    {
      // Finger held or moving (Event: MOVE / DRAG)
      if (touchX != lastTouchX || touchY != lastTouchY)
        currentForm->handleMove(touchX, touchY, L);
    }
    lastTouchX = touchX;
    lastTouchY = touchY;
    lastTouchState = true;
  }
  else
  {
    if (lastTouchState)
    {
      // TRANSITION: finger just lifted (Event: UP / CLICK): the click is validated here
      currentForm->handleUp(lastTouchX, lastTouchY, L);
      currentForm->handleClick(lastTouchX, lastTouchY, L);
      lastTouchState = false;
    }
  }
  return true;
}

static int lua_gui_showMessage(lua_State *L)
{
  const char *title = luaL_checkstring(L, 1);
  const char *msg = luaL_checkstring(L, 2);
  show_message_box(title, msg);
  return push_success_result(L);
}

// gui.confirm("title", "message", function(result) ... end, ["yesLabel"], ["noLabel"])
// Reuses the showMessage engine (MessageBox::showInternal) with 2 buttons and a Lua callback receiving true or false.
static int lua_gui_confirm(lua_State *L)
{
  const char *title = luaL_checkstring(L, 1);
  const char *msg = luaL_checkstring(L, 2);
  luaL_checktype(L, 3, LUA_TFUNCTION);
  const char *yesLabel = luaL_optstring(L, 4, "Yes");
  const char *noLabel = luaL_optstring(L, 5, "No");

  lua_pushvalue(L, 3);
  int ref = luaL_ref(L, LUA_REGISTRYINDEX);

  currentMsgBox.showConfirm(title, msg, yesLabel, noLabel, L, ref);
  return push_success_result(L);
}

// clang-format off
static const luaL_Reg gui_lib[] = 
{
    {"init",              lua_gui_init},
    {"done",              lua_gui_done},
    {"start",             lua_gui_start},
    {"stop",              lua_gui_stop},
    {"setKeyboard",       lua_gui_setKeyboard},
    {"createForm",        lua_gui_createForm},
    {"showForm",          lua_gui_showForm},
    {"addLabel",          lua_gui_addLabel},
    {"addButton",         lua_gui_addButton},
    {"addCheckbox",       lua_gui_addCheckbox},
    {"addToggle",         lua_gui_addToggle},      
    {"addDropdown",       lua_gui_addDropdown},    
    {"addRadioButton",    lua_gui_addRadioButton},
    {"addTextField",      lua_gui_addTextField},
    {"addProgressBar",    lua_gui_addProgressBar},
    {"addGauge",          lua_gui_addGauge},
    {"addSlider",         lua_gui_addSlider},
    {"addNumericSpinner", lua_gui_addNumericSpinner},
    {"addShape",          lua_gui_addShape},
    {"addTabControl",     lua_gui_addTabControl},
    {"setWidgetTab",      lua_gui_setWidgetTab},
    {"addGraph",          lua_gui_addGraph},
    {"addImage",          lua_gui_addImage},
    {"setValue",          lua_gui_setValue},
    {"getValue",          lua_gui_getValue},
    {"setProperty",       lua_gui_setProperty},
    {"getProperty",       lua_gui_getProperty},
    {"onClick",           lua_gui_on_click},
    {"onChange",          lua_gui_on_change},
    {"showCurrentForm",   lua_gui_showCurrentForm},
    {"redrawWidget",      lua_gui_redrawWidget},
    {"showMessage",       lua_gui_showMessage},
    {"confirm",           lua_gui_confirm},
    {NULL, NULL}
};
// clang-format on

void luaRegisterGui(lua_State *L)
{
  luaL_newlib(L, gui_lib);
  lua_setglobal(L, "gui");
}
