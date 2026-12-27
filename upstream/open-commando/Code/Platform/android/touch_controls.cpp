/*
** HHPort CCR: on-screen touch controls and gamepad input for play.
** See touch_controls.h. Layout and gamepad scheme after Q3E (idTech4A++,
** GPL), the Android frontend; the code and
** the drawing here are new.
*/
#include "touch_controls.h"

#include <GLES3/gl3.h>
#include <android/log.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <ctime>
#include <vector>

// Engine state: is a level being played, with no dialog up?
#include "combat.h"
#include "input.h"
#include "dialogmgr.h"
#include "gamemode.h"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "HHPortCCR", __VA_ARGS__)

namespace Touch_Controls {
namespace {

Host H = {};
float Dp = 1; // pixels per density-independent pixel
bool Play = false;
bool Overlay_Visible = true; // hidden after gamepad use, back on the next touch

/* ---------------------------------------------------------------- keys */

// DirectInput scan code and Windows virtual key of each game key used here;
// the bindings are the game's defaults (DEFAULT_INPUT.CFG).
struct Key {
  int scan, vk;
};
const Key KEY_W = {0x11, 'W'}, KEY_A = {0x1E, 'A'}, KEY_S = {0x1F, 'S'}, KEY_D = {0x20, 'D'};
const Key KEY_JUMP = {0x39, 0x20};       // Space: jump
const Key KEY_CROUCH = {0x2E, 'C'};      // C: crouch
const Key KEY_USE = {0x12, 'E'};         // E: action (doors, terminals)
const Key KEY_RELOAD = {0x13, 'R'};      // R: reload
const Key KEY_VIEW = {0x21, 'F'};        // F: first/third person
const Key KEY_MAP = {0x32, 'M'};         // M: map screen
const Key KEY_EVA = {0x0F, 0x09};        // Tab: EVA mission objectives
const Key KEY_ESC = {0x01, 0x1B};        // Escape: game menu
const Key KEY_NEXT = {0x1C, 0x0D};       // Enter: next weapon
const Key KEY_PREV = {0x28, 0xDE};       // Apostrophe: previous weapon
const Key KEY_WALK = {0x2A, 0x10};       // Shift: walk
const Key KEY_ARROW_UP = {0xC8, 0x26}, KEY_ARROW_DOWN = {0xD0, 0x28};
const Key KEY_ARROW_LEFT = {0xCB, 0x25}, KEY_ARROW_RIGHT = {0xCD, 0x27};

// Touch and gamepad may hold the same key (both walking forward): a key is
// down while any source holds it.
enum Source { SRC_TOUCH = 1, SRC_PAD = 2 };
unsigned char Held[256];
unsigned char Held_Mouse[2];
bool Compatibility = false, MissingProfile = true, EngineMovement = false;
bool Pressed[256], MousePressed[2];
float LookX = 0, LookY = 0;

bool Direct_Mode() { return Compatibility || MissingProfile; }
void Clear_Presses() {
  std::memset(Pressed, 0, sizeof(Pressed));
  std::memset(MousePressed, 0, sizeof(MousePressed));
}

void Hold(const Key &k, Source src, bool down) {
  unsigned char &h = Held[k.scan & 0xFF];
  if (Play && down && !h) Pressed[k.scan & 0xFF] = true;
  unsigned char was = h;
  h = down ? (h | src) : (h & ~src);
  if (!was != !h)
    H.key(k.scan, k.vk, h != 0);
}

void Hold_Mouse(int button, Source src, bool down) {
  unsigned char &h = Held_Mouse[button];
  if (Play && down && !h) MousePressed[button] = true;
  unsigned char was = h;
  h = down ? (h | src) : (h & ~src);
  if (!was != !h)
    H.mouse_button(button, h != 0);
}

// Relative turning, with the fractions carried to the next event.
float Look_Rest_X = 0, Look_Rest_Y = 0;
void Look(float dx, float dy) {
  Look_Rest_X += dx;
  Look_Rest_Y += dy;
  int ix = (int)Look_Rest_X, iy = (int)Look_Rest_Y;
  Look_Rest_X -= ix;
  Look_Rest_Y -= iy;
  if (ix || iy)
    H.mouse_move(ix, iy);
}

// Looking works like a console's right stick, on touch as on a gamepad: the
// further the thumb is from where it landed, the faster the view turns, and
// it keeps turning while held there. Squared response for fine aim near the
// centre. Mouse counts per second at full tilt, the same on both axes as
// usual for console look; the game's own sensitivity (options menu) still
// applies on top.
const float LOOK_COUNTS_PER_S = 600;  // about 200 degrees per second
const float LOOK_STICK_DP = 55;       // thumb travel for full speed (touch)
const float LOOK_STICK_DEAD = 0.06f;  // touch: thumb jitter does not turn

void Look_Rate(float tx, float ty, float dt) {
  LookX = tx * std::fabs(tx) * LOOK_COUNTS_PER_S;
  LookY = ty * std::fabs(ty) * LOOK_COUNTS_PER_S;
  if (tx || ty) Look(LookX * dt, LookY * dt);
}

/* ------------------------------------------------------------- layout */

enum Icon { ICON_TEXT, ICON_FIRE, ICON_ALT, ICON_JUMP, ICON_CROUCH, ICON_RELOAD };

struct Button {
  Icon icon;
  const char *label;
  Key key;   // key held while pressed; scan 0 for none
  int mouse; // mouse button held while pressed, -1 for none
  bool look; // dragging from it also turns the view (fire)
  float x = 0, y = 0, r = 0;
  int pointer = -1;
};

enum {
  B_FIRE,
  B_ALT,
  B_JUMP,
  B_CROUCH,
  B_USE,
  B_RELOAD,
  B_VIEW,
  B_ESC,
  B_MAP,
  B_EVA,
  B_PREV,
  B_NEXT,
  B_COUNT
};

Button Buttons[B_COUNT] = {
    {ICON_FIRE, nullptr, {0, 0}, 0, true},     {ICON_ALT, nullptr, {0, 0}, 1, true},
    {ICON_JUMP, nullptr, KEY_JUMP, -1, false}, {ICON_CROUCH, nullptr, KEY_CROUCH, -1, false},
    {ICON_TEXT, "USE", KEY_USE, -1, false},    {ICON_RELOAD, nullptr, KEY_RELOAD, -1, false},
    {ICON_TEXT, "VIEW", KEY_VIEW, -1, false},  {ICON_TEXT, "ESC", KEY_ESC, -1, false},
    {ICON_TEXT, "MAP", KEY_MAP, -1, false},    {ICON_TEXT, "EVA", KEY_EVA, -1, false},
    {ICON_TEXT, "<", KEY_PREV, -1, false},     {ICON_TEXT, ">", KEY_NEXT, -1, false},
};

// Movement stick. It sits at its home spot and moves to where a thumb lands
// in the left part of the screen (a floating stick, as in Q3E's option).
struct Stick {
  float home_x = 0, home_y = 0, r = 0;
  float x = 0, y = 0;   // current base
  float kx = 0, ky = 0; // knob offset from the base, -1..1
  int pointer = -1;
  bool w = false, a = false, s = false, d = false;
} Joy;

int Surface_W = 0, Surface_H = 0;

// Geometry of Q3EButtonLayoutManager.MakeLandscape (sizes in dp), with this
// game's buttons in its slots: joystick bottom left; attack on the right with
// crouch, jump and run (here the second fire) in a column beside it; the
// interact row (use, reload, view) left of attack; small buttons along the
// top. Moved for this game's HUD: the top row sits below the objective bar,
// the right column above the weapon and ammo display in the corner.
void Layout(int w, int h) {
  if (w == Surface_W && h == Surface_H)
    return;
  Surface_W = w;
  Surface_H = h;
  auto dp = [](float v) { return v * Dp; };
  const float end = (float)w, height = (float)h;
  const float attack = dp(80), crouch = dp(60), medium = dp(50), small = dp(50), space = dp(5);
  Joy.r = dp(75);
  Joy.home_x = dp(35) + Joy.r;
  Joy.home_y = height - dp(40) - Joy.r;
  Joy.x = Joy.home_x;
  Joy.y = Joy.home_y;
  auto place = [](int b, float x, float y, float diameter) {
    Buttons[b].x = x;
    Buttons[b].y = y;
    Buttons[b].r = diameter / 2;
  };
  place(B_FIRE, end - attack / 2 - crouch / 2 - dp(40), height - attack / 2 - crouch / 2 - dp(40), attack);
  place(B_CROUCH, end - crouch / 2 - space, height - dp(45) - crouch / 2, crouch);
  place(B_JUMP, end - medium / 2 - space, Buttons[B_CROUCH].y - crouch / 2 - space - medium / 2, medium);
  place(B_ALT, end - medium / 2 - space, Buttons[B_JUMP].y - medium - space, medium);
  const float row = Buttons[B_FIRE].x - dp(40) + space * 2;
  place(B_USE, row - medium - space, height - medium / 2, medium);
  place(B_RELOAD, row - medium * 2 - space * 2, height - medium / 2, medium);
  place(B_VIEW, row - medium * 3 - space * 3, height - medium / 2, medium);
  const float top = dp(28) + small / 2 + space; // below the objective bar
  place(B_ESC, small / 2 + space, top, small);
  place(B_MAP, small * 3 / 2 + space * 2, top, small);
  place(B_EVA, small * 5 / 2 + space * 3, top, small);
  place(B_NEXT, end - small / 2 - space, top, small);
  place(B_PREV, end - small * 3 / 2 - space * 2, top, small);
}

/* --------------------------------------------------------------- touch */

enum Role { ROLE_NONE, ROLE_BUTTON, ROLE_STICK, ROLE_LOOK };
struct Finger {
  int id = -1;
  Role role = ROLE_NONE;
  int button = -1;
  float ox = 0, oy = 0; // where it landed: the centre of its look stick
  float tx = 0, ty = 0; // look stick tilt, -1..1
};
Finger Fingers[10];

Finger *Find_Finger(int id) {
  for (Finger &f : Fingers)
    if (f.id == id)
      return &f;
  return nullptr;
}

void Stick_Keys(float kx, float ky, Source src, bool &w, bool &a, bool &s, bool &d) {
  // Eight directions, as WASD allows; the dead zone stops drift.
  const float t = 0.38f;
  bool nw = ky < -t, ns = ky > t, na = kx < -t, nd = kx > t;
  if (nw != w)
    Hold(KEY_W, src, w = nw);
  if (ns != s)
    Hold(KEY_S, src, s = ns);
  if (na != a)
    Hold(KEY_A, src, a = na);
  if (nd != d)
    Hold(KEY_D, src, d = nd);
}

void Stick_To(float x, float y) {
  float dx = (x - Joy.x) / Joy.r, dy = (y - Joy.y) / Joy.r;
  float len = std::sqrt(dx * dx + dy * dy);
  if (len > 1) {
    dx /= len;
    dy /= len;
  }
  Joy.kx = dx;
  Joy.ky = dy;
  Stick_Keys(dx, dy, SRC_TOUCH, Joy.w, Joy.a, Joy.s, Joy.d);
}

void Stick_Release() {
  Joy.pointer = -1;
  Joy.x = Joy.home_x;
  Joy.y = Joy.home_y;
  Stick_To(Joy.x, Joy.y);
}

void Finger_Down(int id, float x, float y) {
  Finger *f = Find_Finger(-1);
  if (!f)
    return;
  f->id = id;
  f->ox = x;
  f->oy = y;
  f->tx = f->ty = 0;
  f->role = ROLE_LOOK;
  for (int b = 0; b < B_COUNT; b++) {
    Button &btn = Buttons[b];
    float dx = x - btn.x, dy = y - btn.y, r = btn.r * 1.15f; // a little slack for thumbs
    if (btn.pointer < 0 && dx * dx + dy * dy <= r * r) {
      btn.pointer = id;
      f->role = ROLE_BUTTON;
      f->button = b;
      if (btn.key.scan)
        Hold(btn.key, SRC_TOUCH, true);
      if (btn.mouse >= 0)
        Hold_Mouse(btn.mouse, SRC_TOUCH, true);
      return;
    }
  }
  // Left 40% below the top row: the stick comes to the thumb.
  if (Joy.pointer < 0 && x < Surface_W * 0.4f && y > Buttons[B_ESC].y + Buttons[B_ESC].r * 2) {
    Joy.pointer = id;
    float r = Joy.r;
    Joy.x = std::max(r, std::min((float)Surface_W - r, x));
    Joy.y = std::max(r, std::min((float)Surface_H - r, y));
    f->role = ROLE_STICK;
    Stick_To(x, y);
  }
}

void Finger_Move(int id, float x, float y) {
  Finger *f = Find_Finger(id);
  if (!f)
    return;
  if (f->role == ROLE_STICK) {
    Stick_To(x, y);
  } else if (f->role == ROLE_LOOK || (f->role == ROLE_BUTTON && Buttons[f->button].look)) {
    float r = LOOK_STICK_DP * Dp;
    float dx = (x - f->ox) / r, dy = (y - f->oy) / r;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len > 1) {
      dx /= len;
      dy /= len;
      len = 1;
    }
    if (len < LOOK_STICK_DEAD)
      dx = dy = 0;
    else { // rescale past the dead zone so speed starts at zero
      float k = (len - LOOK_STICK_DEAD) / (1 - LOOK_STICK_DEAD) / len;
      dx *= k;
      dy *= k;
    }
    f->tx = dx;
    f->ty = dy;
  }
}

void Finger_Up(int id) {
  Finger *f = Find_Finger(id);
  if (!f)
    return;
  if (f->role == ROLE_STICK)
    Stick_Release();
  else if (f->role == ROLE_BUTTON) {
    Button &btn = Buttons[f->button];
    btn.pointer = -1;
    if (btn.key.scan)
      Hold(btn.key, SRC_TOUCH, false);
    if (btn.mouse >= 0)
      Hold_Mouse(btn.mouse, SRC_TOUCH, false);
  }
  *f = Finger();
}

void Release_Touch() {
  for (Finger &f : Fingers)
    if (f.id >= 0)
      Finger_Up(f.id);
}

/* ------------------------------------------------------------- gamepad */

struct Pad {
  float lx = 0, ly = 0, rx = 0, ry = 0; // sticks, -1..1
  bool w = false, a = false, s = false, d = false;
  bool lt = false, rt = false;
  int hat_x = 0, hat_y = 0;
  bool menu_click = false;
  bool zoom_in = false, zoom_out = false;
} Gamepad;

const float PAD_DEAD = 0.15f;              // stick dead zone
const float PAD_CURSOR_DP_PER_S = 420;     // menu cursor at full tilt

float Dead(float v) {
  float a = std::fabs(v);
  if (a < PAD_DEAD)
    return 0;
  return (v < 0 ? -1 : 1) * (a - PAD_DEAD) / (1 - PAD_DEAD);
}

// Gamepad button -> game key in play (Q3E's default pad scheme, this game's
// actions). Menus: A clicks, B and Start go back, the d-pad is arrow keys.
const Key *Play_Key(int32_t code) {
  switch (code) {
  case AKEYCODE_BUTTON_A: return &KEY_JUMP;
  case AKEYCODE_BUTTON_B: return &KEY_CROUCH;
  case AKEYCODE_BUTTON_X: return &KEY_RELOAD;
  case AKEYCODE_BUTTON_Y: return &KEY_USE;
  case AKEYCODE_BUTTON_L1: return &KEY_PREV;
  case AKEYCODE_BUTTON_R1: return &KEY_NEXT;
  case AKEYCODE_BUTTON_START: return &KEY_ESC;
  case AKEYCODE_BUTTON_SELECT: return &KEY_EVA;
  case AKEYCODE_BUTTON_THUMBL: return &KEY_WALK;
  case AKEYCODE_BUTTON_THUMBR: return &KEY_VIEW;
  case AKEYCODE_DPAD_LEFT: return &KEY_MAP;
  case AKEYCODE_DPAD_RIGHT: return &KEY_EVA;
  default: return nullptr;
  }
}

const Key *Menu_Key(int32_t code) {
  switch (code) {
  case AKEYCODE_BUTTON_B:
  case AKEYCODE_BUTTON_START: return &KEY_ESC;
  case AKEYCODE_DPAD_UP: return &KEY_ARROW_UP;
  case AKEYCODE_DPAD_DOWN: return &KEY_ARROW_DOWN;
  case AKEYCODE_DPAD_LEFT: return &KEY_ARROW_LEFT;
  case AKEYCODE_DPAD_RIGHT: return &KEY_ARROW_RIGHT;
  default: return nullptr;
  }
}

// Keys a gamepad button holds, remembered so the release matches the press
// even when play and menus switch in between.
const Key *Pad_Held[AKEYCODE_BUTTON_MODE + 1];

void Pad_Button(int32_t code, bool down) {
  if (Play && (code == AKEYCODE_DPAD_UP || code == AKEYCODE_DPAD_DOWN)) {
    (code == AKEYCODE_DPAD_UP ? Gamepad.zoom_in : Gamepad.zoom_out) = down;
    return;
  }
  if (code < 0 || code > AKEYCODE_BUTTON_MODE)
    return;
  if (!down) {
    if (Pad_Held[code]) {
      Hold(*Pad_Held[code], SRC_PAD, false);
      Pad_Held[code] = nullptr;
    }
    if (code == AKEYCODE_BUTTON_A && Gamepad.menu_click) {
      Gamepad.menu_click = false;
      H.pointer_button(false);
    }
    return;
  }
  if (!Play && code == AKEYCODE_BUTTON_A) {
    Gamepad.menu_click = true;
    H.pointer_button(true);
    return;
  }
  const Key *k = Play ? Play_Key(code) : Menu_Key(code);
  if (k && !Pad_Held[code]) {
    Pad_Held[code] = k;
    Hold(*k, SRC_PAD, true);
  }
}

void Release_Pad() {
  Gamepad.zoom_in = Gamepad.zoom_out = false;
  for (int c = 0; c <= AKEYCODE_BUTTON_MODE; c++)
    if (Pad_Held[c]) {
      Hold(*Pad_Held[c], SRC_PAD, false);
      Pad_Held[c] = nullptr;
    }
  Stick_Keys(0, 0, SRC_PAD, Gamepad.w, Gamepad.a, Gamepad.s, Gamepad.d);
  if (Gamepad.lt)
    Hold_Mouse(1, SRC_PAD, Gamepad.lt = false);
  if (Gamepad.rt)
    Hold_Mouse(0, SRC_PAD, Gamepad.rt = false);
  if (Gamepad.menu_click) {
    Gamepad.menu_click = false;
    H.pointer_button(false);
  }
}

bool Is_Pad(int32_t source) {
  return (source & AINPUT_SOURCE_GAMEPAD) == AINPUT_SOURCE_GAMEPAD ||
         (source & AINPUT_SOURCE_JOYSTICK) == AINPUT_SOURCE_JOYSTICK;
}

double Now() {
  timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec + ts.tv_nsec * 1e-9;
}
double Last_Frame = 0;

/* ------------------------------------------------------------- drawing */

GLuint Program = 0, Vao = 0, Vbo = 0;
GLint Scale_Location = -1;
std::vector<float> Verts; // x, y, r, g, b, a

struct Color {
  float r, g, b, a;
};

void Tri(float x0, float y0, float x1, float y1, float x2, float y2, Color c) {
  const float v[] = {x0, y0, c.r, c.g, c.b, c.a, x1, y1, c.r, c.g, c.b, c.a, x2, y2, c.r, c.g, c.b, c.a};
  Verts.insert(Verts.end(), v, v + 18);
}

void Quad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, Color c) {
  Tri(x0, y0, x1, y1, x2, y2, c);
  Tri(x0, y0, x2, y2, x3, y3, c);
}

