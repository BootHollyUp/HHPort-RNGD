/*
** Android entry point for the Rebel portable build (NativeActivity + EGL).
**
** One thread owns the engine and the GL context. android_main (from
** native_app_glue) creates an OpenGL ES 3 context, then runs the unmodified
** WinMain on this same thread. The engine yields once per presented frame
** (Rebel_Frame_Yield -> Rebel_Host_Frame): there the host swaps buffers and
** drains Android events. While the app is paused or has no window, that call
** waits on the looper until it can draw again. The EGL context, and with it
** every GL object the engine made, outlives the window surface.
**
** Paths (all app-owned, no storage permission):
**   <internal files>/renegade      the player's own game files (import)
**   <external app files>/renegade  bring-up alternative: adb push target
**   <internal files>/persist       registry (settings) and other state
*/
#include "windows.h"

#include <android/configuration.h>
#include <android/log.h>
#include <android/looper.h>
#include <android/native_activity.h>
#include <android/window.h>
#include <android_native_app_glue.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>

#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <pthread.h>
#include <string>
#include <vector>
#include <sys/stat.h>
#include <unistd.h>

#include "registry.h"
#include "_globals.h"
#include "dx8wrapper.h"
#define private public
#include "directinput.h"
#undef private
#include "vector2.h"
#include "touch_controls.h"

int PASCAL WinMain(HINSTANCE instance, HINSTANCE prev, LPSTR cmdline, int show);

extern "C" void Rebel_Set_Command_Line(const char *cmd);
extern "C" void Rebel_Set_Screen_Size(int w, int h);
extern "C" void Rebel_Post_Message(UINT msg, WPARAM wp, LPARAM lp);
extern "C" void Rebel_Input_Key(int scan_code, int down);
extern "C" void Rebel_Input_Mouse_Button(int button, int down);
extern "C" void Rebel_Input_Mouse_Wheel(int dz);
extern "C" void Rebel_Input_Mouse_Move(int dx, int dy);
extern "C" int Rebel_Back_Buffer_Size(int *w, int *h); // gfx/d3d9_device.cpp
extern "C" void Rebel_Input_Release_All(void);
extern "C" void Rebel_Registry_Flush(void);
extern "C" void Rebel_Audio_Update(void);
extern "C" void Rebel_Audio_Set_Paused(int paused);

#define LOG_TAG "HHPortCCR"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

/* --------------------------------------------------------- fault report */

// Logs a fault as offsets into this library (frame-pointer walk from the
// faulting context), then hands the signal back to the previous handler
// (debuggerd) by restoring it: the faulting instruction runs again and the
// usual tombstone follows. Symbolize the offsets with llvm-symbolizer
// against the unstripped libhhccr.so of the same build id. This matters where
// the tombstone shows no guest frames (ARM translation on x86 emulators).
// Installed by a priority constructor, before the engine's static ones run.
#if defined(__aarch64__)
#include <dlfcn.h>
#include <signal.h>
#include <ucontext.h>

namespace {
const int FaultSignals[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE};
struct sigaction PreviousAction[sizeof(FaultSignals) / sizeof(FaultSignals[0])];

void Log_Frame(int index, uintptr_t pc) {
  Dl_info info;
  if (dladdr((void *)pc, &info) && info.dli_fbase) {
    const char *name = info.dli_fname ? strrchr(info.dli_fname, '/') : nullptr;
    name = name ? name + 1 : (info.dli_fname ? info.dli_fname : "?");
    __android_log_print(ANDROID_LOG_FATAL, LOG_TAG, "  #%02d pc %08zx  %s", index,
                        (size_t)(pc - (uintptr_t)info.dli_fbase), name);
  } else {
    __android_log_print(ANDROID_LOG_FATAL, LOG_TAG, "  #%02d pc %016zx  ?", index, (size_t)pc);
  }
}

void Fault_Handler(int sig, siginfo_t *si, void *context) {
  const ucontext_t *uc = (const ucontext_t *)context;
  uintptr_t pc = (uintptr_t)uc->uc_mcontext.pc;
  uintptr_t lr = (uintptr_t)uc->uc_mcontext.regs[30];
  uintptr_t fp = (uintptr_t)uc->uc_mcontext.regs[29];
  __android_log_print(ANDROID_LOG_FATAL, LOG_TAG, "fatal signal %d code %d, fault addr %p, tid %d", sig, si->si_code,
                      si->si_addr, gettid());
  Log_Frame(0, pc);
  Log_Frame(1, lr);
  for (int i = 2; i < 40 && fp && (fp & 15) == 0; i++) {
    const uintptr_t *frame = (const uintptr_t *)fp;
    uintptr_t next = frame[0], ret = frame[1];
    if (!ret)
      break;
    Log_Frame(i, ret);
    if (next <= fp)
      break;
    fp = next;
  }
  for (size_t i = 0; i < sizeof(FaultSignals) / sizeof(FaultSignals[0]); i++)
    if (FaultSignals[i] == sig)
      sigaction(sig, &PreviousAction[i], nullptr);
}

__attribute__((constructor(101))) void Install_Fault_Handler(void) {
  struct sigaction action = {};
  action.sa_sigaction = Fault_Handler;
  action.sa_flags = SA_SIGINFO | SA_ONSTACK;
  sigemptyset(&action.sa_mask);
  for (size_t i = 0; i < sizeof(FaultSignals) / sizeof(FaultSignals[0]); i++)
    sigaction(FaultSignals[i], &action, &PreviousAction[i]);
}
} // namespace
#endif

