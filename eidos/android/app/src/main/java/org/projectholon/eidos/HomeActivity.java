package org.projectholon.eidos;

import android.app.Activity;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageInfo;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.File;

/*
 * The White 2 build's home screen (the launcher of org.projectholon.eidos.w2:
 * app/build.gradle's eidosLauncher).  The look the player knows from their
 * other ports: a graphite page, cards with a border, one cyan accent, the
 * "W2" mark.  The game's own debug menu and touch keys use the same colours
 * (engine/boot_bw2/pad.c).
 *
 * Play starts EidosActivity, which is the game as before (it asks for the
 * storage access and, at the first start, for the player's ROM).  Built in
 * code: no layouts to keep in step with SDL's activity.
 */
public class HomeActivity extends Activity {

    static final int BG = 0xFF0B0D11;
    static final int CARD = 0xFF14171D;
    static final int EDGE = 0xFF262B35;
    static final int BRAND = 0xFF4FD1FF;
    static final int ON_BRAND = 0xFF0B0D11;
    static final int INK = 0xFFF0F2F5;
    static final int DIM = 0xFF8A93A3;

    private int dp(float v) {
        return (int) TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, v,
                                               getResources().getDisplayMetrics());
    }

    private GradientDrawable round(int fill, int edge, float radius) {
        GradientDrawable d = new GradientDrawable();
        d.setColor(fill);
        d.setCornerRadius(dp(radius));
        if (edge != 0) {
            d.setStroke(dp(1), edge);
        }
        return d;
    }

    private TextView label(String s, float sp, int color, boolean bold) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(TypedValue.COMPLEX_UNIT_SP, sp);
        t.setTextColor(color);
        if (bold) {
            t.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        }
        return t;
    }

    /* The "W2" mark: a rounded square in the accent. */
    private TextView mark(int size) {
        TextView m = label("W2", size / 2.6f, ON_BRAND, true);
        m.setGravity(Gravity.CENTER);
        m.setBackground(round(BRAND, 0, size / 4.0f));
        m.setLayoutParams(new LinearLayout.LayoutParams(dp(size), dp(size)));
        return m;
    }

    private LinearLayout card(String title) {
        LinearLayout c = new LinearLayout(this);
        c.setOrientation(LinearLayout.VERTICAL);
        c.setBackground(round(CARD, EDGE, 14));
        c.setPadding(dp(16), dp(14), dp(16), dp(14));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.topMargin = dp(12);
        c.setLayoutParams(lp);
        if (title != null) {
            c.addView(label(title, 15, INK, true));
        }
        return c;
    }

    private TextView line(String s) {
        TextView t = label(s, 13, DIM, false);
        t.setPadding(0, dp(6), 0, 0);
        t.setLineSpacing(0, 1.15f);
        return t;
    }

    private String version() {
        try {
            PackageInfo p = getPackageManager().getPackageInfo(getPackageName(), 0);
            return "v" + p.versionName;
        } catch (Exception e) {
            return "";
        }
    }

    /* The screens' layout: an id for the game (EIDOS_BW2_LAYOUT), a name
     * and a line for the card. */
    static final String[] LAYOUT_ID = { "stack", "side", "one" };
    static final String[] LAYOUT_NAME = { "Duas telas, uma em cima da outra",
                                          "Duas telas, lado a lado",
                                          "Tela única (experimental)" };
    static final String[] LAYOUT_LINE = {
        "Como no DS. Com o celular deitado, os controles ficam dos lados.",
        "Com o celular deitado, a tela de cima à esquerda e a de baixo à direita, maiores.",
        "O mundo ocupa a tela toda; a tela de baixo abre por um botão. Pesa mais no celular." };

    private LinearLayout layoutCard() {
        final SharedPreferences prefs = getSharedPreferences("eidos", MODE_PRIVATE);
        final LinearLayout c = card("Telas");
        final Button[] rows = new Button[LAYOUT_ID.length];
        String now = prefs.getString("layout", "stack");

        c.addView(line("Escolha como as duas telas do DS aparecem. Dá para trocar no jogo pelo "
                       + "botão LOG."));
        for (int k = 0; k < LAYOUT_ID.length; k++) {
            final int idx = k;
            Button b = new Button(this);

            b.setAllCaps(false);
            b.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
            b.setTextSize(TypedValue.COMPLEX_UNIT_SP, 14);
            b.setPadding(dp(14), dp(10), dp(14), dp(10));
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            lp.topMargin = dp(8);
            b.setLayoutParams(lp);
            b.setOnClickListener(new View.OnClickListener() {
                @Override
                public void onClick(View v) {
                    prefs.edit().putString("layout", LAYOUT_ID[idx]).apply();
                    paintLayouts(rows, LAYOUT_ID[idx]);
                }
            });
            rows[k] = b;
            c.addView(b);
        }
        paintLayouts(rows, now);
        return c;
    }

    private void paintLayouts(Button[] rows, String chosen) {
        for (int k = 0; k < rows.length; k++) {
            boolean on = LAYOUT_ID[k].equals(chosen);

            rows[k].setText((on ? "●  " : "○  ") + LAYOUT_NAME[k] + "\n" + LAYOUT_LINE[k]);
            rows[k].setTextColor(on ? INK : DIM);
            rows[k].setBackground(round(on ? 0xFF10303D : BG, on ? BRAND : EDGE, 10));
        }
    }

    private void play() {
        Intent i = new Intent(this, EidosActivity.class);
        i.addFlags(Intent.FLAG_ACTIVITY_REORDER_TO_FRONT);
        startActivity(i);
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        Window w = getWindow();
        w.setStatusBarColor(BG);
        w.setNavigationBarColor(BG);

        ScrollView scroll = new ScrollView(this);
        scroll.setBackgroundColor(BG);
        scroll.setFillViewport(true);

        LinearLayout page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        page.setPadding(dp(20), dp(18), dp(20), dp(24));
        scroll.addView(page);

        /* the bar: the mark, the name and the build */
        LinearLayout bar = new LinearLayout(this);
        bar.setOrientation(LinearLayout.HORIZONTAL);
        bar.setGravity(Gravity.CENTER_VERTICAL);
        bar.addView(mark(36));
        LinearLayout names = new LinearLayout(this);
        names.setOrientation(LinearLayout.VERTICAL);
        names.setPadding(dp(12), 0, 0, 0);
        names.addView(label(getString(R.string.app_name), 18, INK, true));
        names.addView(label("Pokémon White 2 nativo · " + version(), 12, DIM, false));
        bar.addView(names);
        page.addView(bar);

        /* the cover: the game's title on a card with the accent's glow */
        LinearLayout cover = card(null);
        cover.setGravity(Gravity.CENTER);
        cover.setPadding(dp(16), dp(28), dp(16), dp(28));
        GradientDrawable glow = new GradientDrawable(GradientDrawable.Orientation.TL_BR,
                                                     new int[]{0xFF10303D, CARD, 0xFF1A1F27});
        glow.setCornerRadius(dp(14));
        glow.setStroke(dp(1), EDGE);
        cover.setBackground(glow);
        TextView game = label("POKÉMON\nWHITE 2", 26, INK, true);
        game.setGravity(Gravity.CENTER);
        game.setLetterSpacing(0.08f);
        cover.addView(game);
        TextView sub = label("A sua ROM, rodando nativa no Android", 13, DIM, false);
        sub.setGravity(Gravity.CENTER);
        sub.setPadding(0, dp(8), 0, 0);
        cover.addView(sub);
        page.addView(cover);

        /* Play */
        Button go = new Button(this);
        go.setText("Jogar");
        go.setAllCaps(false);
        go.setTextSize(TypedValue.COMPLEX_UNIT_SP, 20);
        go.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        go.setTextColor(ON_BRAND);
        go.setBackground(round(BRAND, 0, 14));
        LinearLayout.LayoutParams glp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, dp(58));
        glp.topMargin = dp(16);
        go.setLayoutParams(glp);
        go.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                play();
            }
        });
        page.addView(go);

        page.addView(layoutCard());

        /* the device */
        LinearLayout dev = card("Seu aparelho");
        String soc = Build.VERSION.SDK_INT >= 31 ? Build.SOC_MODEL : Build.HARDWARE;
        dev.addView(line(Build.MANUFACTURER + " " + Build.MODEL + " · " + soc
                         + " · Android " + Build.VERSION.RELEASE));
        page.addView(dev);

        /* the game's files */
        LinearLayout files = card("Arquivos do jogo");
        files.addView(line("Na primeira vez que você tocar em Jogar, escolha a sua ROM do "
                           + "Pokémon White 2 (.nds). O app confere o jogo e instala na pasta dele. "
                           + "O APK não leva nenhum dado do jogo."));
        page.addView(files);

        /* the debug menu */
        File docs = Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOCUMENTS);
        LinearLayout dbg = card("Depuração");
        dbg.addView(line("No jogo, toque no botão LOG (o ciano) para abrir o menu: salvar o log "
                         + "e a tela, ou ligar a gravação contínua."));
        dbg.addView(line("Os arquivos ficam em " + new File(docs, "eidos/w2-debug").getPath()));
        page.addView(dbg);

        /* about */
        LinearLayout about = card("Sobre");
        about.addView(line("eidos, port nativo (licença MIT, Oukil Ilias), adaptado para o "
                           + "Pokémon Black 2 / White 2. Pokémon é marca da Nintendo, Creatures e "
                           + "GAME FREAK."));
        page.addView(about);

        setContentView(scroll);
    }
}