void Line(float x0, float y0, float x1, float y1, float t, Color c) {
  float dx = x1 - x0, dy = y1 - y0, len = std::sqrt(dx * dx + dy * dy);
  if (len <= 0)
    return;
  float nx = -dy / len * t / 2, ny = dx / len * t / 2;
  Quad(x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny, c);
}

const int SEGMENTS = 40;
const float PI = 3.14159265f;

void Disc(float x, float y, float r, Color c) {
  for (int i = 0; i < SEGMENTS; i++) {
    float a0 = 2 * PI * i / SEGMENTS, a1 = 2 * PI * (i + 1) / SEGMENTS;
    Tri(x, y, x + r * std::cos(a0), y + r * std::sin(a0), x + r * std::cos(a1), y + r * std::sin(a1), c);
  }
}

void Arc(float x, float y, float r, float t, float from, float to, Color c) {
  int n = std::max(4, (int)(SEGMENTS * (to - from) / (2 * PI)));
  for (int i = 0; i < n; i++) {
    float a0 = from + (to - from) * i / n, a1 = from + (to - from) * (i + 1) / n;
    float ri = r - t / 2, ro = r + t / 2;
    Quad(x + ri * std::cos(a0), y + ri * std::sin(a0), x + ro * std::cos(a0), y + ro * std::sin(a0),
         x + ro * std::cos(a1), y + ro * std::sin(a1), x + ri * std::cos(a1), y + ri * std::sin(a1), c);
  }
}

