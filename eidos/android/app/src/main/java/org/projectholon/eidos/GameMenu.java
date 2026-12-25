package org.projectholon.eidos;

import android.app.Activity;
import android.app.Dialog;
import android.content.SharedPreferences;
import android.content.pm.PackageInfo;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.ColorDrawable;
import android.graphics.drawable.GradientDrawable;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.FileReader;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.HashMap;
import java.util.Locale;
import java.util.Map;

import org.libsdl.app.SDLActivity;

/*
 * The game's menu, as Galar X6 Native has it (its GameMenu.java): one panel
 * that slides in from the right over the dimmed game, tabs down its left
 * side, each setting a card with its choices as chips and what the chosen one
 * does under them, and a status line at the bottom in place of pop-ups.
 *
 * It opens from the game's menu button (engine/boot_bw2/main.c asks through
 * the EIDOS_OPEN_MENU hint, host/sdl.c sends the message,
 * EidosActivity.onUnhandledMessage). The choices go to the game as keys
 * F1..F12 (main.c bw2_menu_key) and are kept in the "eidos" preferences,
 * which EidosActivity hands to the next start. What only the game knows (how
 * many HD pictures are in use, its folders) it writes to w2-debug/estado.txt.
 */
final class GameMenu {
    private GameMenu() { }

    static final int BRAND = 0xFF4FD1FF, ON_BRAND = 0xFF0B0D11;
    private static final int BG = 0xF60B0D11, CARD = 0xFF14171D, CARD_LINE = 0xFF262B35, TEXT = 0xFFF1F3F6,
        SUB = 0xFF9AA3B2, CHIP = 0xFF1C2028, RAIL_ON = 0xFF1C2230;

    private static final String[][] TABS = {
        { "inicio", "Início" }, { "tela", "Tela" }, { "texturas", "Texturas" }, { "saves", "Saves" },
        { "depuracao", "Depuração" }, { "sobre", "Sobre" },
    };

    private static Dialog dlg;
    private static Activity act;
    private static LinearLayout rail, body;
    private static ScrollView scroll;
    private static TextView status;
    private static String page = "inicio";
    private static Map<String, String> state = new HashMap<>();
    private static final Handler UI = new Handler(Looper.getMainLooper());

    // ---------- the game ----------

    /* a choice to the game: a key press it reads as a command */
    static void send(int keycode) {
        try {
            SDLActivity.onNativeKeyDown(keycode);
            SDLActivity.onNativeKeyUp(keycode);
        } catch (UnsatisfiedLinkError e) {
            /* (the game is not running) */
        }
    }

    static SharedPreferences prefs(Activity a) {
        return a.getSharedPreferences("eidos", Activity.MODE_PRIVATE);
    }

    /* the player's folder: Documents/eidos, or the app's own (host/main.c) */
    static File userDir(Activity a) {
        File pub = new File(android.os.Environment.getExternalStoragePublicDirectory(
            android.os.Environment.DIRECTORY_DOCUMENTS), "eidos");
        File own = a.getFilesDir();
        File ps = new File(pub, "w2-debug/estado.txt"), os = new File(own, "w2-debug/estado.txt");

        if (ps.isFile() && (!os.isFile() || ps.lastModified() >= os.lastModified())) {
            return pub;
        }
        if (os.isFile()) {
            return own;
        }
        return EidosActivity.haveFileAccessStatic(a) && pub.isDirectory() ? pub : own;
    }

    static File debugDir(Activity a) {
        return new File(userDir(a), "w2-debug");
    }

    private static Map<String, String> readState(Activity a) {
        Map<String, String> m = new HashMap<>();
        File f = new File(debugDir(a), "estado.txt");

        try (BufferedReader r = new BufferedReader(new FileReader(f))) {
            String l;

            while ((l = r.readLine()) != null) {
                int k = l.indexOf('=');

                if (k > 0) {
                    m.put(l.substring(0, k), l.substring(k + 1));
                }
            }
        } catch (IOException e) {
            /* (no state yet) */
        }
        return m;
    }

