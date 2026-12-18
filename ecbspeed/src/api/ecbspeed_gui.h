#ifndef ECBSPEED_GUI_H
#define ECBSPEED_GUI_H

#include <vector>
#include <string>
#include <climits>
#include "../../ecbspeed.h"

enum WidgetType {
    WIDGET_LABEL,
    WIDGET_BUTTON,
    WIDGET_CHECKBOX,
    WIDGET_RADIOBUTTON,
    WIDGET_TOGGLE,
    WIDGET_DROPDOWN,
    WIDGET_TEXTFIELD,
    WIDGET_PROGRESSBAR,
    WIDGET_GAUGE,
    WIDGET_SLIDER,
    WIDGET_NUMERIC_SPINNER,
    WIDGET_SHAPE,       
    WIDGET_TABCONTROL,  
    WIDGET_GRAPH,       
    WIDGET_IMAGE        
};

enum InputType {
    INPUT_ALPHA,
    INPUT_NUMERIC,
    INPUT_EMAIL,
    INPUT_PASSWORD
};

enum ShapeType { 
    SHAPE_RECT, 
    SHAPE_ROUNDRECT, 
    SHAPE_CIRCLE, 
    SHAPE_ELLIPSE 
};

enum GraphStyle { 
    GRAPH_LINE, 
    GRAPH_BAR 
};

struct Widget {
    WidgetType type;
    std::string id;
    int x, y, w, h;
    std::string label;
    std::string value;
    int intVal;
    int minVal, maxVal;
    int digitCount;
    bool checked;
    std::string group;
    InputType inputType;
    bool required;
    bool isSubmit;
    uint16_t fgColor;
    uint16_t bgColor;
    int onClickRef = LUA_NOREF;
    int onChangeRef = LUA_NOREF;
    bool visible = true;
    bool enabled = true;
  
    ShapeType shapeType = SHAPE_RECT;
    
    bool filled = true;
    int cornerRadius = 4;

    std::string parentTab; 
    int tabIndex = -1;     
    std::vector<std::string> tabLabels; 

    int maxVisibleItems = 5;
    int scrollOffset = 0;

    std::vector<int> graphData;
    GraphStyle graphStyle = GRAPH_LINE;

    std::vector<uint16_t> imageData;

    std::vector<std::string> options; 
    int selectedIndex = 0;            
    bool isExpanded = false;          

    int lastRenderedVal = INT_MIN;
};

class GUIForm {
public:
    std::string id;
    uint16_t bgColor;
    std::vector<Widget> widgets;
    int activeTextFieldIndex;

    GUIForm(const std::string& form_id, uint16_t bg = 0x0000)
        : id(form_id), bgColor(bg), activeTextFieldIndex(-1) {}

    void addWidget(const Widget& w) { widgets.push_back(w); }
    Widget* findWidget(const std::string& widget_id);
    void draw();
    bool handleDown(int touchX, int touchY, lua_State* L);
    bool handleMove(int touchX, int touchY, lua_State* L);
    bool handleUp(int touchX, int touchY, lua_State* L);
    bool handleClick(int touchX, int touchY, lua_State* L);
};

extern const char *gui_help_text;

void luaRegisterGui(lua_State* L);
bool processGui(void);
void stopGui(void); // stops touch handling (= gui.stop())

#endif