void Ring(float x, float y, float r, float t, Color c) { Arc(x, y, r, t, 0, 2 * PI, c); }

// 5x7 pixel letters for the button labels (only the ones used).
struct Glyph {
  char ch;
  unsigned char rows[7];
};
const Glyph Glyphs[] = {
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}}, {'C', {0x0F, 0x10, 0x10, 0x10, 0x10, 0x10, 0x0F}},
    {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}}, {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}}, {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
    {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}}, {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}}, {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}},
    {'<', {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02}}, {'>', {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08}},
};

void Text(const char *s, float cx, float cy, float px, Color c) {
  int n = (int)strlen(s);
  float w = (n * 6 - 1) * px, x0 = cx - w / 2, y0 = cy - 3.5f * px;
  for (int i = 0; i < n; i++) {
    const Glyph *g = nullptr;
    for (const Glyph &cand : Glyphs)
      if (cand.ch == s[i])
        g = &cand;
    if (!g)
      continue;
    for (int row = 0; row < 7; row++)
      for (int col = 0; col < 5; col++)
        if (g->rows[row] & (0x10 >> col)) {
          float x = x0 + (i * 6 + col) * px, y = y0 + row * px;
          Quad(x, y, x + px, y, x + px, y + px, x, y + px, c);
        }
  }
}