    // ---------- look ----------

    private static int dp(Activity a, float v) {
        return Math.round(v * a.getResources().getDisplayMetrics().density);
    }

    private static GradientDrawable round(int color, float r, int stroke, int strokeColor) {
        GradientDrawable g = new GradientDrawable();

        g.setColor(color);
        g.setCornerRadius(r);
        if (stroke > 0) {
            g.setStroke(stroke, strokeColor);
        }
        return g;
    }

    private static TextView text(Activity a, String s, float sp, int color, boolean bold) {
        TextView t = new TextView(a);

        t.setText(s);
        t.setTextSize(sp);
        t.setTextColor(color);
        if (bold) {
            t.setTypeface(Typeface.DEFAULT_BOLD);
        }
        return t;
    }

    /* the app's mark: a rounded graphite square with "W2", the W in the accent */
    private static TextView mark(Activity a, float sizeDp) {
        TextView m = new TextView(a);
        android.text.SpannableString ss = new android.text.SpannableString("W2");

        ss.setSpan(new android.text.style.ForegroundColorSpan(BRAND), 0, 1, 0);
        ss.setSpan(new android.text.style.ForegroundColorSpan(TEXT), 1, 2, 0);
        m.setText(ss);
        m.setTypeface(Typeface.create("sans-serif-black", Typeface.BOLD));
        m.setTextSize(android.util.TypedValue.COMPLEX_UNIT_PX, dp(a, sizeDp) * 0.42f);
        m.setGravity(Gravity.CENTER);
        m.setBackground(round(CARD, dp(a, sizeDp) * 0.28f, Math.max(1, dp(a, 1)), 0xFF2A303B));
        m.setIncludeFontPadding(false);
        return m;
    }

    // ---------- the panel ----------

    static void show(final Activity a) {
        a.runOnUiThread(() -> open(a));
    }

    private static void open(Activity a) {
        if (dlg != null && dlg.isShowing()) {
            return;
        }
        act = a;
        state = readState(a);
        Dialog d = new Dialog(a);
        d.requestWindowFeature(Window.FEATURE_NO_TITLE);
        int sw = a.getResources().getDisplayMetrics().widthPixels, sh = a.getResources().getDisplayMetrics().heightPixels;
        LinearLayout panel = new LinearLayout(a);
        panel.setOrientation(LinearLayout.VERTICAL);
        GradientDrawable pbg = new GradientDrawable();
        pbg.setColor(BG);
        pbg.setCornerRadii(new float[] { dp(a, 22), dp(a, 22), 0, 0, 0, 0, dp(a, 22), dp(a, 22) });
        panel.setBackground(pbg);
        /* header: the mark, the game, a close button */
        LinearLayout head = new LinearLayout(a);
        head.setGravity(Gravity.CENTER_VERTICAL);
        head.setPadding(dp(a, 20), dp(a, 14), dp(a, 12), dp(a, 8));
        head.addView(mark(a, 30), new LinearLayout.LayoutParams(dp(a, 30), dp(a, 30)));
        LinearLayout names = new LinearLayout(a);
        names.setOrientation(LinearLayout.VERTICAL);
        names.setPadding(dp(a, 10), 0, 0, 0);
        names.addView(text(a, "eidos White 2", 17, TEXT, true));
        names.addView(text(a, "Pokémon White 2 · menu do jogo", 12, SUB, false));
        head.addView(names, new LinearLayout.LayoutParams(0, -2, 1));
        TextView close = text(a, "✕", 20, SUB, false);
        close.setPadding(dp(a, 14), dp(a, 6), dp(a, 14), dp(a, 6));
        close.setOnClickListener(v -> d.dismiss());
        head.addView(close);
        panel.addView(head);
        LinearLayout mid = new LinearLayout(a);
        mid.setOrientation(LinearLayout.HORIZONTAL);
        rail = new LinearLayout(a);
        rail.setOrientation(LinearLayout.VERTICAL);
        rail.setPadding(dp(a, 10), dp(a, 4), dp(a, 6), dp(a, 10));
        ScrollView rs = new ScrollView(a);
        rs.addView(rail);
        mid.addView(rs, new LinearLayout.LayoutParams(dp(a, 140), -1));
        scroll = new ScrollView(a);
        body = new LinearLayout(a);
        body.setOrientation(LinearLayout.VERTICAL);
        body.setPadding(dp(a, 8), dp(a, 4), dp(a, 18), dp(a, 18));
        scroll.addView(body);
        mid.addView(scroll, new LinearLayout.LayoutParams(0, -1, 1));
        panel.addView(mid, new LinearLayout.LayoutParams(-1, 0, 1));
        status = text(a, "", 13, SUB, false);
        status.setPadding(dp(a, 20), dp(a, 6), dp(a, 20), dp(a, 12));
        status.setVisibility(View.GONE);
        panel.addView(status);
        d.setContentView(panel);
        Window w = d.getWindow();
        w.setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
        w.setLayout(Math.min(sw, Math.max(dp(a, 520), (int) (sw * 0.58f))), sh);
        w.setGravity(Gravity.END | Gravity.FILL_VERTICAL);
        w.addFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
        w.setDimAmount(0.45f);
        w.setWindowAnimations(android.R.style.Animation_InputMethod);
        hideBars(w);
        d.setOnDismissListener(x -> dlg = null);
        dlg = d;
        d.show();
        hideBars(w);
        go(page);
    }