namespace {

android_app *App = nullptr;

EGLDisplay Display = EGL_NO_DISPLAY;
EGLConfig Config = nullptr;
EGLContext Context = EGL_NO_CONTEXT;
EGLSurface Surface = EGL_NO_SURFACE;
EGLSurface Placeholder = EGL_NO_SURFACE; // 1x1 pbuffer when surfaceless is missing
bool Surfaceless = false;
int SurfaceW = 0, SurfaceH = 0;

bool Resumed = false;
bool Engine_Started = false;
int BackW = 0, BackH = 0; // resolution handed to the game (registry)

/* ------------------------------------------------------------- logging */

// The engine reports through stdio; forward both streams to logcat.
int LogPipe[2] = {-1, -1};

void *Log_Thread(void *) {
  char buf[1024];
  size_t used = 0;
  for (;;) {
    ssize_t n = read(LogPipe[0], buf + used, sizeof(buf) - 1 - used);
    if (n <= 0)
      break;
    used += (size_t)n;
    size_t start = 0;
    for (size_t i = 0; i < used; i++) {
      if (buf[i] == '\n') {
        buf[i] = 0;
        __android_log_write(ANDROID_LOG_INFO, "HHPortCCR-engine", buf + start);
        start = i + 1;
      }
    }
    if (start == 0 && used == sizeof(buf) - 1) { // over-long line
      buf[used] = 0;
      __android_log_write(ANDROID_LOG_INFO, "HHPortCCR-engine", buf);
      used = 0;
    } else if (start > 0) {
      memmove(buf, buf + start, used - start);
      used -= start;
    }
  }
  return nullptr;
}

void Redirect_Stdio() {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  setvbuf(stderr, nullptr, _IONBF, 0);
  if (pipe(LogPipe) != 0)
    return;
  dup2(LogPipe[1], STDOUT_FILENO);
  dup2(LogPipe[1], STDERR_FILENO);
  pthread_t t;
  if (pthread_create(&t, nullptr, Log_Thread, nullptr) == 0)
    pthread_detach(t);
}

/* ----------------------------------------------------------------- EGL */

bool Egl_Init_Display() {
  Display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
  if (Display == EGL_NO_DISPLAY || !eglInitialize(Display, nullptr, nullptr)) {
    LOGE("eglInitialize failed: 0x%x", eglGetError());
    return false;
  }
  // RGB888 window configs that render OpenGL ES 3. Some drivers (the Android
  // emulator's among them) tag ES 3 capable configs with the ES 2 bit only:
  // fall back to those, and let the ES 3 context creation below decide.
  const EGLint renderable[] = {EGL_OPENGL_ES3_BIT_KHR, EGL_OPENGL_ES2_BIT};
  EGLConfig configs[64];
  EGLint count = 0;
  for (EGLint type : renderable) {
    const EGLint attribs[] = {EGL_RENDERABLE_TYPE, type, EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RED_SIZE, 8,
                              EGL_GREEN_SIZE,      8,    EGL_BLUE_SIZE,    8,              EGL_NONE};
    if (eglChooseConfig(Display, attribs, configs, 64, &count) && count > 0) {
      if (type != EGL_OPENGL_ES3_BIT_KHR)
        LOGI("no config tagged ES 3: trying ES 2 tagged configs");
      break;
    }
    count = 0;
  }
  if (count <= 0) {
    LOGE("no RGB888 window EGL config for OpenGL ES");
    return false;
  }
  // The engine renders into its own framebuffers: the window needs colour
  // only. Prefer an exact RGB888 config without depth, stencil or MSAA.
  int best = -1, best_score = 1 << 30;
  for (int i = 0; i < count; i++) {
    EGLint r, g, b, a, d, s, ms;
    eglGetConfigAttrib(Display, configs[i], EGL_RED_SIZE, &r);
    eglGetConfigAttrib(Display, configs[i], EGL_GREEN_SIZE, &g);
    eglGetConfigAttrib(Display, configs[i], EGL_BLUE_SIZE, &b);
    eglGetConfigAttrib(Display, configs[i], EGL_ALPHA_SIZE, &a);
    eglGetConfigAttrib(Display, configs[i], EGL_DEPTH_SIZE, &d);
    eglGetConfigAttrib(Display, configs[i], EGL_STENCIL_SIZE, &s);
    eglGetConfigAttrib(Display, configs[i], EGL_SAMPLES, &ms);
    if (r != 8 || g != 8 || b != 8)
      continue;
    int score = a + d + s + ms * 64;
    if (score < best_score) {
      best_score = score;
      best = i;
    }
  }
  if (best < 0) {
    LOGE("no exact RGB888 EGL config");
    return false;
  }
  Config = configs[best];
  const EGLint ctx_attribs[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
  Context = eglCreateContext(Display, Config, EGL_NO_CONTEXT, ctx_attribs);
  if (Context == EGL_NO_CONTEXT) {
    LOGE("eglCreateContext (ES 3) failed: 0x%x", eglGetError());
    return false;
  }
  const char *exts = eglQueryString(Display, EGL_EXTENSIONS);
  Surfaceless = exts && strstr(exts, "EGL_KHR_surfaceless_context");
  if (!Surfaceless) {
    const EGLint pb[] = {EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE};
    Placeholder = eglCreatePbufferSurface(Display, Config, pb);
    if (Placeholder == EGL_NO_SURFACE)
      LOGE("no surfaceless context and no pbuffer (0x%x): the context is current only with a window",
           eglGetError());
  }
  return true;
}

// Keeps the context current on this thread while there is no window, so
// work the engine does in the background (loading) still has GL.
void Egl_Make_Current_Without_Window() {
  if (Context == EGL_NO_CONTEXT)
    return;
  EGLSurface s = Surfaceless ? EGL_NO_SURFACE : Placeholder;
  if (!eglMakeCurrent(Display, s, s, Context))
    LOGE("eglMakeCurrent without window failed: 0x%x", eglGetError());
}

bool Egl_Attach_Window(ANativeWindow *window) {
  if (Context == EGL_NO_CONTEXT && !Egl_Init_Display())
    return false;
  Surface = eglCreateWindowSurface(Display, Config, window, nullptr);
  if (Surface == EGL_NO_SURFACE) {
    LOGE("eglCreateWindowSurface failed: 0x%x", eglGetError());
    return false;
  }
  if (!eglMakeCurrent(Display, Surface, Surface, Context)) {
    LOGE("eglMakeCurrent failed: 0x%x", eglGetError());
    eglDestroySurface(Display, Surface);
    Surface = EGL_NO_SURFACE;
    return false;
  }
  eglSwapInterval(Display, 1);
  eglQuerySurface(Display, Surface, EGL_WIDTH, &SurfaceW);
  eglQuerySurface(Display, Surface, EGL_HEIGHT, &SurfaceH);
  LOGI("window surface %dx%d", SurfaceW, SurfaceH);
  return true;
}

void Egl_Detach_Window() {
  if (Surface == EGL_NO_SURFACE)
    return;
  Egl_Make_Current_Without_Window();
  eglDestroySurface(Display, Surface);
  Surface = EGL_NO_SURFACE;
}

/* --------------------------------------------------------------- input */

struct KeyMap {
  int32_t android;
  int scan; // DirectInput scan code (DIK_*)
  int vk;   // Win32 virtual key
};

// Android key codes the game understands, as a PC keyboard would send them.
const KeyMap Keys[] = {
    {AKEYCODE_BACK, 0x01, 0x1B},        {AKEYCODE_ESCAPE, 0x01, 0x1B},      {AKEYCODE_ENTER, 0x1C, 0x0D},
    {AKEYCODE_NUMPAD_ENTER, 0x9C, 0x0D}, {AKEYCODE_SPACE, 0x39, 0x20},       {AKEYCODE_TAB, 0x0F, 0x09},
    {AKEYCODE_DEL, 0x0E, 0x08},          {AKEYCODE_FORWARD_DEL, 0xD3, 0x2E}, {AKEYCODE_SHIFT_LEFT, 0x2A, 0x10},
    {AKEYCODE_SHIFT_RIGHT, 0x36, 0x10},  {AKEYCODE_CTRL_LEFT, 0x1D, 0x11},   {AKEYCODE_CTRL_RIGHT, 0x9D, 0x11},
    {AKEYCODE_ALT_LEFT, 0x38, 0x12},     {AKEYCODE_ALT_RIGHT, 0xB8, 0x12},   {AKEYCODE_DPAD_UP, 0xC8, 0x26},
    {AKEYCODE_DPAD_DOWN, 0xD0, 0x28},    {AKEYCODE_DPAD_LEFT, 0xCB, 0x25},   {AKEYCODE_DPAD_RIGHT, 0xCD, 0x27},
    {AKEYCODE_DPAD_CENTER, 0x1C, 0x0D},  {AKEYCODE_BUTTON_A, 0x1C, 0x0D},    {AKEYCODE_BUTTON_B, 0x01, 0x1B},
    {AKEYCODE_PAGE_UP, 0xC9, 0x21},      {AKEYCODE_PAGE_DOWN, 0xD1, 0x22},   {AKEYCODE_MOVE_HOME, 0xC7, 0x24},
    {AKEYCODE_MOVE_END, 0xCF, 0x23},     {AKEYCODE_INSERT, 0xD2, 0x2D},      {AKEYCODE_F1, 0x3B, 0x70},
    {AKEYCODE_F2, 0x3C, 0x71},           {AKEYCODE_F3, 0x3D, 0x72},          {AKEYCODE_F4, 0x3E, 0x73},
    {AKEYCODE_F5, 0x3F, 0x74},           {AKEYCODE_F6, 0x40, 0x75},          {AKEYCODE_F7, 0x41, 0x76},
    {AKEYCODE_F8, 0x42, 0x77},           {AKEYCODE_F9, 0x43, 0x78},          {AKEYCODE_F10, 0x44, 0x79},
    {AKEYCODE_F11, 0x57, 0x7A},          {AKEYCODE_F12, 0x58, 0x7B},
};

// Punctuation as the on-screen keyboard sends it (US layout key codes, shift
// for the upper symbol). Characters without a key arrive as text and are not
// mapped yet.
struct PunctMap {
  int32_t android;
  int scan, vk;
  char ch, shifted;
};
const PunctMap Punct[] = {
    {AKEYCODE_PERIOD, 0x34, 0xBE, '.', '>'},       {AKEYCODE_COMMA, 0x33, 0xBC, ',', '<'},
    {AKEYCODE_MINUS, 0x0C, 0xBD, '-', '_'},        {AKEYCODE_EQUALS, 0x0D, 0xBB, '=', '+'},
    {AKEYCODE_APOSTROPHE, 0x28, 0xDE, '\'', '"'},  {AKEYCODE_SEMICOLON, 0x27, 0xBA, ';', ':'},
    {AKEYCODE_SLASH, 0x35, 0xBF, '/', '?'},        {AKEYCODE_BACKSLASH, 0x2B, 0xDC, '\\', '|'},
    {AKEYCODE_LEFT_BRACKET, 0x1A, 0xDB, '[', '{'}, {AKEYCODE_RIGHT_BRACKET, 0x1B, 0xDD, ']', '}'},
    {AKEYCODE_GRAVE, 0x29, 0xC0, '`', '~'},        {AKEYCODE_PLUS, 0x0D, 0xBB, '+', '+'},
    {AKEYCODE_AT, 0x03, 0x32, '@', '@'},           {AKEYCODE_STAR, 0x09, 0x38, '*', '*'},
    {AKEYCODE_POUND, 0x04, 0x33, '#', '#'},
};

// Letter scan codes in A..Z order (US layout positions).
const int Letter_Scan[26] = {0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
                             0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C};

bool Map_Key(int32_t code, int &scan, int &vk, int &ch, bool shift) {
  ch = 0;
  if (code >= AKEYCODE_A && code <= AKEYCODE_Z) {
    int i = code - AKEYCODE_A;
    scan = Letter_Scan[i];
    vk = 'A' + i;
    ch = (shift ? 'A' : 'a') + i;
    return true;
  }
  if (code >= AKEYCODE_0 && code <= AKEYCODE_9) {
    int d = code - AKEYCODE_0;
    scan = d == 0 ? 0x0B : 0x01 + d;
    vk = '0' + d;
    ch = shift ? ")!@#$%^&*("[d] : '0' + d;
    return true;
  }
  for (const PunctMap &p : Punct)
    if (p.android == code) {
      scan = p.scan;
      vk = p.vk;
      ch = shift ? p.shifted : p.ch;
      return true;
    }
  for (const KeyMap &k : Keys)
    if (k.android == code) {
      scan = k.scan;
      vk = k.vk;
      if (vk == 0x20 || vk == 0x0D || vk == 0x1B || vk == 0x08 || vk == 0x09)
        ch = vk;
      return true;
    }
  return false;
}

LPARAM Key_LParam(int scan, bool down, bool repeat) {
  LPARAM lp = 1 | ((scan & 0x7F) << 16) | (scan >= 0x80 ? 1 << 24 : 0);
  if (!down)
    lp |= (LPARAM)3 << 30;
  else if (repeat)
    lp |= (LPARAM)1 << 30;
  return lp;
}

// Same fit as Device::Present: back buffer centred in the surface. The live
// back buffer decides, not the requested resolution: the game may pick
// another mode (800x600 when the requested one is not offered).
bool Surface_To_Game(float sx, float sy, int &gx, int &gy) {
  int w = BackW, h = BackH;
  Rebel_Back_Buffer_Size(&w, &h);
  if (w <= 0 || h <= 0 || SurfaceW <= 0 || SurfaceH <= 0)
    return false;
  float s = std::min((float)SurfaceW / w, (float)SurfaceH / h);
  float bw = w * s, bh = h * s;
  float x0 = (SurfaceW - bw) / 2, y0 = (SurfaceH - bh) / 2;
  gx = (int)((sx - x0) / s);
  gy = (int)((sy - y0) / s);
  gx = std::max(0, std::min(w - 1, gx));
  gy = std::max(0, std::min(h - 1, gy));
  return true;
}

LPARAM XY_LParam(int x, int y) { return (LPARAM)(((y & 0xFFFF) << 16) | (x & 0xFFFF)); }

int Mouse_X = 0, Mouse_Y = 0;
bool Touch_Down = false;

void Pointer_To(int x, int y) {
  Mouse_X = x;
  Mouse_Y = y;
  DirectInput::Reset_Cursor_Pos(Vector2((float)x, (float)y));
  Rebel_Post_Message(WM_MOUSEMOVE, Touch_Down ? MK_LBUTTON : 0, XY_LParam(x, y));
}

void Left_Button(bool down) {
  Touch_Down = down;
  Rebel_Input_Mouse_Button(0, down ? 1 : 0);
  Rebel_Post_Message(down ? WM_LBUTTONDOWN : WM_LBUTTONUP, down ? MK_LBUTTON : 0, XY_LParam(Mouse_X, Mouse_Y));
}

/* What the touch controls and the gamepad do (Platform/android/touch_controls). */

void Controls_Key(int scan, int vk, bool down) {
  Rebel_Input_Key(scan, down ? 1 : 0);
  if (vk)
    Rebel_Post_Message(down ? WM_KEYDOWN : WM_KEYUP, (WPARAM)vk, Key_LParam(scan, down, false));
}

// Fire and the second fire in play: the game reads DirectInput there.
void Controls_Mouse_Button(int button, bool down) { Rebel_Input_Mouse_Button(button, down ? 1 : 0); }

void Controls_Mouse_Move(int dx, int dy) { Rebel_Input_Mouse_Move(dx, dy); }

// Gamepad cursor in menus: surface pixels -> game pixels, fractions kept.
float Cursor_X = 0, Cursor_Y = 0;
void Controls_Pointer_By(float dx, float dy) {
  int w = BackW, h = BackH;
  Rebel_Back_Buffer_Size(&w, &h);
  if (w <= 0 || h <= 0 || SurfaceW <= 0 || SurfaceH <= 0)
    return;
  float s = std::min((float)SurfaceW / w, (float)SurfaceH / h);
  if ((int)Cursor_X != Mouse_X || (int)Cursor_Y != Mouse_Y) {
    Cursor_X = (float)Mouse_X; // a touch moved the cursor meanwhile
    Cursor_Y = (float)Mouse_Y;
  }
  Cursor_X = std::max(0.0f, std::min((float)(w - 1), Cursor_X + dx / s));
  Cursor_Y = std::max(0.0f, std::min((float)(h - 1), Cursor_Y + dy / s));
  Pointer_To((int)Cursor_X, (int)Cursor_Y);
}

void Controls_Pointer_Button(bool down) {
  if (down != Touch_Down)
    Left_Button(down);
}

// The system keyboard, shown while a game edit control has focus or is
// tapped (Rebel_Host_Text_Input from WWUi). Its keys arrive as key events and
// go through Map_Key like a hardware keyboard. ANativeActivity_showSoftInput
// does nothing here (NativeActivity's view is not a text editor), so the
// activity's Java side shows it: HHPortActivity.setKeyboardVisible, which
// hands the work to the UI thread.
bool Text_Input_Shown = false;
void Text_Input(bool active) {
  if (!App || (!active && !Text_Input_Shown))
    return;
  Text_Input_Shown = active;
  JavaVM *vm = App->activity->vm;
  JNIEnv *env = nullptr;
  bool attached = false;
  if (vm->GetEnv((void **)&env, JNI_VERSION_1_6) == JNI_EDETACHED) {
    if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK)
      return;
    attached = true;
  }
  jobject activity = App->activity->clazz;
  jclass cls = env->GetObjectClass(activity);
  jmethodID method = env->GetMethodID(cls, "setKeyboardVisible", "(Z)V");
  if (method)
    env->CallVoidMethod(activity, method, (jboolean)active);
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    LOGE("keyboard: setKeyboardVisible failed");
  }
  env->DeleteLocalRef(cls);
  if (attached)
    vm->DetachCurrentThread();
  LOGI("keyboard %s", active ? "shown" : "hidden");
}