const Color FILL = {0.0f, 0.0f, 0.0f, 0.22f};
const Color FILL_DOWN = {1.0f, 1.0f, 1.0f, 0.28f};
const Color EDGE = {1.0f, 1.0f, 1.0f, 0.45f};
const Color MARK = {1.0f, 1.0f, 1.0f, 0.75f};

void Draw_Button(const Button &b) {
  bool down = b.pointer >= 0;
  Disc(b.x, b.y, b.r, down ? FILL_DOWN : FILL);
  float t = std::max(2.0f, Dp * 1.5f);
  Ring(b.x, b.y, b.r, t, EDGE);
  float r = b.r;
  switch (b.icon) {
  case ICON_FIRE: // crosshair
    Ring(b.x, b.y, r * 0.42f, t, MARK);
    Line(b.x - r * 0.72f, b.y, b.x - r * 0.25f, b.y, t, MARK);
    Line(b.x + r * 0.25f, b.y, b.x + r * 0.72f, b.y, t, MARK);
    Line(b.x, b.y - r * 0.72f, b.x, b.y - r * 0.25f, t, MARK);
    Line(b.x, b.y + r * 0.25f, b.x, b.y + r * 0.72f, t, MARK);
    break;
  case ICON_ALT: // scope: ring and dot
    Ring(b.x, b.y, r * 0.5f, t, MARK);
    Disc(b.x, b.y, r * 0.12f, MARK);
    break;
  case ICON_JUMP: // up chevron
    Line(b.x - r * 0.45f, b.y + r * 0.2f, b.x, b.y - r * 0.3f, t * 1.4f, MARK);
    Line(b.x, b.y - r * 0.3f, b.x + r * 0.45f, b.y + r * 0.2f, t * 1.4f, MARK);
    break;
  case ICON_CROUCH: // down chevron over a floor line
    Line(b.x - r * 0.45f, b.y - r * 0.3f, b.x, b.y + r * 0.15f, t * 1.4f, MARK);
    Line(b.x, b.y + r * 0.15f, b.x + r * 0.45f, b.y - r * 0.3f, t * 1.4f, MARK);
    Line(b.x - r * 0.5f, b.y + r * 0.45f, b.x + r * 0.5f, b.y + r * 0.45f, t, MARK);
    break;
  case ICON_RELOAD: { // circular arrow
    Arc(b.x, b.y, r * 0.45f, t * 1.2f, -PI * 0.35f, PI * 1.3f, MARK);
    float ax = b.x + r * 0.45f * std::cos(-PI * 0.35f), ay = b.y + r * 0.45f * std::sin(-PI * 0.35f);
    Tri(ax - r * 0.22f, ay - r * 0.05f, ax + r * 0.18f, ay - r * 0.12f, ax + r * 0.02f, ay + r * 0.25f, MARK);
    break;
  }
  case ICON_TEXT: Text(b.label, b.x, b.y, std::max(1.0f, std::round(r * 0.075f)), MARK); break;
  }
}

