package dev.twilight.library;

import android.app.Activity;
import android.content.ContentResolver;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.UriPermission;
import android.content.res.ColorStateList;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Bundle;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.IOException;
import java.io.InputStream;
import java.util.EnumMap;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public final class LibraryActivity extends Activity {
    private static final int PICK_ROM = 1;
    private static final String PENDING_ROM = "pending_rom";
    private static final String IMPORT_STATUS = "import_status";
    private static final int READ = Intent.FLAG_GRANT_READ_URI_PERMISSION;
    private static final int BACKGROUND = 0xff131722;
    private static final int PANEL = 0xff232939;
    private static final int SECONDARY = 0xffbec7db;
    private static final int ACCENT = 0xffbbccff;

    private final ExecutorService reader = Executors.newSingleThreadExecutor();
    private final EnumMap<Edition, TextView> editionStates = new EnumMap<>(Edition.class);
    private final EnumMap<Edition, Button> removeButtons = new EnumMap<>(Edition.class);
    private SharedPreferences library;
    private Button importButton;
    private TextView status;
    private Uri pendingRom;

    @Override
    public void onCreate(Bundle state) {
        super.onCreate(state);
        library = getSharedPreferences("library", MODE_PRIVATE);
        getWindow().setStatusBarColor(BACKGROUND);
        getWindow().setNavigationBarColor(BACKGROUND);

        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.setBackgroundColor(BACKGROUND);

        LinearLayout content = column(24);
        scroll.addView(content);
        setContentView(scroll);

        TextView title = text("Twilight Library", 32, Color.WHITE);
        title.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        if (android.os.Build.VERSION.SDK_INT >= 28) {
            title.setAccessibilityHeading(true);
        }
        content.addView(title);
        content.addView(text("Biblioteca local · Black 2 e White 2", 16, SECONDARY));

        for (Edition edition : Edition.values()) {
            LinearLayout card = column(16);
            GradientDrawable cardBackground = new GradientDrawable();
            cardBackground.setColor(PANEL);
            cardBackground.setCornerRadius(dp(16));
            card.setBackground(cardBackground);
            LinearLayout.LayoutParams cardLayout = new LinearLayout.LayoutParams(-1, -2);
            cardLayout.topMargin = dp(16);
            content.addView(card, cardLayout);

            TextView label = text(edition.title, 22, Color.WHITE);
            label.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
            if (android.os.Build.VERSION.SDK_INT >= 28) {
                label.setAccessibilityHeading(true);
            }
            card.addView(label);
            TextView editionState = text("", 16, SECONDARY);
            card.addView(editionState);
            editionStates.put(edition, editionState);
            Button remove = button("Remover " + edition.title);
            remove.setOnClickListener(view -> remove(edition));
            card.addView(remove);
            removeButtons.put(edition, remove);
        }

        importButton = button("Selecionar ROM");
        importButton.setBackgroundTintList(ColorStateList.valueOf(ACCENT));
        importButton.setTextColor(BACKGROUND);
        importButton.setOnClickListener(view -> selectRom());
        LinearLayout.LayoutParams actionLayout = new LinearLayout.LayoutParams(-1, -2);
        actionLayout.topMargin = dp(16);
        content.addView(importButton, actionLayout);

        content.addView(text("Execução nativa indisponível nesta versão", 15, SECONDARY));
        status = text("", 15, SECONDARY);
        status.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        content.addView(status);
        if (state != null) {
            String pending = state.getString(PENDING_ROM);
            if (pending == null) {
                status.setText(state.getString(IMPORT_STATUS, ""));
            } else {
                verifyRom(Uri.parse(pending));
            }
        }
    }

    @Override
    protected void onSaveInstanceState(Bundle state) {
        super.onSaveInstanceState(state);
        state.putString(IMPORT_STATUS, status.getText().toString());
        if (pendingRom != null) {
            state.putString(PENDING_ROM, pendingRom.toString());
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        refreshStates();
    }

    private void selectRom() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT)
            .addCategory(Intent.CATEGORY_OPENABLE)
            .setType("*/*")
            .addFlags(READ | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
        try {
            startActivityForResult(intent, PICK_ROM);
        } catch (android.content.ActivityNotFoundException exception) {
            status.setText("O seletor de arquivos não está disponível.");
        }
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request != PICK_ROM || result != RESULT_OK || data == null || data.getData() == null) {
            return;
        }
        verifyRom(data.getData());
    }

    private void verifyRom(Uri uri) {
        if (!ContentResolver.SCHEME_CONTENT.equals(uri.getScheme())) {
            status.setText("Selecione o arquivo pelo seletor do Android.");
            return;
        }
        pendingRom = uri;
        refreshStates();
        status.setText("Verificando a edição do arquivo…");
        reader.execute(() -> {
            Edition edition;
            try (InputStream stream = getContentResolver().openInputStream(uri)) {
                if (stream == null) {
                    throw new IOException("Arquivo indisponível");
                }
                edition = RomFile.identify(stream);
            } catch (IOException | SecurityException exception) {
                runOnUiThread(() -> finishImport("Não foi possível ler o arquivo. Selecione novamente."));
                return;
            }
            NativeRomAccess.Result access = edition == null || Thread.currentThread().isInterrupted()
                ? NativeRomAccess.Result.UNAVAILABLE
                : NativeRomAccess.check(getContentResolver(), uri);
            runOnUiThread(() -> {
                if (isDestroyed() || isFinishing()) {
                    return;
                }
                if (edition == null) {
                    finishImport("Arquivo incompatível. Esta versão aceita as revisões USA/Europe de referência.");
                    return;
                }
                try {
                    getContentResolver().takePersistableUriPermission(uri, READ);
                    String previous = library.getString(edition.name(), null);
                    library.edit().putString(edition.name(), uri.toString()).apply();
                    releaseIfUnused(previous);
                    finishImport(edition.title + " adicionado à biblioteca. " + nativeAccessMessage(access));
                } catch (SecurityException exception) {
                    finishImport("O provedor não manteve o acesso. Selecione uma cópia local.");
                }
            });
        });
    }

    private String nativeAccessMessage(NativeRomAccess.Result access) {
        switch (access) {
            case READABLE:
                return "Leitura nativa confirmada, incluindo o primeiro arquivo interno da ROM.";
            case INVALID_LAYOUT:
                return "O leitor nativo encontrou uma estrutura de arquivo incompatível.";
            case LIBRARY_UNAVAILABLE:
                return "A biblioteca nativa está indisponível neste aparelho.";
            default:
                return "O leitor nativo não conseguiu acessar o arquivo. Tente uma cópia local.";
        }
    }

    private void finishImport(String message) {
        if (isDestroyed() || isFinishing()) {
            return;
        }
        pendingRom = null;
        status.setText(message);
        refreshStates();
    }

    private void remove(Edition edition) {
        String previous = library.getString(edition.name(), null);
        library.edit().remove(edition.name()).apply();
        releaseIfUnused(previous);
        status.setText(edition.title + " removido da biblioteca. O arquivo original foi preservado.");
        refreshStates();
    }

    private void releaseIfUnused(String uri) {
        if (uri == null || library.getAll().containsValue(uri)) {
            return;
        }
        try {
            getContentResolver().releasePersistableUriPermission(Uri.parse(uri), READ);
        } catch (SecurityException ignored) {
            // Access may already have been revoked by the provider.
        }
    }

    private void refreshStates() {
        importButton.setEnabled(pendingRom == null);
        for (Edition edition : Edition.values()) {
            String saved = library.getString(edition.name(), null);
            boolean granted = false;
            for (UriPermission permission : getContentResolver().getPersistedUriPermissions()) {
                if (permission.isReadPermission() && permission.getUri().toString().equals(saved)) {
                    granted = true;
                    break;
                }
            }
            String state = saved == null ? "Nenhuma ROM selecionada"
                : granted ? "Referência salva" : "Acesso revogado. Selecione novamente.";
            editionStates.get(edition).setText(state);
            removeButtons.get(edition).setVisibility(saved == null ? View.GONE : View.VISIBLE);
            removeButtons.get(edition).setEnabled(pendingRom == null);
        }
    }

    @Override
    protected void onDestroy() {
        reader.shutdownNow();
        super.onDestroy();
    }

    private LinearLayout column(int padding) {
        LinearLayout layout = new LinearLayout(this);
        layout.setOrientation(LinearLayout.VERTICAL);
        int pixels = dp(padding);
        layout.setPadding(pixels, pixels, pixels, pixels);
        return layout;
    }

    private TextView text(String label, int size, int color) {
        TextView view = new TextView(this);
        view.setText(label);
        view.setTextSize(size);
        view.setTextColor(color);
        return view;
    }

    private Button button(String label) {
        Button view = new Button(this);
        view.setText(label);
        view.setAllCaps(false);
        view.setMinHeight(dp(48));
        return view;
    }

    private int dp(int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }
}