// Between play and menus a finger held as the mouse is let go, and the
// on-screen keyboard closes.
void Controls_Mode_Changed(bool) {
  if (Touch_Down)
    Left_Button(false);
  Text_Input(false);
}

int32_t Handle_Input(android_app *, AInputEvent *event) {
  if (!Engine_Started)
    return 0;
  int32_t type = AInputEvent_getType(event);
  if (type == AINPUT_EVENT_TYPE_KEY) {
    int32_t code = AKeyEvent_getKeyCode(event);
    int32_t action = AKeyEvent_getAction(event);
    if (code == AKEYCODE_VOLUME_UP || code == AKEYCODE_VOLUME_DOWN || code == AKEYCODE_VOLUME_MUTE)
      return 0; // the system handles volume
    if (Touch_Controls::Handle_Gamepad_Key(event))
      return 1;
    if (action != AKEY_EVENT_ACTION_DOWN && action != AKEY_EVENT_ACTION_UP)
      return 1;
    bool down = action == AKEY_EVENT_ACTION_DOWN;
    bool shift = (AKeyEvent_getMetaState(event) & AMETA_SHIFT_ON) != 0;
    int scan, vk, ch;
    if (!Map_Key(code, scan, vk, ch, shift))
      return 0;
    bool repeat = AKeyEvent_getRepeatCount(event) > 0;
    LPARAM lp = Key_LParam(scan, down, repeat);
    Rebel_Input_Key(scan, down ? 1 : 0);
    Rebel_Post_Message(down ? WM_KEYDOWN : WM_KEYUP, (WPARAM)vk, lp);
    if (down && ch)
      Rebel_Post_Message(WM_CHAR, (WPARAM)ch, lp);
    return 1;
  }
  if (type == AINPUT_EVENT_TYPE_MOTION) {
    int32_t action = AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
    int32_t source = AInputEvent_getSource(event);
    if (Touch_Controls::Handle_Gamepad_Motion(event))
      return 1;
    if (action == AMOTION_EVENT_ACTION_SCROLL) {
      float v = AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_VSCROLL, 0);
      int notches = v > 0 ? 120 : v < 0 ? -120 : 0;
      if (notches) {
        Rebel_Input_Mouse_Wheel(notches);
        Rebel_Post_Message(WM_MOUSEWHEEL, (WPARAM)((notches & 0xFFFF) << 16), XY_LParam(Mouse_X, Mouse_Y));
      }
      return 1;
    }
    // In play the on-screen controls take the touch; in menus the first
    // pointer acts as the mouse.
    if (Touch_Controls::Handle_Touch(event))
      return 1;
    int gx, gy;
    if (!Surface_To_Game(AMotionEvent_getX(event, 0), AMotionEvent_getY(event, 0), gx, gy))
      return 1;
    switch (action) {
    case AMOTION_EVENT_ACTION_DOWN:
      Pointer_To(gx, gy);
      Left_Button(true);
      break;
    case AMOTION_EVENT_ACTION_MOVE:
    case AMOTION_EVENT_ACTION_HOVER_MOVE: Pointer_To(gx, gy); break;
    case AMOTION_EVENT_ACTION_UP:
    case AMOTION_EVENT_ACTION_CANCEL:
      Pointer_To(gx, gy);
      if (Touch_Down)
        Left_Button(false);
      break;
    default: break;
    }
    (void)source;
    return 1;
  }
  return 0;
}