GLuint Compile(GLenum type, const char *src) {
  GLuint s = glCreateShader(type);
  glShaderSource(s, 1, &src, nullptr);
  glCompileShader(s);
  GLint ok = 0;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char log[512] = {};
    glGetShaderInfoLog(s, sizeof(log), nullptr, log);
    LOGI("touch controls: shader error: %s", log);
  }
  return s;
}

bool Make_Program() {
  if (Program)
    return true;
  const char *vs = "#version 300 es\n"
                   "layout(location = 0) in vec2 p;\n"
                   "layout(location = 1) in vec4 c;\n"
                   "uniform vec2 s;\n"
                   "out vec4 v;\n"
                   "void main() { v = c; gl_Position = vec4(p.x * s.x - 1.0, 1.0 - p.y * s.y, 0.0, 1.0); }\n";
  const char *fs = "#version 300 es\n"
                   "precision mediump float;\n"
                   "in vec4 v;\n"
                   "out vec4 o;\n"
                   "void main() { o = v; }\n";
  GLuint p = glCreateProgram();
  GLuint a = Compile(GL_VERTEX_SHADER, vs), b = Compile(GL_FRAGMENT_SHADER, fs);
  glAttachShader(p, a);
  glAttachShader(p, b);
  glLinkProgram(p);
  glDeleteShader(a);
  glDeleteShader(b);
  GLint ok = 0;
  glGetProgramiv(p, GL_LINK_STATUS, &ok);
  if (!ok) {
    LOGI("touch controls: program link failed");
    glDeleteProgram(p);
    return false;
  }
  Program = p;
  Scale_Location = glGetUniformLocation(p, "s");
  glGenVertexArrays(1, &Vao);
  glGenBuffers(1, &Vbo);
  return true;
}

} // namespace