    @SuppressWarnings("deprecation")
    private static void hideBars(Window w) {
        w.getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
            | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
            | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
    }

    static void say(String s) {
        UI.post(() -> {
            if (status == null) {
                return;
            }
            status.setText(s);
            status.setVisibility(s.isEmpty() ? View.GONE : View.VISIBLE);
        });
    }

    private static void go(String p) {
        page = p;
        Activity a = act;
        if (a == null || body == null) {
            return;
        }
        rail.removeAllViews();
        for (String[] tb : TABS) {
            boolean on = tb[0].equals(p);
            TextView r = text(a, tb[1], 15, on ? TEXT : SUB, on);
            r.setPadding(dp(a, 14), dp(a, 11), dp(a, 10), dp(a, 11));
            r.setBackground(on ? round(RAIL_ON, dp(a, 12), 0, 0) : null);
            r.setOnClickListener(v -> { say(""); go(tb[0]); });
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2);
            lp.bottomMargin = dp(a, 4);
            rail.addView(r, lp);
        }
        body.removeAllViews();
        switch (p) {
        case "tela": tela(a); break;
        case "texturas": texturas(a); break;
        case "saves": saves(a); break;
        case "depuracao": depuracao(a); break;
        case "sobre": sobre(a); break;
        default: inicio(a);
        }
    }

    private static void redraw() {
        int y = scroll.getScrollY();
        go(page);
        scroll.post(() -> scroll.scrollTo(0, y));
    }

    // ---------- building blocks ----------

    private static void heading(Activity a, String s) {
        TextView h = text(a, s, 13, SUB, true);
        h.setAllCaps(true);
        h.setLetterSpacing(0.08f);
        h.setPadding(dp(a, 6), dp(a, 14), 0, dp(a, 6));
        body.addView(h);
    }

    private static LinearLayout card(Activity a) {
        LinearLayout c = new LinearLayout(a);
        c.setOrientation(LinearLayout.VERTICAL);
        c.setBackground(round(CARD, dp(a, 16), 1, CARD_LINE));
        c.setPadding(dp(a, 16), dp(a, 12), dp(a, 16), dp(a, 14));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2);
        lp.bottomMargin = dp(a, 10);
        body.addView(c, lp);
        return c;
    }

    private static LinearLayout titleRow(Activity a, LinearLayout c, String title, String tag) {
        LinearLayout r = new LinearLayout(a);
        r.setGravity(Gravity.CENTER_VERTICAL);
        r.addView(text(a, title, 16, TEXT, true), new LinearLayout.LayoutParams(0, -2, 1));
        if (tag != null && !tag.isEmpty()) {
            TextView tg = text(a, tag, 11, BRAND, true);
            tg.setBackground(round(0, dp(a, 10), dp(a, 1), BRAND));
            tg.setPadding(dp(a, 8), dp(a, 2), dp(a, 8), dp(a, 2));
            r.addView(tg);
        }
        c.addView(r);
        return r;
    }

    /* a choice: { value, chip label, what it does }; the chosen one's line under the chips */
    interface Pick { void on(String value); }

    private static void choice(Activity a, String title, String tag, String cur, String[][] opts, Pick pick) {
        LinearLayout c = card(a);
        titleRow(a, c, title, tag);
        HorizontalScrollView hs = new HorizontalScrollView(a);
        hs.setHorizontalScrollBarEnabled(false);
        LinearLayout chips = new LinearLayout(a);
        chips.setPadding(0, dp(a, 10), 0, dp(a, 6));
        hs.addView(chips);
        c.addView(hs);
        TextView desc = text(a, "", 13, SUB, false);
        c.addView(desc);
        for (String[] o : opts) {
            boolean on = o[0].equals(cur);
            TextView ch = text(a, o[1], 14, on ? ON_BRAND : TEXT, on);
            ch.setPadding(dp(a, 16), dp(a, 8), dp(a, 16), dp(a, 8));
            ch.setBackground(on ? round(BRAND, dp(a, 18), 0, 0) : round(CHIP, dp(a, 18), 1, CARD_LINE));
            ch.setOnClickListener(v -> { if (!o[0].equals(cur)) { pick.on(o[0]); } redraw(); });
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-2, -2);
            lp.rightMargin = dp(a, 8);
            chips.addView(ch, lp);
            if (on) {
                desc.setText(o.length > 2 ? o[2] : "");
            }
        }
        if (desc.getText().length() == 0) {
            desc.setVisibility(View.GONE);
        }
    }

    private static void action(Activity a, String title, String sub, Runnable r) {
        LinearLayout c = card(a);
        LinearLayout row = titleRow(a, c, title, null);
        row.addView(text(a, "›", 22, SUB, false));
        if (sub != null && !sub.isEmpty()) {
            TextView s = text(a, sub, 13, SUB, false);
            s.setPadding(0, dp(a, 4), 0, 0);
            c.addView(s);
        }
        c.setOnClickListener(v -> r.run());
    }

    private static void info(Activity a, String title, String lines) {
        LinearLayout c = card(a);
        titleRow(a, c, title, null);
        TextView s = text(a, lines, 13, SUB, false);
        s.setPadding(0, dp(a, 4), 0, 0);
        s.setTextIsSelectable(true);
        c.addView(s);
    }

    private static void note(Activity a, String s) {
        TextView n = text(a, s, 13, SUB, false);
        n.setPadding(dp(a, 6), dp(a, 2), dp(a, 6), dp(a, 10));
        body.addView(n);
    }

    private static String st(String key, String def) {
        String v = state.get(key);
        return v == null || v.isEmpty() ? def : v;
    }

    // ---------- the pages ----------

    private static void inicio(Activity a) {
        heading(a, "Jogo");
        action(a, "Continuar jogando", "Fecha o menu e volta para o jogo.", () -> { if (dlg != null) dlg.dismiss(); });
        action(a, "Salvar log e tela", "Grava no log o estado do jogo e uma foto da tela, para mostrar um problema.", () -> {
            send(KeyEvent.KEYCODE_F1);
            say("Log e tela salvos em " + debugDir(a).getAbsolutePath());
        });
        action(a, "Gerar relatório de erro", "Junta logs, fotos da tela, o aparelho e os últimos travamentos num ZIP em Download, pronto para enviar.",
               () -> DebugReport.make(a));
        heading(a, "Agora");
        String telas = prefs(a).getString("layout", "stack");
        info(a, "Estado", "Telas: " + telasName(telas)
             + "\nTexturas HD: " + (prefs(a).getBoolean("hd", true) ? "ligadas (" + st("hd_em_uso", "0") + " em uso)" : "desligadas")
             + "\nExportar texturas: " + (prefs(a).getBoolean("exportar", false) ? "ligado" : "desligado")
             + "\nQuadro do jogo: " + st("frame", "?"));
    }

    private static String telasName(String id) {
        return id.equals("one") ? "Tela única" : id.equals("side") ? "Lado a lado" : "Empilhadas";
    }

    private static void tela(Activity a) {
        SharedPreferences p = prefs(a);
        heading(a, "Telas");
        choice(a, "Como as duas telas aparecem", null, p.getString("layout", "stack"), new String[][] {
            { "one", "Tela única", "Uma tela larga como o eidos: o mundo em 3D na tela inteira e os painéis por cima." },
            { "stack", "Empilhadas", "As duas telas do DS uma sobre a outra, com o controle dos lados." },
            { "side", "Lado a lado", "As duas telas do DS lado a lado." },
        }, v -> {
            p.edit().putString("layout", v).apply();
            send(v.equals("one") ? KeyEvent.KEYCODE_F4 : v.equals("stack") ? KeyEvent.KEYCODE_F5 : KeyEvent.KEYCODE_F6);
            say("Telas: " + telasName(v));
        });
        heading(a, "Controles");
        choice(a, "Controle na tela única", null, p.getBoolean("pads", false) ? "1" : "0", new String[][] {
            { "0", "Botões soltos", "Direcional que aparece onde o dedo toca, A e B à direita, os outros botões numa barra." },
            { "1", "Controle completo", "O controle inteiro do DS nos lados da tela." },
        }, v -> {
            boolean was = p.getBoolean("pads", false), now = v.equals("1");
            p.edit().putBoolean("pads", now).apply();
            if (was != now) {
                send(KeyEvent.KEYCODE_F11);
            }
        });
        note(a, "O botão ☰ abre este menu em qualquer modo de tela.");
    }

    private static void texturas(Activity a) {
        SharedPreferences p = prefs(a);
        heading(a, "Texturas HD");
        choice(a, "Texturas HD", st("hd_em_uso", "0") + " em uso", p.getBoolean("hd", true) ? "1" : "0", new String[][] {
            { "1", "Ligadas", "Usa as imagens que você colocou na pasta de texturas. Ligue e desligue para o jogo procurar imagens novas." },
            { "0", "Desligadas", "O jogo usa só as texturas originais." },
        }, v -> {
            p.edit().putBoolean("hd", v.equals("1")).apply();
            send(v.equals("1") ? KeyEvent.KEYCODE_F9 : KeyEvent.KEYCODE_F10);
        });
        action(a, "Procurar imagens novas", "Depois de colocar arquivos na pasta, recarrega sem reiniciar o jogo.", () -> {
            send(KeyEvent.KEYCODE_F10);
            send(KeyEvent.KEYCODE_F9);
            p.edit().putBoolean("hd", true).apply();
            say("Texturas HD recarregadas.");
        });
        choice(a, "Exportar texturas", st("exportadas", "0") + " exportadas", p.getBoolean("exportar", false) ? "1" : "0", new String[][] {
            { "0", "Não", "Nada é gravado." },
            { "1", "Sim", "Grava cada textura nova e as figuras montadas (_montado.png e .txt) na pasta de exportação, para você redesenhar." },
        }, v -> {
            p.edit().putBoolean("exportar", v.equals("1")).apply();
            send(v.equals("1") ? KeyEvent.KEYCODE_F7 : KeyEvent.KEYCODE_F8);
        });
        heading(a, "Pastas");
        info(a, "Onde ficam", "Imagens HD (coloque aqui):\n" + st("pasta_hd", new File(userDir(a), "textures/bw2-IRDO").getAbsolutePath())
             + "\n\nExportadas:\n" + st("pasta_export", new File(userDir(a), "textures/bw2-IRDO-export").getAbsolutePath()));
        note(a, "Um Pokémon inteiro: pegue o _montado.png exportado, faça a versão HD e salve como _inteiro.png com o mesmo nome na pasta de imagens HD.");
    }

    private static void saves(Activity a) {
        heading(a, "Save");
        action(a, "Gravar o save no arquivo agora", "O que o jogo já salvou vai para o arquivo neste instante.", () -> {
            send(KeyEvent.KEYCODE_F12);
            say("Save gravado no arquivo.");
        });
        action(a, "Fazer cópia de segurança", "Copia o save para a pasta backups, com data e hora.", () -> backup(a));
        info(a, "Pasta do save", st("save", new File(userDir(a), "profiles").getAbsolutePath()));
        note(a, "O jogo grava o save no arquivo sozinho quando você salva no jogo e quando o app vai para segundo plano.");
    }

    private static void backup(Activity a) {
        send(KeyEvent.KEYCODE_F12);
        UI.postDelayed(() -> new Thread(() -> {
            String dir = st("save", "");
            File src = dir.isEmpty() ? null : new File(dir);
            if (src == null || !src.isDirectory()) {
                say("Ainda não há save para copiar.");
                return;
            }
            String stamp = new SimpleDateFormat("yyyy-MM-dd_HH-mm-ss", Locale.ROOT).format(new Date());
            File dst = new File(userDir(a), "backups/" + stamp);
            int n = 0;
            File[] all = src.listFiles();
            if (all != null && dst.mkdirs()) {
                for (File f : all) {
                    if (f.isFile() && f.getName().endsWith(".sav")) {
                        try {
                            copy(f, new File(dst, f.getName()));
                            n++;
                        } catch (IOException e) {
                            say("Não deu para copiar " + f.getName() + ": " + e.getMessage());
                            return;
                        }
                    }
                }
            }
            say(n > 0 ? "Cópia feita em " + dst.getAbsolutePath() : "Ainda não há save para copiar.");
        }).start(), 400);
    }

    static void copy(File from, File to) throws IOException {
        try (InputStream in = new FileInputStream(from); OutputStream out = new FileOutputStream(to)) {
            byte[] b = new byte[65536];
            int n;
            while ((n = in.read(b)) > 0) {
                out.write(b, 0, n);
            }
        }
    }

    private static void depuracao(Activity a) {
        SharedPreferences p = prefs(a);
        heading(a, "Relatório");
        action(a, "Gerar relatório de erro", "Um ZIP em Download/eidos com tudo o que ajuda a achar um problema: logs desta e da última sessão, fotos da tela, o aparelho, a GPU e por que o Android fechou o app das últimas vezes.",
               () -> DebugReport.make(a));
        heading(a, "Log");
        action(a, "Salvar log e tela", "Uma marca no log com o estado do jogo e a foto da tela.", () -> {
            send(KeyEvent.KEYCODE_F1);
            say("Log e tela salvos em " + debugDir(a).getAbsolutePath());
        });
        choice(a, "Gravação contínua", null, st("gravar", "0"), new String[][] {
            { "0", "Desligada", "Só grava quando você toca em Salvar log e tela." },
            { "1", "Ligada", "Grava uma foto da tela a cada poucos segundos, para mostrar um problema que acontece aos poucos." },
        }, v -> {
            state.put("gravar", v);
            send(v.equals("1") ? KeyEvent.KEYCODE_F2 : KeyEvent.KEYCODE_F3);
        });
        info(a, "Pasta do log", debugDir(a).getAbsolutePath());
    }

    private static void sobre(Activity a) {
        String ver = "?";
        try {
            PackageInfo pi = a.getPackageManager().getPackageInfo(a.getPackageName(), 0);
            ver = pi.versionName;
        } catch (Exception e) {
            /* (no version) */
        }
        heading(a, "Sobre");
        info(a, "eidos White 2", "Versão do app: " + ver + "\nCompilação do jogo: " + st("build", "?")
             + "\nPacote: " + a.getPackageName()
             + "\n\nO jogo roda nativo a partir da sua própria ROM de Pokémon White 2. Nada do jogo vem no app.");
    }
}