/* ----------------------------------------------------------- lifecycle */

void Set_Paused(bool paused) {
  if (!Engine_Started)
    return;
  if (paused)
    Text_Input(false);
  Touch_Controls::Release_All();
  Rebel_Input_Release_All();
  if (Touch_Down)
    Left_Button(false);
  Rebel_Post_Message(WM_ACTIVATEAPP, paused ? 0 : 1, 0);
  Rebel_Audio_Set_Paused(paused ? 1 : 0);
}

void Handle_Cmd(android_app *app, int32_t cmd) {
  switch (cmd) {
  case APP_CMD_INIT_WINDOW:
    if (app->window)
      Egl_Attach_Window(app->window);
    break;
  case APP_CMD_TERM_WINDOW: Egl_Detach_Window(); break;
  case APP_CMD_WINDOW_RESIZED:
  case APP_CMD_CONFIG_CHANGED:
    if (Surface != EGL_NO_SURFACE) {
      eglQuerySurface(Display, Surface, EGL_WIDTH, &SurfaceW);
      eglQuerySurface(Display, Surface, EGL_HEIGHT, &SurfaceH);
    }
    break;
  case APP_CMD_RESUME:
    Resumed = true;
    Set_Paused(false);
    break;
  case APP_CMD_PAUSE:
    Resumed = false;
    Set_Paused(true);
    break;
  case APP_CMD_LOST_FOCUS:
    if (Engine_Started) {
      Touch_Controls::Release_All();
      Rebel_Input_Release_All();
      Rebel_Post_Message(WM_KEYUP, VK_ESCAPE, Key_LParam(0x01, false, false));
    }
    break;
  case APP_CMD_SAVE_STATE:
    if (Engine_Started)
      Rebel_Registry_Flush();
    break;
  default: break;
  }
}