/* ----------------------------------------------------------------- API */

void Init(const Host &host, int density_dpi) {
  H = host;
  Dp = density_dpi > 0 ? density_dpi / 160.0f : 1.0f;
}

bool In_Play() { return Play; }

void Set_Compatibility(bool enabled) { Compatibility = enabled; }
void Missing_Profile(bool missing) { MissingProfile = missing; }
void Input_Status(bool movement) { EngineMovement = movement; }

// Use the same mobile state as the virtual keyboard. In compatibility mode
// it drives actions directly, independently of the PC key configuration.
void Apply_Mobile_Input(float *v, float sensitivity, bool invert) {
  if (!Play || !Direct_Mode()) {
    Clear_Presses();
    return;
  }
  auto held = [](Key key) { return Held[key.scan] != 0; };
  auto hit = [](Key key) { return Pressed[key.scan]; };
  v[INPUT_FUNCTION_MOVE_FORWARD] = held(KEY_W);
  v[INPUT_FUNCTION_MOVE_BACKWARD] = held(KEY_S);
  v[INPUT_FUNCTION_MOVE_LEFT] = held(KEY_A);
  v[INPUT_FUNCTION_MOVE_RIGHT] = held(KEY_D);
  v[INPUT_FUNCTION_WALK_MODE] = held(KEY_WALK);
  v[INPUT_FUNCTION_MOVE_UP] = held(KEY_JUMP);
  v[INPUT_FUNCTION_MOVE_DOWN] = held(KEY_CROUCH);
  v[INPUT_FUNCTION_CROUCH] = held(KEY_CROUCH);
  v[INPUT_FUNCTION_JUMP] = hit(KEY_JUMP);
  v[INPUT_FUNCTION_ACTION] = hit(KEY_USE);
  v[INPUT_FUNCTION_RELOAD_WEAPON] = hit(KEY_RELOAD);
  v[INPUT_FUNCTION_FIRST_PERSON_TOGGLE] = hit(KEY_VIEW);
  v[INPUT_FUNCTION_NEXT_WEAPON] = hit(KEY_NEXT);
  v[INPUT_FUNCTION_PREV_WEAPON] = hit(KEY_PREV);
  v[INPUT_FUNCTION_MENU_TOGGLE] = hit(KEY_ESC);
  v[INPUT_FUNCTION_EVA_MAP_SCREEN] = hit(KEY_MAP);
  v[INPUT_FUNCTION_EVA_OBJECTIVES_SCREEN] = hit(KEY_EVA);
  v[INPUT_FUNCTION_FIRE_WEAPON_PRIMARY] = Held_Mouse[0] || MousePressed[0];
  v[INPUT_FUNCTION_FIRE_WEAPON_SECONDARY] = Held_Mouse[1] || MousePressed[1];
  v[INPUT_FUNCTION_USE_WEAPON] = MousePressed[1];
  float x = LookX * sensitivity, y = LookY * sensitivity * (invert ? 1 : -1);
  v[INPUT_FUNCTION_WEAPON_LEFT] = std::max(-x, 0.0f);
  v[INPUT_FUNCTION_WEAPON_RIGHT] = std::max(x, 0.0f);
  v[INPUT_FUNCTION_WEAPON_UP] = std::max(y, 0.0f);
  v[INPUT_FUNCTION_WEAPON_DOWN] = std::max(-y, 0.0f);
  Clear_Presses();
}

int Pad_Zoom() { return Play ? int(Gamepad.zoom_in) - int(Gamepad.zoom_out) : 0; }

void Frame() {
  // Play: a level is running, the player exists, and no dialog (menus,
  // the in-game menu, message boxes) is up.
  GameModeClass *combat = GameModeManager::Find("Combat");
  bool play = combat && combat->Is_Active() && !CombatManager::Is_Loading_Level() &&
              CombatManager::Get_The_Star() != nullptr && DialogMgrClass::Get_Dialog_Count() == 0;
  if (play != Play) {
    Release_All();
    Play = play;
    LOGI("controls: %s", play ? "play (touch controls)" : "menus (touch is the mouse)");
    H.mode_changed(play);
  }

  double now = Now();
  float dt = Last_Frame > 0 ? (float)std::min(0.1, now - Last_Frame) : 0;
  Last_Frame = now;
  float lx = Dead(Gamepad.lx), ly = Dead(Gamepad.ly), rx = Dead(Gamepad.rx), ry = Dead(Gamepad.ry);
  if (Play) {
    Stick_Keys(lx, ly, SRC_PAD, Gamepad.w, Gamepad.a, Gamepad.s, Gamepad.d);
    // Q3EControllerControl.Update: the right stick turns at a speed set by
    // its tilt, every frame while held. Touch look sticks do the same.
    float tx = rx, ty = ry;
    for (const Finger &f : Fingers)
      if (f.id >= 0 && (f.role == ROLE_LOOK || (f.role == ROLE_BUTTON && Buttons[f.button].look))) {
        tx += f.tx;
        ty += f.ty;
      }
    Look_Rate(std::max(-1.0f, std::min(1.0f, tx)), std::max(-1.0f, std::min(1.0f, ty)), dt);
  } else {
    float mx = lx + rx, my = ly + ry;
    if (mx || my)
      H.pointer_by(mx * PAD_CURSOR_DP_PER_S * Dp * dt, my * PAD_CURSOR_DP_PER_S * Dp * dt);
  }
}

