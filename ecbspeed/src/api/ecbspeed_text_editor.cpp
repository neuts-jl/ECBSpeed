#include "ecbspeed_text_editor.h"

TextEditor::TextEditor(fs::FS *fs_ptr, const String &path) : targetFS(fs_ptr), filename(path) {}

TextEditor::~TextEditor()
{
  freeAll();
}

char TextEditor::readKey()
{
  while (!Serial.available())
  {
    if (!runTasks()) // nested call (editor opened from a task): yield the CPU anyway
      vtDelay(1);
  }

  char c = Serial.read();

  // Ctrl+B interception (ASCII 0x02)
  if (c == 0x02)
  {
    is_broken = true;
    printConsole(ANSI_CLEAR_SCREEN ANSI_CURSOR_HOME);
    printlnConsole("Breaked");
  }
  return c;
}

EditorLine *TextEditor::getLineNode(int index)
{
  EditorLine *curr = head;
  int i = 0;
  while (curr && i < index)
  {
    curr = curr->next;
    i++;
  }
  return curr;
}

void TextEditor::insertLine(int index, const String &text)
{
  EditorLine *node = new EditorLine{text, nullptr, nullptr};
  if (!head)
    head = tail = node;
  else if (index <= 0)
  {
    node->next = head;
    head->prev = node;
    head = node;
  }
  else if (index >= line_count)
  {
    tail->next = node;
    node->prev = tail;
    tail = node;
  }
  else
  {
    EditorLine *curr = getLineNode(index);
    node->prev = curr->prev;
    node->next = curr;
    if (curr->prev)
      curr->prev->next = node;
    curr->prev = node;
  }
  line_count++;
}

void TextEditor::removeLine(int index)
{
  if (line_count <= 1)
  {
    if (head)
      head->text = "";
    return;
  }
  EditorLine *curr = getLineNode(index);
  if (!curr)
    return;

  if (curr->prev)
    curr->prev->next = curr->next;
  else
    head = curr->next;

  if (curr->next)
    curr->next->prev = curr->prev;
  else
    tail = curr->prev;

  delete curr;
  line_count--;
}

void TextEditor::freeAll()
{
  EditorLine *curr = head;
  while (curr)
  {
    EditorLine *next = curr->next;
    delete curr;
    curr = next;
  }
  head = tail = nullptr;
  line_count = 0;
}

void TextEditor::detectTerminalSize()
{
  printConsole(ANSI_SET_CURSOR_MAX ANSI_GET_CURSOR_POS);

  uint32_t start = millis();
  String resp = "";
  while (millis() - start < 300)
  {
    if (Serial.available())
    {
      char c = Serial.read();
      resp += c;
      if (c == 'R')
        break;
    }
  }

  int start_idx = 0;
  while (start_idx < (int)resp.length() && (resp[start_idx] == '\033' || resp[start_idx] == '[' || resp[start_idx] == '\r' || resp[start_idx] == '\n'))
    start_idx++;

  int idx_semi = resp.indexOf(';', start_idx);
  int idx_r = resp.indexOf('R', idx_semi);

  if (idx_semi != -1 && idx_r != -1)
  {
    term_rows = resp.substring(start_idx, idx_semi).toInt();
    term_cols = resp.substring(idx_semi + 1, idx_r).toInt();
  }
  else
  {
    term_rows = 24;
    term_cols = 80;
  }
}

void TextEditor::printHelp()
{
  printConsole(ANSI_CLEAR_SCREEN ANSI_CURSOR_HOME);
  printConsole("================ EDITOR EDITOR HELP ================\r\n");
  printConsole("  Ctrl+S / Ctrl+O   : Save file\r\n");
  printConsole("  Ctrl+X            : Quit (prompts if modified)\r\n");
  printConsole("  Ctrl+F            : Find text\r\n");
  printConsole("  Ctrl+N            : Find next\r\n");
  printConsole("  Ctrl+R            : Replace text\r\n");
  printConsole("  Ctrl+K            : Cut line\r\n");
  printConsole("  Ctrl+C            : Copy line\r\n");
  printConsole("  Ctrl+V            : Paste line\r\n");
  printConsole("  Ctrl+L            : Refresh & detect screen size\r\n");
  printConsole("  Ctrl+G            : Display this help\r\n");
  printConsole("  Home              : Beginning of line\r\n");
  printConsole("  End               : End of line\r\n");
  printConsole("  Ctrl+Home         : Beginning of file\r\n");
  printConsole("  Ctrl+End          : End of file\r\n");
  printConsole("==================================================\r\n");
  printConsole("Press any key to return to editor...");

  readKey();
}