// Runs every queued Android event; with `block`, waits for the next one.
void Process_Events(bool block) {
  int events;
  android_poll_source *source;
  while (ALooper_pollOnce(block ? -1 : 0, nullptr, &events, (void **)&source) >= 0) {
    if (source)
      source->process(App, source);
    if (App->destroyRequested)
      return;
    block = false;
  }
}

bool Can_Draw() { return Resumed && Surface != EGL_NO_SURFACE; }

bool Quit_Sent = false;

void Request_Quit() {
  if (Quit_Sent)
    return;
  Quit_Sent = true;
  PostQuitMessage(0);
}

/* --------------------------------------------------------------- paths */

std::string Join(const char *a, const char *b) {
  std::string s(a ? a : "");
  if (!s.empty() && s.back() != '/')
    s += '/';
  return s + b;
}

bool Is_Dir(const std::string &p) {
  struct stat st;
  return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

// Data/always.dat in any letter case: the retail install's core archive.
bool Has_Game_Data(const std::string &dir) {
  DIR *d = opendir(dir.c_str());
  if (!d)
    return false;
  // Every spelling of the folder: a case-sensitive file system may hold
  // both "Data" and "DATA".
  std::vector<std::string> data_dirs;
  while (dirent *e = readdir(d))
    if (strcasecmp(e->d_name, "data") == 0)
      data_dirs.push_back(Join(dir.c_str(), e->d_name));
  closedir(d);
  bool found = false;
  for (const std::string &data : data_dirs) {
    if (DIR *dd = opendir(data.c_str())) {
      while (dirent *e = readdir(dd))
        if (strcasecmp(e->d_name, "always.dat") == 0)
          found = true;
      closedir(dd);
    }
  }
  return found;
}

// Resolution handed to the game: the surface size, its height capped so the
// fixed-function pipeline stays within a mobile GPU's fill rate.
void Store_Resolution(int w, int h) {
  const int max_h = 1080;
  if (h > max_h) {
    w = (int)((long long)w * max_h / h);
    h = max_h;
  }
  w &= ~1;
  BackW = w;
  BackH = h;
  RegistryClass reg(APPLICATION_SUB_KEY_NAME_RENDER);
  if (!reg.Is_Valid())
    return;
  reg.Set_String(VALUE_NAME_RENDER_DEVICE_NAME, "OpenGL ES 3 (Rebel D3D9 fixed-function)");
  reg.Set_Int(VALUE_NAME_RENDER_DEVICE_WIDTH, w);
  reg.Set_Int(VALUE_NAME_RENDER_DEVICE_HEIGHT, h);
  reg.Set_Int(VALUE_NAME_RENDER_DEVICE_DEPTH, 32);
  reg.Set_Int(VALUE_NAME_RENDER_DEVICE_WINDOWED, 1);
  reg.Set_Int(VALUE_NAME_RENDER_DEVICE_TEXTURE_DEPTH, 32);
  LOGI("game resolution %dx%d", w, h);
}

// On Windows the WWConfig tool stores the lighting mode, and its auto-detect
// picks multi-texture lightmaps (2) for a card with two texture stages, multi
// pass and enough memory (Tools/WWConfig/PerformanceConfigDialog.cpp). Without
// the value the engine keeps multi-pass (ww3d.cpp), and meshes exported only
// with vertex and multi-texture lighting fall back to their vertex solve: the
// tutorial's water drew black. Seeded once; a later choice is kept.
void Seed_System_Settings() {
  RegistryClass reg(APPLICATION_SUB_KEY_NAME_SYSTEM_SETTINGS);
  if (!reg.Is_Valid())
    return;
  if (reg.Get_Int("HHPort_Prelit_Seeded", 0) == 0) {
    reg.Set_Int("Prelit_Mode", 2);
    reg.Set_Int("HHPort_Prelit_Seeded", 1);
  }
  // Detail as WWConfig picks it for a fast PC with a T&L card
  // (Tools/WWConfig/PerformanceConfigDialog.cpp), with anisotropic texture
  // filtering on top. Written once; the game's own options change it later.
  if (reg.Get_Int("HHPort_Graphics_Seeded", 0) == 0) {
    reg.Set_Int("Texture_Filter_Mode", 2); // anisotropic
    reg.Set_Int("Dynamic_LOD_Budget", 10000);
    reg.Set_Int("Static_LOD_Budget", 10000);
    reg.Set_Int("Shadow_Mode", 3); // projected shadows
    reg.Set_Int("Dynamic_Projectors", 1);
    reg.Set_Int("Static_Projectors", 1);
    reg.Set_Int("Surface_Effect_Detail", 2);
    reg.Set_Int("Particle_Detail", 2);
    reg.Set_Int("HHPort_Graphics_Seeded", 1);
  }
  LOGI("prelit mode %d, texture filter %d, shadows %d, static LOD %d", reg.Get_Int("Prelit_Mode", -1),
       reg.Get_Int("Texture_Filter_Mode", -1), reg.Get_Int("Shadow_Mode", -1), reg.Get_Int("Static_LOD_Budget", -1));
}

} // namespace