bool Handle_Touch(const AInputEvent *event) {
  if (!Play)
    return false;
  Overlay_Visible = true;
  int32_t action = AMotionEvent_getAction(event);
  int32_t kind = action & AMOTION_EVENT_ACTION_MASK;
  size_t index = (size_t)((action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
  switch (kind) {
  case AMOTION_EVENT_ACTION_DOWN:
  case AMOTION_EVENT_ACTION_POINTER_DOWN:
    Finger_Down(AMotionEvent_getPointerId(event, index), AMotionEvent_getX(event, index),
                AMotionEvent_getY(event, index));
    break;
  case AMOTION_EVENT_ACTION_MOVE:
    for (size_t i = 0; i < AMotionEvent_getPointerCount(event); i++)
      Finger_Move(AMotionEvent_getPointerId(event, i), AMotionEvent_getX(event, i), AMotionEvent_getY(event, i));
    break;
  case AMOTION_EVENT_ACTION_UP:
  case AMOTION_EVENT_ACTION_POINTER_UP: Finger_Up(AMotionEvent_getPointerId(event, index)); break;
  case AMOTION_EVENT_ACTION_CANCEL: Release_Touch(); break;
  default: break;
  }
  return true;
}

bool Handle_Gamepad_Key(const AInputEvent *event) {
  int32_t code = AKeyEvent_getKeyCode(event);
  bool pad_button = code >= AKEYCODE_BUTTON_A && code <= AKEYCODE_BUTTON_MODE;
  bool dpad = code >= AKEYCODE_DPAD_UP && code <= AKEYCODE_DPAD_RIGHT;
  if (!pad_button && !(dpad && Is_Pad(AInputEvent_getSource(event))))
    return false;
  int32_t action = AKeyEvent_getAction(event);
  if (action != AKEY_EVENT_ACTION_DOWN && action != AKEY_EVENT_ACTION_UP)
    return true;
  if (AKeyEvent_getRepeatCount(event) > 0)
    return true;
  Overlay_Visible = false;
  Pad_Button(code, action == AKEY_EVENT_ACTION_DOWN);
  return true;
}

bool Handle_Gamepad_Motion(const AInputEvent *event) {
  if (!Is_Pad(AInputEvent_getSource(event)))
    return false;
  auto axis = [event](int32_t a) { return AMotionEvent_getAxisValue(event, a, 0); };
  Gamepad.lx = axis(AMOTION_EVENT_AXIS_X);
  Gamepad.ly = axis(AMOTION_EVENT_AXIS_Y);
  Gamepad.rx = axis(AMOTION_EVENT_AXIS_Z);
  Gamepad.ry = axis(AMOTION_EVENT_AXIS_RZ);
  float lt = std::max(axis(AMOTION_EVENT_AXIS_LTRIGGER), axis(AMOTION_EVENT_AXIS_BRAKE));
  float rt = std::max(axis(AMOTION_EVENT_AXIS_RTRIGGER), axis(AMOTION_EVENT_AXIS_GAS));
  if (Play) {
    if ((lt > 0.5f) != Gamepad.lt)
      Hold_Mouse(1, SRC_PAD, Gamepad.lt = lt > 0.5f);
    if ((rt > 0.5f) != Gamepad.rt)
      Hold_Mouse(0, SRC_PAD, Gamepad.rt = rt > 0.5f);
  }
  // A d-pad that reports as a hat (axes, not keys): the same as its keys.
  int hx = (int)std::lround(axis(AMOTION_EVENT_AXIS_HAT_X)), hy = (int)std::lround(axis(AMOTION_EVENT_AXIS_HAT_Y));
  if (hx != Gamepad.hat_x) {
    if (Gamepad.hat_x)
      Pad_Button(Gamepad.hat_x < 0 ? AKEYCODE_DPAD_LEFT : AKEYCODE_DPAD_RIGHT, false);
    if (hx)
      Pad_Button(hx < 0 ? AKEYCODE_DPAD_LEFT : AKEYCODE_DPAD_RIGHT, true);
    Gamepad.hat_x = hx;
  }
  if (hy != Gamepad.hat_y) {
    if (Gamepad.hat_y)
      Pad_Button(Gamepad.hat_y < 0 ? AKEYCODE_DPAD_UP : AKEYCODE_DPAD_DOWN, false);
    if (hy)
      Pad_Button(hy < 0 ? AKEYCODE_DPAD_UP : AKEYCODE_DPAD_DOWN, true);
    Gamepad.hat_y = hy;
  }
  if (std::fabs(Gamepad.lx) > PAD_DEAD || std::fabs(Gamepad.ly) > PAD_DEAD || std::fabs(Gamepad.rx) > PAD_DEAD ||
      std::fabs(Gamepad.ry) > PAD_DEAD || lt > 0.5f || rt > 0.5f)
    Overlay_Visible = false;
  return true;
}

void Release_All() {
  Release_Touch();
  Release_Pad();
  for (int s = 0; s < 256; s++)
    if (Held[s]) {
      Held[s] = 0;
      H.key(s, 0, false);
    }
  for (int b = 0; b < 2; b++)
    if (Held_Mouse[b]) {
      Held_Mouse[b] = 0;
      H.mouse_button(b, false);
    }
  Look_Rest_X = Look_Rest_Y = LookX = LookY = 0;
  Gamepad = Pad{};
  EngineMovement = false;
  Clear_Presses();
}

void Draw(int w, int h) {
  if (w <= 0 || h <= 0)
    return;
  Layout(w, h);
  if ((!Play || !Overlay_Visible) && !Compatibility)
    return;
  if (!Make_Program())
    return;

  Verts.clear();
  if (Compatibility) {
    // Diagnostic lights: play mode, mobile movement, engine movement.
    const bool moving = Held[KEY_W.scan] || Held[KEY_A.scan] || Held[KEY_S.scan] || Held[KEY_D.scan];
    const bool state[] = {Play, moving, EngineMovement};
    for (int i = 0; i < 3; ++i) {
      float x = w / 2.0f + (i - 1) * 17 * Dp;
      Disc(x, 14 * Dp, 6 * Dp, Color{0, 0, 0, 0.8f});
      Disc(x, 14 * Dp, 4 * Dp, state[i] ? Color{0.25f, 1, 0.65f, 1} : Color{0.52f, 0.52f, 0.52f, 1});
    }
  }
  if (Play && Overlay_Visible) {
  // Stick: base ring, knob.
  float t = std::max(2.0f, Dp * 1.5f);
  Disc(Joy.x, Joy.y, Joy.r, FILL);
  Ring(Joy.x, Joy.y, Joy.r, t, EDGE);
  Disc(Joy.x + Joy.kx * Joy.r * 0.6f, Joy.y + Joy.ky * Joy.r * 0.6f, Joy.r * 0.38f,
       Joy.pointer >= 0 ? FILL_DOWN : Color{1, 1, 1, 0.18f});
  Ring(Joy.x + Joy.kx * Joy.r * 0.6f, Joy.y + Joy.ky * Joy.r * 0.6f, Joy.r * 0.38f, t, EDGE);
  for (const Button &b : Buttons)
    Draw_Button(b);
  // A look stick while a thumb holds one: where it landed, and the tilt.
  for (const Finger &f : Fingers)
    if (f.id >= 0 && f.role == ROLE_LOOK) {
      float r = LOOK_STICK_DP * Dp;
      Ring(f.ox, f.oy, r, t, EDGE);
      Disc(f.ox + f.tx * r, f.oy + f.ty * r, r * 0.35f, FILL_DOWN);
    }

  }
  // Save what is changed; the D3D9 layer keeps its own copy of this state.
  GLint program, vao, array_buffer, draw_fb, viewport[4], src_rgb, dst_rgb, src_a, dst_a, eq_rgb, eq_a;
  GLboolean blend, depth, cull, scissor, stencil, mask[4];
  glGetIntegerv(GL_CURRENT_PROGRAM, &program);
  glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
  glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &array_buffer);
  glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw_fb);
  glGetIntegerv(GL_VIEWPORT, viewport);
  glGetIntegerv(GL_BLEND_SRC_RGB, &src_rgb);
  glGetIntegerv(GL_BLEND_DST_RGB, &dst_rgb);
  glGetIntegerv(GL_BLEND_SRC_ALPHA, &src_a);
  glGetIntegerv(GL_BLEND_DST_ALPHA, &dst_a);
  glGetIntegerv(GL_BLEND_EQUATION_RGB, &eq_rgb);
  glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &eq_a);
  glGetBooleanv(GL_COLOR_WRITEMASK, mask);
  blend = glIsEnabled(GL_BLEND);
  depth = glIsEnabled(GL_DEPTH_TEST);
  cull = glIsEnabled(GL_CULL_FACE);
  scissor = glIsEnabled(GL_SCISSOR_TEST);
  stencil = glIsEnabled(GL_STENCIL_TEST);

  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
  glViewport(0, 0, w, h);
  glEnable(GL_BLEND);
  glBlendEquation(GL_FUNC_ADD);
  glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glDisable(GL_SCISSOR_TEST);
  glDisable(GL_STENCIL_TEST);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  glUseProgram(Program);
  glUniform2f(Scale_Location, 2.0f / w, 2.0f / h);
  glBindVertexArray(Vao);
  glBindBuffer(GL_ARRAY_BUFFER, Vbo);
  glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(Verts.size() * sizeof(float)), Verts.data(), GL_STREAM_DRAW);
  glEnableVertexAttribArray(0);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void *)0);
  glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void *)(2 * sizeof(float)));
  glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(Verts.size() / 6));

  glBindBuffer(GL_ARRAY_BUFFER, (GLuint)array_buffer);
  glBindVertexArray((GLuint)vao);
  glUseProgram((GLuint)program);
  glColorMask(mask[0], mask[1], mask[2], mask[3]);
  auto set = [](GLenum cap, GLboolean on) { on ? glEnable(cap) : glDisable(cap); };
  set(GL_BLEND, blend);
  set(GL_DEPTH_TEST, depth);
  set(GL_CULL_FACE, cull);
  set(GL_SCISSOR_TEST, scissor);
  set(GL_STENCIL_TEST, stencil);
  glBlendEquationSeparate((GLenum)eq_rgb, (GLenum)eq_a);
  glBlendFuncSeparate((GLenum)src_rgb, (GLenum)dst_rgb, (GLenum)src_a, (GLenum)dst_a);
  glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)draw_fb);
}

} // namespace Touch_Controls
