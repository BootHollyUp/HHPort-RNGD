/*
 * HHPort CCR - native Android port of the Command & Conquer Renegade engine
 * (Open Commando, from EA's GPLv3 source release).
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation, either version 3 of the License, or (at your option)
 * any later version. See NOTICE.md and LICENSE.md in upstream/open-commando.
 *
 * The engine runs in native code (libhhccr.so, android_main). This class only
 * does what Android allows from the UI thread alone:
 *  - immersive mode: the status bar and the navigation bar (back, home,
 *    recents) are hidden while the game is in front; a swipe from the edge
 *    shows them for a moment and they hide again (Q3E's HIDE_NAVIGATION_BAR default);
 *  - the game also draws into the display cutout (Q3E's COVER_EDGES default);
 *  - the system keyboard, while a text field of the game has focus (a save
 *    game's description). NativeActivity's own view is not a text editor, so
 *    Android ignores ANativeActivity_showSoftInput; a 1x1 view that never
 *    draws takes the keyboard instead. The keyboard's keys reach the engine as
 *    key events, like a hardware keyboard's (main_android.cpp: Handle_Input).
 * No permissions, no network, no stored data.
 */
package org.hollyhopcore.ccr.engine;

import android.app.NativeActivity;
import android.content.Context;
import android.os.Build;
import android.os.Bundle;
import android.text.Editable;
import android.text.InputType;
import android.view.KeyCharacterMap;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.view.inputmethod.BaseInputConnection;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputMethodManager;

public class HHPortActivity extends NativeActivity {
    private TextTarget textTarget;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        Window window = getWindow();
        // The keyboard covers the lower part of the game; the surface keeps its size.
        window.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_NOTHING);
        textTarget = new TextTarget(this);
        addContentView(textTarget, new ViewGroup.LayoutParams(1, 1));
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            WindowManager.LayoutParams attributes = window.getAttributes();
            attributes.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            window.setAttributes(attributes);
        }
        hideSystemBars();
    }

    @Override
    protected void onResume() {
        super.onResume();
        hideSystemBars();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus)
            hideSystemBars();
    }

    // Called from the engine thread (main_android.cpp: Text_Input).
    public void setKeyboardVisible(final boolean visible) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                InputMethodManager imm = (InputMethodManager) getSystemService(Context.INPUT_METHOD_SERVICE);
                if (imm == null || textTarget == null)
                    return;
                if (visible) {
                    textTarget.requestFocus();
                    imm.restartInput(textTarget);
                    imm.showSoftInput(textTarget, 0);
                } else {
                    imm.hideSoftInputFromWindow(textTarget.getWindowToken(), 0);
                    textTarget.clearFocus();
                    hideSystemBars();
                }
            }
        });
    }

    // Takes the keyboard for the engine. Plain text without suggestions, so
    // each letter is committed at once; the text is turned into key events
    // (US key codes, shift for capitals). Characters without a key on the
    // virtual keyboard map (letters with accents) are dropped for now.
    private static final class TextTarget extends View {
        TextTarget(Context context) {
            super(context);
            setFocusable(true);
            setFocusableInTouchMode(true);
        }

        @Override
        public boolean onCheckIsTextEditor() {
            return true;
        }

        @Override
        public InputConnection onCreateInputConnection(EditorInfo info) {
            info.inputType = InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD
                    | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS;
            info.imeOptions = EditorInfo.IME_ACTION_DONE | EditorInfo.IME_FLAG_NO_EXTRACT_UI
                    | EditorInfo.IME_FLAG_NO_FULLSCREEN;
            return new KeyInput(this);
        }
    }

    private static final class KeyInput extends BaseInputConnection {
        private final KeyCharacterMap keys = KeyCharacterMap.load(KeyCharacterMap.VIRTUAL_KEYBOARD);

        KeyInput(View view) {
            super(view, false);
        }

        private void sendText(CharSequence text) {
            for (int i = 0; i < text.length(); i++) {
                KeyEvent[] events = keys.getEvents(new char[] {text.charAt(i)});
                if (events != null)
                    for (KeyEvent event : events)
                        sendKeyEvent(event);
            }
        }

        private CharSequence takeComposing() {
            Editable content = getEditable();
            if (content == null)
                return "";
            CharSequence text = content.toString();
            removeComposingSpans(content);
            content.clear();
            return text;
        }

        @Override
        public boolean commitText(CharSequence text, int newCursorPosition) {
            takeComposing();
            sendText(text);
            return true;
        }

        @Override
        public boolean finishComposingText() {
            sendText(takeComposing());
            return true;
        }

        @Override
        public boolean deleteSurroundingText(int beforeLength, int afterLength) {
            for (int i = 0; i < beforeLength; i++) {
                sendKeyEvent(new KeyEvent(KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_DEL));
                sendKeyEvent(new KeyEvent(KeyEvent.ACTION_UP, KeyEvent.KEYCODE_DEL));
            }
            return true;
        }
    }

    // setSystemUiVisibility is deprecated, but it is the only way on API 26-29.
    @SuppressWarnings("deprecation")
    private void hideSystemBars() {
        Window window = getWindow();
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            window.setDecorFitsSystemWindows(false);
            WindowInsetsController controller = window.getInsetsController();
            if (controller != null) {
                controller.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                controller.hide(WindowInsets.Type.statusBars() | WindowInsets.Type.navigationBars());
            }
        } else {
            window.getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                    | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                    | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN);
        }
    }
}
