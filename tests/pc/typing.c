// Preloaded into the desktop build: feeds SDL events from a script, in the
// form SDL's Android keyboard sends them. PUMPKIN_TYPING is the script:
//   wait MS | text UTF8 | bs N | key left|right|enter | tap X Y
//   | drag X Y X2 Y2 (down at X,Y, up at X2,Y2)
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL2/SDL.h>

static FILE *f;
static Uint32 until;
static SDL_bool active;

SDL_bool SDL_IsTextInputActive(void) { return active; }
void SDL_StartTextInput(void) { active = SDL_TRUE; }
void SDL_StopTextInput(void) { active = SDL_FALSE; }

static void key(SDL_Keycode sym) {
  SDL_Event e;
  int i;
  for (i = 0; i < 2; i++) {
    memset(&e, 0, sizeof(e));
    e.type = i ? SDL_KEYUP : SDL_KEYDOWN;
    e.key.keysym.sym = sym;
    e.key.timestamp = SDL_GetTicks();
    SDL_PushEvent(&e);
  }
}

static void step(void) {
  static int (*sendText)(const char *);
  char line[8192], *arg;
  SDL_Event e;
  int i, x, y, x2, y2;

  if (!f) {
    if (!getenv("PUMPKIN_TYPING") || !(f = fopen(getenv("PUMPKIN_TYPING"), "r"))) return;
  }
  if (SDL_GetTicks() < until || !fgets(line, sizeof(line), f)) return;
  until = SDL_GetTicks() + 60;
  line[strcspn(line, "\n")] = 0;
  arg = strchr(line, ' ');
  arg = arg ? arg + 1 : "";
  if (!strncmp(line, "wait", 4)) {
    until = SDL_GetTicks() + atoi(arg);
  } else if (!strncmp(line, "text", 4)) {
    // SDL_SendKeyboardText() splits text the same way; \n is written as \\n
    char buf[8192], *p = buf;
    size_t n, pos;
    for (; *arg; arg++) {
      if (arg[0] == '\\' && arg[1] == 'n') { *p++ = '\n'; arg++; } else *p++ = *arg;
    }
    *p = 0;
    for (pos = 0; buf[pos]; pos += n) {
      memset(&e, 0, sizeof(e));
      e.type = SDL_TEXTINPUT;
      n = SDL_utf8strlcpy(e.text.text, buf + pos, sizeof(e.text.text));
      if (!n) break;
      SDL_PushEvent(&e);
    }
  } else if (!strncmp(line, "bs", 2)) {
    for (i = atoi(arg); i > 0; i--) key(SDLK_BACKSPACE);
  } else if (!strncmp(line, "key", 3)) {
    key(!strcmp(arg, "left") ? SDLK_LEFT : !strcmp(arg, "right") ? SDLK_RIGHT : SDLK_RETURN);
  } else if (sscanf(line, "drag %d %d %d %d", &x, &y, &x2, &y2) == 4) {
    for (i = 0; i < 4; i++) {
      memset(&e, 0, sizeof(e));
      e.type = i == 1 ? SDL_MOUSEBUTTONDOWN : i == 3 ? SDL_MOUSEBUTTONUP : SDL_MOUSEMOTION;
      if (i == 0 || i == 2) { e.motion.x = i ? x2 : x; e.motion.y = i ? y2 : y; e.motion.state = i ? 1 : 0; }
      else { e.button.button = 1; e.button.x = i == 3 ? x2 : x; e.button.y = i == 3 ? y2 : y; e.button.clicks = 1; }
      SDL_PushEvent(&e);
    }
    until = SDL_GetTicks() + 500;
  } else if (sscanf(line, "tap %d %d", &x, &y) == 2) {
    for (i = 0; i < 3; i++) {
      memset(&e, 0, sizeof(e));
      e.type = i == 0 ? SDL_MOUSEMOTION : i == 1 ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
      if (i == 0) { e.motion.x = x; e.motion.y = y; }
      else { e.button.button = 1; e.button.x = x; e.button.y = y; e.button.clicks = 1; }
      SDL_PushEvent(&e);
    }
    until = SDL_GetTicks() + 500;
  }
  (void)sendText;
}

int SDL_WaitEventTimeout(SDL_Event *e, int timeout) {
  static int (*real)(SDL_Event *, int);
  if (!real) real = dlsym(RTLD_NEXT, "SDL_WaitEventTimeout");
  step();
  return real(e, timeout);
}