bool TextEditor::load()
{
  freeAll();
  if (!targetFS)
  {
    printlnConsole("\r\n[Mount Error] No File System mounted!");
    insertLine(0, "");
    return false;
  }

  if (filename.length() > 0 && targetFS->exists(filename))
  {
    File f = targetFS->open(filename, FILE_READ);
    if (f && !f.isDirectory())
    {
      while (f.available())
      {
        String line_str = f.readStringUntil('\n');
        if (line_str.endsWith("\r"))
          line_str.remove(line_str.length() - 1);
        insertLine(line_count, line_str);
      }
      f.close();
    }
    else
    {
      printfConsole("\r\n[Target Error] Invalid target or directory: %s\r\n", filename.c_str());
      insertLine(0, "");
      return false;
    }
  }
  else
  {
    insertLine(0, "");
  }
  modified = false;
  return true;
}

bool TextEditor::save()
{
  if (!targetFS)
    return false;
  File f = targetFS->open(filename, FILE_WRITE);
  if (!f)
    return false;

  EditorLine *curr = head;
  while (curr)
  {
    f.println(curr->text);
    curr = curr->next;
  }
  f.close();
  modified = false;
  return true;
}

void TextEditor::copyLine()
{
  EditorLine *curr = getLineNode(cursor_y);
  if (curr)
  {
    clipboard_line = curr->text;
    has_clipboard = true;
  }
}

void TextEditor::cutLine()
{
  EditorLine *curr = getLineNode(cursor_y);
  if (curr)
  {
    clipboard_line = curr->text;
    has_clipboard = true;
    removeLine(cursor_y);
    if (cursor_y >= line_count)
      cursor_y = max(0, line_count - 1);
    modified = true;
  }
}

void TextEditor::pasteLine()
{
  if (has_clipboard)
  {
    insertLine(cursor_y + 1, clipboard_line);
    cursor_y++;
    modified = true;
  }
}

void TextEditor::searchPrompt(bool next_only)
{
  if (!next_only || last_search.length() == 0)
  {
    printfConsole(ANSI_SET_CURSOR_POS ANSI_STYLE_REVERSE
                  "Search: %-*s" ANSI_ERASE_LINE ANSI_STYLE_RESET,
                  term_rows, 1, term_cols - 8, "");
    printfConsole(ANSI_SET_CURSOR_POS, term_rows, 9);

    String query = "";
    bool searching = true;

    while (searching)
    {
      char c = readKey();
      if (is_broken)
        return;

      if (c == '\r' || c == '\n')
        searching = false;
      else if (c == 0x1B)
        return;
      else if (c == '\b' || c == 0x7F)
      {
        if (query.length() > 0)
        {
          query.remove(query.length() - 1);
          printfConsole(ANSI_SET_CURSOR_POS ANSI_STYLE_REVERSE
                        "Search: %s" ANSI_ERASE_LINE ANSI_STYLE_RESET,
                        term_rows, 1, query.c_str());
        }
      }
      else if (isprint(c))
      {
        query += c;
        printConsole(c);
      }
    }
    if (query.length() > 0)
      last_search = query;
  }

  if (last_search.length() == 0)
    return;

  EditorLine *curr = getLineNode(cursor_y);
  int start_y = cursor_y;
  int start_x = (next_only) ? cursor_x + 1 : cursor_x;

  for (int y = start_y; y < line_count; y++)
  {
    if (!curr)
      break;
    int found_x = curr->text.indexOf(last_search, (y == start_y) ? start_x : 0);
    if (found_x != -1)
    {
      cursor_y = y;
      cursor_x = found_x;
      if (cursor_y >= scroll_y + (term_rows - 3) || cursor_y < scroll_y)
      {
        scroll_y = max(0, cursor_y - (term_rows - 3) / 2);
      }
      return;
    }
    curr = curr->next;
  }

  printfConsole(ANSI_SET_CURSOR_POS ANSI_STYLE_REVERSE
                "[ String not found ]%-*s" ANSI_STYLE_RESET,
                term_rows, 1, term_cols - 21, "");
  vtDelay(1500);
}