/* ------------------------------------------------- engine-facing hooks */

extern "C" void Rebel_Host_Drawable_Size(int *w, int *h) {
  if (SurfaceW > 0 && SurfaceH > 0) {
    *w = SurfaceW;
    *h = SurfaceH;
  }
}

extern "C" void Rebel_Host_Game_Size(int *w, int *h) {
  if (BackW > 0 && BackH > 0) {
    *w = BackW;
    *h = BackH;
  }
}

extern "C" void Rebel_Host_Pump(void) {
  if (!App)
    return;
  Process_Events(false);
  if (App->destroyRequested)
    Request_Quit();
}

// Called by the D3D9 layer once the frame is in the default framebuffer.
extern "C" void Rebel_Host_Overlay(int w, int h) { Touch_Controls::Draw(w, h); }

extern "C" void Rebel_Host_Text_Input(int active) { Text_Input(active != 0); }

// The GLES layer renders the back buffer with this many samples per pixel
// (edge antialiasing) and resolves it before the frame is shown.
extern "C" int Rebel_Host_Msaa_Samples(void) { return 4; }

extern "C" void Rebel_Host_Frame(void) {
  if (!App)
    return;
  if (Surface != EGL_NO_SURFACE && !eglSwapBuffers(Display, Surface)) {
    EGLint err = eglGetError();
    if (err == EGL_CONTEXT_LOST) {
      // Every GL object is gone; the engine cannot rebuild them yet.
      LOGE("EGL context lost; quitting");
      Request_Quit();
    } else if (err == EGL_BAD_SURFACE || err == EGL_BAD_NATIVE_WINDOW) {
      Egl_Detach_Window();
    }
  }
  Rebel_Registry_Flush();
  Rebel_Audio_Update();
  if (Engine_Started)
    Touch_Controls::Frame();
  Process_Events(false);
  // Paused or without a window: wait here, on the engine thread, until the
  // app can draw again. Nothing else touches GL meanwhile.
  while (!App->destroyRequested && !Can_Draw())
    Process_Events(true);
  if (App->destroyRequested)
    Request_Quit();
}

