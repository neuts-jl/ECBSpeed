#ifndef ECBSPEED_TEXT_EDITOR_H
#define ECBSPEED_TEXT_EDITOR_H

#include <FS.h>
#include "../../ecbspeed.h"
#include "ecbspeed_fs.h"

struct EditorLine {
    String text;
    EditorLine* prev;
    EditorLine* next;
};

class TextEditor {
private:
    fs::FS* targetFS;
    String filename;
    EditorLine* head = nullptr;
    EditorLine* tail = nullptr;
    int line_count = 0;
    
    int cursor_x = 0;
    int cursor_y = 0;
    int scroll_y = 0;
    
    int term_rows = 24;
    int term_cols = 80;
    
    bool modified = false;
    bool is_broken = false; // flag for the Ctrl+B interruption
    
    String clipboard_line = "";
    bool has_clipboard = false;
    String last_search = "";

    EditorLine* getLineNode(int index);
    void insertLine(int index, const String& text);
    void removeLine(int index);
    void freeAll();
    
    void detectTerminalSize();
    void printHelp();
    void render();
    
    void copyLine();
    void cutLine();
    void pasteLine();
    void searchPrompt(bool next_only);
    void replacePrompt();
    bool handleQuit();
    
    void handleHomeKey();
    void handleEndKey();
    void handleEscapeSequence();
    void handleEnterKey();
    void handleBackspace();
    void handleCharInput(char c);

    char readKey(); // centralized serial port read

public:
    TextEditor(fs::FS* fs_ptr, const String& path);
    ~TextEditor();
    bool load();
    bool save();
    void run();
};

#endif