void TextEditor::replacePrompt()
{
  printfConsole(ANSI_SET_CURSOR_POS ANSI_STYLE_REVERSE
                "Replace: %-*s" ANSI_STYLE_RESET,
                term_rows, 1, term_cols - 9, "");
  printfConsole(ANSI_SET_CURSOR_POS, term_rows, 10);

  String target = "", replacement = "";
  bool step1 = true;

  while (step1)
  {
    char c = readKey();
    if (is_broken)
      return;

    if (c == '\r' || c == '\n')
      step1 = false;
    else if (c == 0x1B)
      return;
    else if ((c == '\b' || c == 0x7F) && target.length() > 0)
    {
      target.remove(target.length() - 1);
      printfConsole(ANSI_SET_CURSOR_POS ANSI_STYLE_REVERSE
                    "Replace: %s" ANSI_ERASE_LINE ANSI_STYLE_RESET,
                    term_rows, 1, target.c_str());
    }
    else if (isprint(c))
    {
      target += c;
      printConsole(c);
    }
  }
  if (target.length() == 0)
    return;

  printfConsole(ANSI_SET_CURSOR_POS ANSI_STYLE_REVERSE
                "With: %-*s" ANSI_STYLE_RESET,
                term_rows, 1, term_cols - 6, "");
  printfConsole(ANSI_SET_CURSOR_POS, term_rows, 7);
  bool step2 = true;
  while (step2)
  {
    char c = readKey();
    if (is_broken)
      return;

    if (c == '\r' || c == '\n')
      step2 = false;
    else if (c == 0x1B)
      return;
    else if ((c == '\b' || c == 0x7F) && replacement.length() > 0)
    {
      replacement.remove(replacement.length() - 1);
      printfConsole(ANSI_SET_CURSOR_POS ANSI_STYLE_REVERSE
                    "With: %s" ANSI_ERASE_LINE ANSI_STYLE_RESET,
                    term_rows, 1, replacement.c_str());
    }
    else if (isprint(c))
    {
      replacement += c;
      printConsole(c);
    }
  }

  int count = 0;
  EditorLine *curr = head;
  while (curr)
  {
    int idx = 0;
    while ((idx = curr->text.indexOf(target, idx)) != -1)
    {
      curr->text = curr->text.substring(0, idx) + replacement + curr->text.substring(idx + target.length());
      idx += replacement.length();
      count++;
      modified = true;
    }
    curr = curr->next;
  }

  printfConsole(ANSI_SET_CURSOR_POS ANSI_STYLE_REVERSE
                "[ %d replacement(s) ]%-*s" ANSI_STYLE_RESET,
                term_rows, 1, count, term_cols - 24, "");
  vtDelay(1500);
}

void TextEditor::render()
{
  printfConsole(ANSI_CURSOR_OFF ANSI_SET_CURSOR_POS ANSI_STYLE_REVERSE, 1, 1);
  String left_head = " ESP-EDITOR 1.0  File: " + (filename.length() > 0 ? filename : "[New]");
  String right_head = modified ? "[Modified] " : " ";

  int spaces = term_cols - (left_head.length() + right_head.length());
  if (spaces < 0)
    spaces = 0;

  printConsole(left_head);
  for (int i = 0; i < spaces; i++)
    printConsole(" ");
  printConsole(right_head);
  printConsole(ANSI_STYLE_RESET);

  // --- MAIN TEXT BODY ---
  int edit_rows = term_rows - 2;
  EditorLine *curr = getLineNode(scroll_y);

  for (int i = 0; i < edit_rows; i++)
  {
    printfConsole(ANSI_SET_CURSOR_POS, i + 2, 1);
    if (curr)
    {
      String disp = curr->text;
      if ((int)disp.length() > term_cols)
        disp = disp.substring(0, term_cols);
      printConsole(disp);
      printConsole(ANSI_ERASE_LINE);
      curr = curr->next;
    }
    else
      printConsole("~" ANSI_ERASE_LINE);
  }

  printfConsole(ANSI_SET_CURSOR_POS ANSI_STYLE_REVERSE, term_rows, 1);
  String footer = " ^S Save  ^F Find  ^N Next  ^R Replace  ^K Cut  ^C Copy  ^V Paste  ^G Help  ^L Refresh ^X Quit";
  if ((int)footer.length() > term_cols)
    footer = footer.substring(0, term_cols);
  printConsole(footer);
  for (int i = 0; i < term_cols - (int)footer.length(); i++)
    printConsole(" ");
  printConsole(ANSI_STYLE_RESET);

  int screen_y = cursor_y - scroll_y + 2;
  int screen_x = cursor_x + 1;
  printfConsole(ANSI_SET_CURSOR_POS ANSI_CURSOR_ON, screen_y, screen_x);
}

