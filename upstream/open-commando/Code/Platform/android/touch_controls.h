/*
** HHPort CCR: on-screen touch controls and gamepad input for play.
**
** The behaviour follows the Q3E Android frontend (idTech4A++, com.n0n3m4.q3e, GPL): its landscape button layout
** (Q3EButtonLayoutManager.MakeLandscape), a joystick for movement, dragging
** elsewhere to look, and its gamepad scheme (Q3EControllerControl: left
** stick moves, right stick turns continuously, triggers fire). The drawing
** is this file's own: plain shapes, no images from Q3E.
**
** Everything runs on the engine thread (the one android_main runs on): input
** events, the per-frame update and the drawing.
*/
#pragma once

#include <android/input.h>

namespace Touch_Controls {

// What the controls do in the game, supplied by the host (main_android.cpp).
struct Host {
  void (*key)(int scan_code, int vk, bool down);  // DirectInput key + window message
  void (*mouse_button)(int button, bool down);    // 0 left, 1 right
  void (*mouse_move)(int dx, int dy);             // relative: turns the view in play
  void (*pointer_by)(float dx, float dy);         // menu cursor, in surface pixels
  void (*pointer_button)(bool down);              // menu click at the cursor
  void (*mode_changed)(bool play);                // play <-> menus: host drops its own touch state
};

void Init(const Host &host, int density_dpi);

// Play: in a level, no dialog up. Menus otherwise (touch is the mouse there).
bool In_Play();

// Held D-pad direction in play: +1 in, -1 out, 0 neutral.
int Pad_Zoom();

// Direct mobile controls for missing profiles or optional compatibility mode.
void Set_Compatibility(bool enabled);
void Missing_Profile(bool missing);
void Apply_Mobile_Input(float *values, float sensitivity, bool invert);
void Input_Status(bool movement);

// Touch in play. True when the event was used.
bool Handle_Touch(const AInputEvent *event);

// Gamepad buttons and sticks, in play and in menus. True when used.
bool Handle_Gamepad_Key(const AInputEvent *event);
bool Handle_Gamepad_Motion(const AInputEvent *event);

// Once per frame, before the frame's input events: play/menu state, held
// gamepad sticks (continuous turning, menu cursor).
void Frame();

// Draws the controls over the finished frame in the default framebuffer.
// Restores the GL state it changes (the D3D9 layer caches state).
void Draw(int surface_w, int surface_h);

// Releases every key and button the controls hold (pause, focus loss).
void Release_All();

} // namespace Touch_Controls
