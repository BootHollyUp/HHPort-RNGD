package org.hollyhopcore.ccr.engine;

import android.app.*;
import android.content.*;
import android.content.res.ColorStateList;
import android.graphics.*;
import android.graphics.drawable.*;
import android.net.Uri;
import android.os.Bundle;
import android.text.format.Formatter;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.util.concurrent.*;
import static android.view.ViewGroup.LayoutParams.*;

/** Offline game library. */
public final class LibraryActivity extends Activity {
    private static final int BG=0xff0e1118, SURFACE=0xff1a202d, LIGHT=0xfff3f6ff,
            MUTED=0xffabb7cb, MINT=0xff86f1c5, INK=0xff10241f, OUTLINE=0xff333d50;
    private static final int PICK = 31;
    // Serialize recovery and imports even if Android recreates the activity.
    private static final ExecutorService WORK = Executors.newSingleThreadExecutor();
    private static boolean gameStarted;
    private GameData data;
    private TextView status, info, pad;
    private Button primary, change;
    private ProgressBar bar;
    private boolean ready, busy;

    private int dp(int n) { return Math.round(n * getResources().getDisplayMetrics().density); }
    private LinearLayout group(int axis) {
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(axis);
        l.setGravity(Gravity.CENTER_VERTICAL);
        return l;
    }
    private LinearLayout.LayoutParams weight() {
        return new LinearLayout.LayoutParams(0, WRAP_CONTENT, 1);
    }
    private void add(LinearLayout parent, View v, int gap) {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT);
        p.topMargin = dp(gap);
        parent.addView(v, p);
    }
    private GradientDrawable box(int color, int radius) {
        GradientDrawable bg = new GradientDrawable();
        bg.setColor(color);
        bg.setCornerRadius(dp(radius));
        return bg;
    }
    private TextView text(String value, int size, int color, boolean bold) {
        TextView t = new TextView(this);
        t.setText(value);
        t.setTextSize(size);
        t.setTextColor(color);
        t.setTypeface(Typeface.create(bold ? "sans-serif-medium" : "sans-serif", Typeface.NORMAL));
        t.setLineSpacing(0, 1.08f);
        return t;
    }
    private Button button(String label, boolean main, View.OnClickListener action) {
        Button b = new Button(this);
        b.setAllCaps(false);
        b.setText(label);
        b.setTextSize(15);
        b.setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
        b.setTextColor(main ? INK : LIGHT);
        b.setMinHeight(dp(48));
        b.setPadding(dp(15), dp(10), dp(15), dp(10));
        GradientDrawable fill = box(main ? MINT : SURFACE, 14);
        if (!main) fill.setStroke(dp(1), OUTLINE);
        b.setBackground(new RippleDrawable(ColorStateList.valueOf(0x446eacc8), fill, null));
        b.setOnFocusChangeListener((v, focus) -> fill.setStroke(dp(focus ? 2 : 1),
                focus ? LIGHT : main ? MINT : OUTLINE));
        b.setOnClickListener(action);
        return b;
    }

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (gameStarted) { play(); return; }
        SharedPreferences prefs = getSharedPreferences("library", MODE_PRIVATE);
        GameData.czech = prefs.getBoolean("cs", "cs".equals(java.util.Locale.getDefault().getLanguage()));
        data = new GameData(getFilesDir(), SteamFiles.FILES);
        ScrollView page = new ScrollView(this);
        page.setBackgroundColor(BG);
        page.setFillViewport(true);
        page.setOnApplyWindowInsetsListener((v, i) -> {
            v.setPadding(i.getSystemWindowInsetLeft(), i.getSystemWindowInsetTop(),
                    i.getSystemWindowInsetRight(), i.getSystemWindowInsetBottom());
            return i;
        });
        LinearLayout body = group(LinearLayout.VERTICAL);
        body.setGravity(Gravity.TOP);
        body.setPadding(dp(21), dp(16), dp(21), dp(24));
        page.addView(body, MATCH_PARENT, WRAP_CONTENT);
        LinearLayout header = group(LinearLayout.HORIZONTAL);
        TextView mark = text("H", 20, INK, true);
        mark.setGravity(Gravity.CENTER);
        mark.setBackground(box(MINT, 10));
        header.addView(mark, dp(35), dp(35));
        TextView brand = text("HHPort", 19, LIGHT, true);
        brand.setPadding(dp(10), 0, 0, 0);
        header.addView(brand, weight());
        header.addView(button(GameData.tr("Guide", "Návod"), false, v -> guide()));
        add(body, header, 0);
        TextView title = text(GameData.tr("My games", "Moje hry"), 32, LIGHT, true);
        title.setLetterSpacing(-0.035f);
        add(body, title, 28);
        add(body, text(GameData.tr("Library  ·  Offline", "Knihovna  ·  Offline"), 14, MUTED, false), 3);
        LinearLayout card = group(LinearLayout.VERTICAL);
        GradientDrawable bg = new GradientDrawable(GradientDrawable.Orientation.TL_BR,
                new int[]{0xff27344a, 0xff191f2c});
        bg.setCornerRadius(dp(22));
        bg.setStroke(dp(1), OUTLINE);
        card.setBackground(bg);
        card.setPadding(dp(17), dp(19), dp(17), dp(16));
        LinearLayout top = group(LinearLayout.HORIZONTAL);
        TextView icon = text("R", 24, MINT, true);
        icon.setGravity(Gravity.CENTER);
        icon.setBackground(box(0xff10241f, 17));
        top.addView(icon, dp(64), dp(64));
        LinearLayout labels = group(LinearLayout.VERTICAL);
        labels.setPadding(dp(15), 0, 0, 0);
        add(labels, text("HHPort RNGD", 21, LIGHT, true), 0);
        info = text(GameData.tr("Checking game data…", "Kontroluji data…"), 14, MUTED, false);
        add(labels, info, 3);
        top.addView(labels, weight());
        add(card, top, 0);
        status = text("", 14, MUTED, false);
        add(card, status, 13);
        bar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        bar.setProgressTintList(ColorStateList.valueOf(MINT));
        bar.setVisibility(View.GONE);
        add(card, bar, 8);
        primary = button(GameData.tr("Choose game folder", "Vybrat složku hry"), true, v -> { if (ready) play(); else pick(); });
        add(card, primary, 17);
        add(body, card, 20);
        change = button(GameData.tr("＋   Import again", "＋   Znovu importovat data"), false, v -> pick());
        change.setVisibility(View.GONE);
        add(body, change, 14);
        LinearLayout controls = group(LinearLayout.HORIZONTAL);
        controls.addView(text(GameData.tr("Controls", "Ovládání"), 18, LIGHT, true), weight());
        pad = text("", 13, MINT, false);
        controls.addView(pad);
        add(body, controls, 30);
        add(body, text(GameData.tr("Move with the left stick and drag on the right to look around. Tap menu items directly.\n\nWe recommend a gamepad. Our team tested GXTrust successfully. The game ran on a Samsung Galaxy S26 with Android 17.", "Levou páčkou se pohybuj, tažením vpravo se rozhlížej. V menu klepni přímo na položku.\n\nDoporučujeme gamepad. Náš tým úspěšně vyzkoušel GXTrust. Hra fungovala na Samsungu Galaxy S26 s Androidem 17."), 14, MUTED, false), 7);
        File compat = new File(getFilesDir(), "input-compat");
        Switch fallback = new Switch(this);
        fallback.setText(GameData.tr("Compatibility controls", "Náhradní ovládání"));
        fallback.setTextColor(LIGHT);
        fallback.setTextSize(16);
        fallback.setMinHeight(dp(48));
        fallback.setChecked(compat.exists());
        fallback.setOnClickListener(v -> {
            try {
                if (fallback.isChecked()) compat.createNewFile();
                else if (compat.exists() && !compat.delete()) throw new IOException();
            } catch (IOException e) {
                fallback.setChecked(compat.exists());
                Toast.makeText(this, GameData.tr("Could not save setting", "Nastavení se nepodařilo uložit"), Toast.LENGTH_SHORT).show();
            }
        });
        add(body, fallback, 12);
        add(body, text(GameData.tr("If controls stop working in a mission, turn this on before pressing Play. Hold the left stick forward. Three green dots indicate gameplay, stick movement and movement received by the engine.",
                "Když v misi nefunguje ovládání, zapni tuto volbu před spuštěním hry. Drž levou páčku dopředu. Tři zelené tečky zleva ukazují herní režim, pohyb páčky a přijetí pohybu enginem."), 14, MUTED, false), 3);
        add(body, button(GameData.tr("About & credits", "O aplikaci a poděkování"), false, v -> about()), 18);
        add(body, button(GameData.tr("Čeština", "English"), false, v -> {
            if (busy) return;
            prefs.edit().putBoolean("cs", !GameData.czech).apply();
            recreate();
        }), 8);
        setContentView(page);
        check(null);
    }

    @Override protected void onResume() {
        super.onResume();
        if (pad == null) return;
        pad.setText(GameData.tr("Touch", "Dotyk"));
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice device = InputDevice.getDevice(id);
            if (device != null && !device.isVirtual() && device.supportsSource(InputDevice.SOURCE_GAMEPAD))
                pad.setText(GameData.tr("Gamepad connected", "Gamepad připojen"));
        }
    }

    private void about() {
        boolean beta = "io.github.boothollyup.hhport.rngd".equals(getPackageName());
        String version = getPackageName().endsWith(".inputtest") ? "0.1.0-beta.3-test"
                : beta ? "0.1.0-beta.3" : "0.1.0-beta.3-local";
        TextView content = text(version + "\n\n" + GameData.tr("Help test the campaign. Report the mission, steps, device model, Android and app versions. Keep personal details and game data private.\n\nCredits & acknowledgements\n\nThank you to netanelgilad and the Open Commando contributors for bringing the engine to the browser and making it easier to adapt to other platforms.\nhttps://github.com/netanelgilad/open-commando\n\nThank you to winterheart and the Rebel contributors for modernizing the original code and build system that Open Commando builds on.\nhttps://github.com/winterheart/CnC_Rebel\n\nThank you to Westwood Studios for creating the game, to Electronic Arts for releasing the source code, and to everyone testing HHPort RNGD and reporting bugs.",
                "Pomoz otestovat kampaň. Při hlášení chyby uveď misi, postup, model, verzi Androidu a aplikace. Nesdílej osobní údaje ani herní data.\n\nPoděkování\n\nDěkujeme netanelgiladovi a přispěvatelům Open Commando za port enginu do prohlížeče, který usnadnil přenos na další platformy.\nhttps://github.com/netanelgilad/open-commando\n\nDěkujeme winterheartovi a přispěvatelům projektu Rebel za modernizaci původního kódu a sestavovacího systému, na kterém staví Open Commando.\nhttps://github.com/winterheart/CnC_Rebel\n\nDěkujeme Westwood Studios za hru, Electronic Arts za zveřejnění zdrojového kódu a všem testerům za hlášení chyb.\n\nPrávní upozornění\n\nHHPort RNGD je nezávislý, neoficiální komunitní port herního enginu pro Android kompatibilní se hrou Command & Conquer: Renegade.\n\nProjekt není nijak spojen se společností Electronic Arts Inc. ani s jejími přidruženými společnostmi. Žádná z těchto společností jej neschválila, nesponzoruje ani nepodporuje.\n\nVeškeré ochranné známky a autorská práva náleží příslušným vlastníkům.\n\nSoučástí projektu nejsou žádná původní herní data ani je nešíříme. Uživatelé musí dodat vlastní legálně získanou kopii původní hry.\n\nProjekt vychází z upraveného otevřeného zdrojového kódu enginu vydaného pod licencí GNU GPL v3 včetně příslušných dodatečných podmínek společnosti Electronic Arts.")
                + "\n\nLegal Disclaimer\n\nHHPort RNGD is an independent, unofficial, community-developed Android engine port compatible with Command & Conquer: Renegade.\n\nThis project is not affiliated with, endorsed by, sponsored by, or associated with Electronic Arts Inc. or its affiliates.\n\nAll trademarks and copyrights belong to their respective owners.\n\nNo original game assets are included or distributed. Users must provide their own legally acquired copy of the original game.\n\nThis project is based on modified open-source engine code released under the GNU GPL v3, including the applicable additional terms provided by Electronic Arts.", 15, LIGHT, false);
        content.setPadding(dp(20), dp(12), dp(20), dp(16));
        content.setBackgroundColor(BG);
        android.text.util.Linkify.addLinks(content, android.text.util.Linkify.WEB_URLS);
        content.setLinkTextColor(MINT);
        ScrollView scroll = new ScrollView(this);
        scroll.addView(content);
        AlertDialog.Builder dialog = new AlertDialog.Builder(this).setTitle("HHPort RNGD")
                .setView(scroll).setPositiveButton(GameData.tr("Close", "Zavřít"), null);
        if (beta) {
            dialog.setNeutralButton(GameData.tr("Report a bug", "Nahlásit chybu"), (d, which) -> {
                Uri page = Uri.parse("https://github.com/BootHollyUp/HHPort-RNGD/issues/new/choose");
                try {
                    startActivity(new Intent(Intent.ACTION_VIEW, page));
                } catch (ActivityNotFoundException e) {
                    Toast.makeText(this, page.toString(), Toast.LENGTH_LONG).show();
                }
            });
        }
        dialog.show();
    }

    private void guide() {
        new AlertDialog.Builder(this).setTitle(GameData.tr("Steam setup", "Import ze Steamu"))
            .setMessage(GameData.tr("1. Copy your Steam 1.037 game folder to your phone. Keep 54251___.TTF and ARI_____.TTF next to the Data folder. Movies are optional.\n\n2. Tap Choose game folder. Select the folder above Data and grant access.\n\n3. Wait for verification, tap Play and choose Single Player → Campaign. Importing again keeps your saves.", "1. Přenes do telefonu složku Renegade se soubory 54251___.TTF a ARI_____.TTF a podsložkou Data. Videa z Movies můžeš vynechat.\n\n2. Zvol Vybrat složku hry a potvrď složku nad Data.\n\n3. Po ověření dat stiskni Hrát a vyber Single Player → Campaign. Při dalším importu zůstanou uložené pozice v telefonu."))
            .setPositiveButton(GameData.tr("Close", "Zavřít"), null).show();
    }

    private void play() {
        gameStarted = true;
        startActivity(new Intent(this, HHPortActivity.class));
        finish();
    }
    private void pick() {
        if (busy) return;
        try {
            startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE)
                    .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION), PICK);
        } catch (ActivityNotFoundException ex) {
            status.setText(GameData.tr("This device has no system folder picker.", "V telefonu chybí systémový výběr složky."));
        }
    }
    @Override protected void onActivityResult(int request, int result, Intent intent) {
        super.onActivityResult(request, result, intent);
        if (request == PICK && result == RESULT_OK && intent != null && intent.getData() != null)
            check(intent.getData());
    }

    private int generation;
    private void check(Uri tree) {
        final int run = ++generation;
        busy = true;
        primary.setEnabled(false);
        change.setEnabled(false);
        if (tree != null) {
            bar.setProgress(0);
            bar.setVisibility(View.VISIBLE);
            status.setText(GameData.tr("Checking files…", "Kontroluji soubory…"));
        }
        WORK.execute(() -> {
            String error = null;
            boolean usable = false, full = false;
            try {
                data.recover();
                if (tree != null) {
                    try {
                        data.install(new GameTree(getContentResolver(), tree), percent ->
                            runOnUiThread(() -> {
                                if (run != generation || isDestroyed()) return;
                                bar.setProgress(percent);
                                status.setText(GameData.tr("Importing and checking files  ·  ", "Importuji a ověřuji data  ·  ") + percent + " %");
                            }));
                    } catch (IOException e) {
                        error = e.getClass() == IOException.class ? e.getMessage() : GameData.tr("Could not read or save a file.", "Soubor se nepodařilo přečíst nebo uložit.");
                    } catch (RuntimeException e) {
                        error = GameData.tr("Cannot read the folder. Select it again.", "Složku nelze přečíst. Vyber ji znovu.");
                    }
                    data.recover();
                }
                full = data.complete();
                usable = data.playable();
            } catch (IOException | RuntimeException e) {
                error = GameData.tr("Recovery failed. Check free space and reopen the app.", "Obnova dat selhala. Zkontroluj volné místo a znovu otevři aplikaci.");
            }
            final boolean complete = full, playable = usable;
            final String message = error;
            runOnUiThread(() -> {
                if (run != generation || isDestroyed() || isFinishing()) return;
                busy = false;
                ready = playable;
                bar.setVisibility(View.GONE);
                info.setText("Steam 1.037  ·  " + Formatter.formatFileSize(this, data.total));
                status.setTextColor(message != null ? 0xffffcf9b : complete ? MINT : MUTED);
                status.setText(message != null ? message : complete ? GameData.tr("Ready to play", "Připraveno ke hraní") :
                        ready ? GameData.tr("Some missions are missing. You can play installed missions.", "Část misí chybí. Můžeš hrát nainstalované mise.") :
                        GameData.tr("Choose your own game folder containing Data and both TTF fonts.", "Vyber složku vlastní kopie hry s podsložkou Data a oběma fonty TTF."));
                primary.setText(ready ? GameData.tr("▶   Play", "▶   Hrát") : GameData.tr("Choose game folder", "Vybrat složku hry"));
                primary.setEnabled(true);
                change.setEnabled(true);
                change.setVisibility(ready ? View.VISIBLE : View.GONE);
            });
        });
    }
}