/* ---------------------------------------------------------- entry point */

void android_main(android_app *app) {
  // NativeActivity instances can overlap during launch. App, EGL and the
  // engine are process-wide. Never dispatch a second looper through App.
  static std::atomic_flag running = ATOMIC_FLAG_INIT;
  if (running.test_and_set()) {
    LOGE("Ignoring overlapping NativeActivity");
    ANativeActivity_finish(app->activity);
    while (!app->destroyRequested) {
      android_poll_source *source = nullptr;
      if (ALooper_pollOnce(-1, nullptr, nullptr, (void **)&source) >= 0 && source)
        source->process(app, source);
    }
    return;
  }
  struct StartupGuard {
    ~StartupGuard() { running.clear(); }
  } guard;
  App = app;
  app->onAppCmd = Handle_Cmd;
  app->onInputEvent = Handle_Input;
  Redirect_Stdio();
  LOGI("HHPort CCR native engine starting");
  // The screen stays on and unlocked while the game window is in front, as
  // in any game: a window flag, no wake lock and no permission. Android drops
  // it when the window leaves the screen.
  ANativeActivity_setWindowFlags(app->activity, AWINDOW_FLAG_KEEP_SCREEN_ON, 0);
  Touch_Controls::Init({Controls_Key, Controls_Mouse_Button, Controls_Mouse_Move, Controls_Pointer_By,
                        Controls_Pointer_Button, Controls_Mode_Changed},
                       AConfiguration_getDensity(app->config));

  const char *internal = app->activity->internalDataPath;
  const char *external = app->activity->externalDataPath;
  Touch_Controls::Set_Compatibility(access(Join(internal, "input-compat").c_str(), F_OK) == 0);
  std::string persist = Join(internal, "persist");
  mkdir(persist.c_str(), 0700);
  std::string game = Join(internal, "renegade");
  if (!Has_Game_Data(game) && external && Has_Game_Data(Join(external, "renegade")))
    game = Join(external, "renegade");

  // Wait for the first window before any GL work.
  while (!app->destroyRequested && !Can_Draw())
    Process_Events(true);
  if (app->destroyRequested)
    return;

  if (!Has_Game_Data(game)) {
    LOGE("game data missing: expected Data/always.dat under the app's renegade folder");
    ANativeActivity_finish(app->activity);
    while (!app->destroyRequested)
      Process_Events(true);
    return;
  }
  setenv("REBEL_GAME_DIR", game.c_str(), 1);
  setenv("REBEL_CASE_ROOT", game.c_str(), 1);
  setenv("REBEL_REGISTRY_PATH", Join(persist.c_str(), "registry.txt").c_str(), 1);
  if (chdir(game.c_str()) != 0) {
    LOGE("cannot enter the game folder (errno %d)", errno);
    return;
  }

  Rebel_Set_Screen_Size(SurfaceW, SurfaceH);
  Store_Resolution(SurfaceW, SurfaceH);
  Seed_System_Settings();
  Rebel_Set_Command_Line("Game.exe");
  Engine_Started = true;
  LOGI("starting WinMain");
  int rc = WinMain((HINSTANCE)GetModuleHandleA(nullptr), nullptr, (LPSTR) "", SW_SHOW);
  LOGI("WinMain returned %d", rc);
  Engine_Started = false;
  Rebel_Registry_Flush();

  // The engine keeps process-wide state: leave with the activity.
  ANativeActivity_finish(app->activity);
  while (!app->destroyRequested)
    Process_Events(true);
  Egl_Detach_Window();
  if (Context != EGL_NO_CONTEXT) {
    eglMakeCurrent(Display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroyContext(Display, Context);
  }
  if (Placeholder != EGL_NO_SURFACE)
    eglDestroySurface(Display, Placeholder);
  eglTerminate(Display);
  _exit(rc);
}