bool TextEditor::handleQuit()
{
  if (!modified)
    return true;

  printfConsole(ANSI_SET_CURSOR_POS ANSI_STYLE_REVERSE
                "Save modified file? (Y: Yes, N: No, C: Cancel) %-*s" ANSI_STYLE_RESET,
                term_rows, 1, term_cols - 50, "");

  while (true)
  {
    char answer = readKey();
    if (is_broken)
      return true;

    if (answer == 'y' || answer == 'Y')
    {
      if (save())
      {
        printfConsole(ANSI_SET_CURSOR_POS ANSI_STYLE_REVERSE
                      "[ Saved successfully ]%-*s" ANSI_STYLE_RESET,
                      term_rows, 1, term_cols - 23, "");
        vtDelay(1500);
        return true;
      }
      else
      {
        printfConsole(ANSI_SET_CURSOR_POS ANSI_STYLE_REVERSE
                      "[ Write error! Press any key ]%-*s" ANSI_STYLE_RESET,
                      term_rows, 1, term_cols - 31, "");
        readKey();
        return false;
      }
    }
    else if (answer == 'n' || answer == 'N')
      return true;
    else if (answer == 'c' || answer == 'C' || answer == 0x1B)
    {
      render();
      return false;
    }
  }
}

void TextEditor::handleHomeKey()
{
  cursor_x = 0;
}

void TextEditor::handleEndKey()
{
  EditorLine *curr = getLineNode(cursor_y);
  if (curr)
    cursor_x = curr->text.length();
}

void TextEditor::handleEscapeSequence()
{
  char c1 = readKey();
  if (is_broken || c1 != '[')
    return;

  char c2 = readKey();
  if (is_broken)
    return;

  switch (c2)
  {
  case 'A': // Up
    if (cursor_y > 0)
    {
      cursor_y--;
      if (cursor_y < scroll_y)
        scroll_y = cursor_y;
      EditorLine *p = getLineNode(cursor_y);
      if (cursor_x > (int)p->text.length())
        cursor_x = p->text.length();
    }
    break;
  case 'B': // Down
    if (cursor_y < line_count - 1)
    {
      cursor_y++;
      if (cursor_y >= scroll_y + (term_rows - 2))
        scroll_y++;
      EditorLine *n = getLineNode(cursor_y);
      if (cursor_x > (int)n->text.length())
        cursor_x = n->text.length();
    }
    break;
  case 'C': // Right
  {
    EditorLine *curr = getLineNode(cursor_y);
    if (curr && cursor_x < (int)curr->text.length())
      cursor_x++;
    else if (cursor_y < line_count - 1)
    {
      cursor_y++;
      cursor_x = 0;
      if (cursor_y >= scroll_y + (term_rows - 2))
        scroll_y++;
    }
  }
  break;
  case 'D': // Left
    if (cursor_x > 0)
      cursor_x--;
    else if (cursor_y > 0)
    {
      cursor_y--;
      EditorLine *p = getLineNode(cursor_y);
      cursor_x = p->text.length();
      if (cursor_y < scroll_y)
        scroll_y = cursor_y;
    }
    break;

  case 'H': // Home
    handleHomeKey();
    break;

  case 'F': // End
    handleEndKey();
    break;

  case '1': // Home / Ctrl+Home / Ctrl+End sequence
  {
    char c3 = readKey();
    if (is_broken)
      return;
    if (c3 == '~')
      handleHomeKey();
    else if (c3 == ';')
    {
      char c4 = readKey();
      if (is_broken)
        return;
      char c5 = readKey();
      if (is_broken)
        return;
      if (c5 == 'H')
      { // Ctrl+Home (Top of file)
        cursor_y = 0;
        cursor_x = 0;
        scroll_y = 0;
      }
      else if (c5 == 'F')
      { // Ctrl+End (Bottom of file)
        cursor_y = line_count - 1;
        EditorLine *lastNode = getLineNode(cursor_y);
        cursor_x = lastNode ? lastNode->text.length() : 0;
        scroll_y = max(0, line_count - (term_rows - 2));
      }
    }
  }
  break;

  case '4': // End key (\033[4~)
    if (readKey() == '~' && !is_broken)
      handleEndKey();
    break;

  case '5': // Page Up
    readKey();
    if (!is_broken)
    {
      cursor_y = max(0, cursor_y - (term_rows - 2));
      scroll_y = max(0, scroll_y - (term_rows - 2));
    }
    break;

  case '6': // Page Down
    readKey();
    if (!is_broken)
    {
      cursor_y = min(line_count - 1, cursor_y + (term_rows - 2));
      scroll_y = min(max(0, line_count - (term_rows - 2)), scroll_y + (term_rows - 2));
    }
    break;

  case '3': // Delete
    if (readKey() == '~' && !is_broken)
    {
      EditorLine *curr = getLineNode(cursor_y);
      if (curr)
      {
        if (cursor_x < (int)curr->text.length())
        {
          curr->text.remove(cursor_x, 1);
          modified = true;
        }
        else if (cursor_y < line_count - 1)
        {
          EditorLine *nextNode = curr->next;
          curr->text += nextNode->text;
          removeLine(cursor_y + 1);
          modified = true;
        }
      }
    }
    break;
  }
}

