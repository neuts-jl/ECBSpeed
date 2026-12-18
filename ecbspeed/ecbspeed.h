#ifndef ECBSPEED_H
#define ECBSPEED_H

#include <Arduino.h>
#include <FS.h>
extern "C" {
#include "src/lua/lua.h"
#include "src/lua/lauxlib.h"
#include "src/lua/lualib.h"
}

#define ECBSPEED_VERSION "0.1.0"

// clang-format off
#define ANSI_CLEAR_SCREEN      "\033[2J"
#define ANSI_CURSOR_HOME       "\033[H"
#define ANSI_CURSOR_OFF        "\033[?25l"
#define ANSI_CURSOR_ON         "\033[?25h"
#define ANSI_CURSOR_FORWARD    "\033[C"
#define ANSI_CURSOR_BACKWARD   "\033[D"
#define ANSI_CURSOR_BACKWARD_N "\033[%dD"
#define ANSI_SET_CURSOR_POS    "\033[%d;%dH"
#define ANSI_GET_CURSOR_POS    "\033[6n"
#define ANSI_SET_CURSOR_MAX    "\033[999;999H"
#define ANSI_ERASE_LINE        "\033[K"
#define ANSI_STYLE_REVERSE     "\033[7m"
#define ANSI_STYLE_RESET       "\033[0m"
// clang-format on


enum TraceLevel : uint8_t {
    TL_OFF     = 0,
    TL_FATAL   = 1,
    TL_ERROR   = 2,
    TL_WARN    = 3,
    TL_INFO    = 4,
    TL_USER    = 5,
    TL_DEBUG   = 6,
    TL_VERBOSE = 7
};

extern volatile TraceLevel current_trace_level;
extern volatile bool current_break_on_error;

void trace(TraceLevel level,const char *format, ...);

#define TRACE(level, ...) \
    do { \
        if ((level) <= current_trace_level && current_trace_level != TL_OFF) { \
            trace((level), __VA_ARGS__); \
        } \
    } while (0)


struct LuaModule {
    const char *name;
    void (*registerFunc)(lua_State *);
    const char *help;
    bool (*processFunc)(void);         // optionnel (nullptr) : tache systeme (xxxProcess) auto-enregistree par le module "task"
    void (*stopFunc)(void);            // optionnel (nullptr) : arret de la tache systeme (stopXxx), appele par task.stop("module") / task.stopAll() / Ctrl-Break
                                       //   doit etre idempotent et silencieux si le module n'est pas demarre
    bool isProtected;                  // optionnel (false) : valeur initiale de la protection (voir task.protect(name) / task.unprotect(name)).
                                       //   Une tache protegee n'est ni arretee par task.stopAll()/Ctrl-Break ni par task.stop("module")
};

extern LuaModule luaModules[];
void ensureShell(void);
extern const size_t luaModulesCount;

// ---- Ctrl-Break --------------------------------------------------------------
// Sources : Ctrl-B serie (invite, hook Lua, sys.delay) et bouton Stop de l'ide
// (message "break" du WebSocket de la console).
//  - requestCtrlBreak() : leve seulement le drapeau (sur depuis n'importe quel
//    contexte, y compris pendant l'execution de Lua). Tant que le drapeau est
//    leve, le hook Lua relance l'erreur "Breaked" a chaque passage, de sorte
//    qu'un pcall() utilisateur ne peut pas l'avaler.
//  - ctrlBreakPoll()    : point de synchronisation (appele par le scheduler entre
//    deux taches) : execute UNE fois task.stopAll() + task.removeUserTasks() puis abaisse le drapeau des
//    que plus aucun code Lua n'est en cours.
//  - ctrlBreak()        : request + poll immediat (contexte sur : invite serie).
void requestCtrlBreak();
bool ctrlBreakPending();
void ctrlBreakPoll();
void ctrlBreak();
void luaCheckBreak(lua_State *L); // a appeler dans les boucles C longues (sys.delay) : luaL_error("Breaked") si break demande

lua_State *get_global_lua_state();

int push_error_result(lua_State *L, const char *msg);
int push_success_result(lua_State *L);
String getLuaError(lua_State *L);
void reportLuaError(const String &raw);
bool callLuaFunction(lua_State *L, int nargs, int nresults, String *err_msg = nullptr);
bool runLuaCode(lua_State *L, const char *code, const char *chunk_name, String *err_msg, size_t code_len = (size_t)-1);
// Compiles an open file (text or .luac) reading it in small blocks: the whole text is never held in RAM.
// Same result as luaL_loadbuffer: pushes the function or the error message and returns the Lua status.
int loadLuaFile(lua_State *L, fs::File &file, const char *chunk_id);
// Like runLuaCode() for an open file. The file is closed before the code runs.
bool runLuaFile(lua_State *L, fs::File &file, const char *chunk_name, String *err_msg);
// true if the line was handled by the sh shell (when require("sh") is active); otherwise run it as Lua
bool shellExec(const String &ln);
bool runTasks(void); // false si deja en cours (appel imbrique) : rien n'a ete execute ni cede au RTOS
const char *ecbChipModel(void);
void vtDelay(uint32_t ms);
void printConsole(const String &msg);
void printConsole(char c);
void printlnConsole(const String &msg = "");
void printfConsole(const char *format, ...);

#endif 