void TextEditor::handleEnterKey()
{
  EditorLine *curr = getLineNode(cursor_y);
  String rest = "";
  if (curr && cursor_x < (int)curr->text.length())
  {
    rest = curr->text.substring(cursor_x);
    curr->text = curr->text.substring(0, cursor_x);
  }
  insertLine(cursor_y + 1, rest);
  cursor_y++;
  cursor_x = 0;
  if (cursor_y >= scroll_y + (term_rows - 2))
    scroll_y++;
  modified = true;
}

void TextEditor::handleBackspace()
{
  EditorLine *curr = getLineNode(cursor_y);
  if (cursor_x > 0 && curr)
  {
    curr->text.remove(cursor_x - 1, 1);
    cursor_x--;
    modified = true;
  }
  else if (cursor_y > 0)
  {
    EditorLine *prevNode = getLineNode(cursor_y - 1);
    cursor_x = prevNode->text.length();
    prevNode->text += curr->text;
    removeLine(cursor_y);
    cursor_y--;
    if (cursor_y < scroll_y)
      scroll_y = cursor_y;
    modified = true;
  }
}

void TextEditor::handleCharInput(char c)
{
  EditorLine *curr = getLineNode(cursor_y);
  if (curr)
  {
    if (cursor_x == (int)curr->text.length())
      curr->text += c;
    else
      curr->text = curr->text.substring(0, cursor_x) + c + curr->text.substring(cursor_x);
    cursor_x++;
    modified = true;
  }
}

void TextEditor::run()
{
  detectTerminalSize();
  load();

  is_broken = false;
  printConsole(ANSI_CLEAR_SCREEN);
  render();

  bool running = true;
  while (running && !is_broken)
  {
    char c = readKey();
    if (is_broken)
      break;

    switch (c)
    {
    case 0x18: // Ctrl+X (Quit)
      if (handleQuit())
        running = false;
      break;

    case 0x13: // Ctrl+S
    case 0x0F: // Ctrl+O (Save)
      if (save())
        printfConsole(ANSI_SET_CURSOR_POS ANSI_STYLE_REVERSE "[ Saved successfully ]%-*s" ANSI_STYLE_RESET, term_rows, 1, term_cols - 23, "");
      else
        printfConsole(ANSI_SET_CURSOR_POS ANSI_STYLE_REVERSE "[ Write error! ]%-*s" ANSI_STYLE_RESET, term_rows, 1, term_cols - 17, "");
      vtDelay(1500);
      if (!is_broken)
        render();
      break;

    case 0x06: // Ctrl+F (Find)
      searchPrompt(false);
      if (!is_broken)
        render();
      break;

    case 0x0E: // Ctrl+N (Find Next)
      searchPrompt(true);
      if (!is_broken)
        render();
      break;

    case 0x12: // Ctrl+R (Replace)
      replacePrompt();
      if (!is_broken)
        render();
      break;

    case 0x0B: // Ctrl+K (Cut)
      cutLine();
      render();
      break;

    case 0x03: // Ctrl+C (Copy)
      copyLine();
      break;

    case 0x16: // Ctrl+V (Paste)
      pasteLine();
      render();
      break;

    case 0x07: // Ctrl+G
      printHelp();
      if (!is_broken)
        render();
      break;

    case 0x0C: // Ctrl+L (Refresh screen + detect size)
      detectTerminalSize();
      printConsole(ANSI_CLEAR_SCREEN);
      render();
      break;

    case 0x1B: // Escape sequence
      handleEscapeSequence();
      if (!is_broken)
        render();
      break;

    case '\r':
    case '\n':
      handleEnterKey();
      render();
      break;

    case 0x08:
    case 0x7F: // Backspace
      handleBackspace();
      render();
      break;

    default:
      if (isprint(c))
      {
        handleCharInput(c);
        render();
      }
      break;
    }
  }

  if (!is_broken)
    printConsole(ANSI_CLEAR_SCREEN ANSI_CURSOR_HOME);
}
