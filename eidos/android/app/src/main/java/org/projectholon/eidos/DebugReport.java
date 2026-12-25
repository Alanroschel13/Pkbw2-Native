package org.projectholon.eidos;

import android.app.Activity;
import android.app.ActivityManager;
import android.app.ApplicationExitInfo;
import android.content.ContentResolver;
import android.content.ContentValues;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageInfo;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;
import android.os.StatFs;
import android.provider.MediaStore;
import android.util.DisplayMetrics;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.text.SimpleDateFormat;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Date;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.zip.ZipEntry;
import java.util.zip.ZipOutputStream;

/*
 * The error report, as Galar X6 Native makes it (its DebugBundle.java): one
 * ZIP in Download/eidos with everything a bug report needs, collected by the
 * app instead of typed by the player:
 *   aparelho.txt   the phone (Build.*, the chip), Android, the app's version,
 *                  memory, storage, the screen
 *   ajustes.txt    the menu's choices (the "eidos" preferences)
 *   logs/          the game's log of this session and of the one before
 *                  (w2-debug/log.txt, log.last.txt), its state (estado.txt),
 *                  the host's output (stderr.txt, stderr.last.txt)
 *   telas/         the newest screenshots of Salvar log e tela and of the
 *                  continuous recording (w2-debug), up to a size
 *   saidas.txt     why Android ended the app's last runs (crash, native
 *                  crash, not responding, low memory...), with the trace of
 *                  the newest ones in saidas/
 *   logcat.txt     the system log lines this app may read
 * Nothing from the game's files and no save goes in.
 */
final class DebugReport {
    private DebugReport() { }

    private static final long SHOTS_MAX = 24L << 20;   /* the screenshots, at most */

    static void make(final Activity a) {
        GameMenu.say("Montando o relatório…");
        GameMenu.send(android.view.KeyEvent.KEYCODE_F1);   /* (a last mark in the log, and the screen as it is) */
        new Thread(() -> {
            try {
                Thread.sleep(700);
            } catch (InterruptedException e) {
                /* (go on) */
            }
            try {
                String name = "eidos-white2-relatorio-"
                    + new SimpleDateFormat("yyyy-MM-dd_HH-mm-ss", Locale.ROOT).format(new Date()) + ".zip";
                Uri uri = write(a, name);
                GameMenu.say("Relatório salvo em Download/eidos/" + name);
                if (uri != null) {
                    share(a, uri);
                }
            } catch (Exception e) {
                GameMenu.say("Não deu para montar o relatório: " + e);
            }
        }, "eidos-relatorio").start();
    }

    /* the ZIP in Download/eidos; its address to share, when there is one */
    private static Uri write(Activity a, String name) throws IOException {
        if (Build.VERSION.SDK_INT >= 29) {
            ContentResolver cr = a.getContentResolver();
            ContentValues v = new ContentValues();
            v.put(MediaStore.MediaColumns.DISPLAY_NAME, name);
            v.put(MediaStore.MediaColumns.MIME_TYPE, "application/zip");
            v.put(MediaStore.MediaColumns.RELATIVE_PATH, Environment.DIRECTORY_DOWNLOADS + "/eidos");
            Uri uri = cr.insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, v);
            if (uri == null) {
                throw new IOException("sem acesso a Download");
            }
            try (OutputStream out = cr.openOutputStream(uri)) {
                fill(a, out);
            }
            return uri;
        }
        File dir = new File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS), "eidos");
        if (!dir.isDirectory() && !dir.mkdirs()) {
            dir = a.getExternalFilesDir(null);
        }
        try (OutputStream out = new FileOutputStream(new File(dir, name))) {
            fill(a, out);
        }
        return null;
    }

    private static void share(Activity a, Uri uri) {
        a.runOnUiThread(() -> {
            try {
                Intent s = new Intent(Intent.ACTION_SEND);
                s.setType("application/zip");
                s.putExtra(Intent.EXTRA_STREAM, uri);
                s.putExtra(Intent.EXTRA_SUBJECT, "eidos White 2: relatório de erro");
                s.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
                a.startActivity(Intent.createChooser(s, "Enviar o relatório"));
            } catch (Exception e) {
                /* (nothing to share with: the file is in Download) */
            }
        });
    }

    private static void fill(Activity a, OutputStream raw) throws IOException {
        File dbg = GameMenu.debugDir(a), own = a.getFilesDir();
        try (ZipOutputStream z = new ZipOutputStream(raw)) {
            text(z, "aparelho.txt", device(a));
            text(z, "ajustes.txt", settings(a));
            for (String n : new String[] { "log.txt", "log.last.txt", "estado.txt" }) {
                file(z, "logs/" + n, new File(dbg, n));
            }
            for (String n : new String[] { "stderr.txt", "stderr.last.txt" }) {
                file(z, "logs/" + n, new File(own, n));
            }
            shots(z, dbg);
            exits(a, z);
            text(z, "logcat.txt", logcat());
        }
    }

    private static void text(ZipOutputStream z, String name, String s) throws IOException {
        z.putNextEntry(new ZipEntry(name));
        z.write(s.getBytes(StandardCharsets.UTF_8));
        z.closeEntry();
    }

    private static void file(ZipOutputStream z, String name, File f) throws IOException {
        if (!f.isFile()) {
            return;
        }
        z.putNextEntry(new ZipEntry(name));
        try (InputStream in = new FileInputStream(f)) {
            byte[] b = new byte[65536];
            int n;
            while ((n = in.read(b)) > 0) {
                z.write(b, 0, n);
            }
        }
        z.closeEntry();
    }

    /* the newest pictures of w2-debug, newest first, up to SHOTS_MAX */
    private static void shots(ZipOutputStream z, File dbg) throws IOException {
        File[] all = dbg.listFiles((d, n) -> n.endsWith(".bmp") || n.endsWith(".png"));
        if (all == null) {
            return;
        }
        Arrays.sort(all, (x, y) -> Long.compare(y.lastModified(), x.lastModified()));
        long left = SHOTS_MAX;
        for (File f : all) {
            if (f.length() > left) {
                break;
            }
            left -= f.length();
            file(z, "telas/" + f.getName(), f);
        }
    }

    private static String device(Activity a) {
        StringBuilder s = new StringBuilder();
        s.append("relatorio=").append(new Date()).append('\n');
        s.append("fabricante=").append(Build.MANUFACTURER).append('\n');
        s.append("modelo=").append(Build.MODEL).append('\n');
        s.append("aparelho=").append(Build.DEVICE).append('\n');
        s.append("hardware=").append(Build.HARDWARE).append('\n');
        if (Build.VERSION.SDK_INT >= 31) {
            s.append("chip=").append(Build.SOC_MANUFACTURER).append(' ').append(Build.SOC_MODEL).append('\n');
        }
        s.append("android=").append(Build.VERSION.RELEASE).append(" (API ").append(Build.VERSION.SDK_INT).append(")\n");
        s.append("abis=").append(Arrays.toString(Build.SUPPORTED_ABIS)).append('\n');
        s.append("build=").append(Build.FINGERPRINT).append('\n');
        try {
            PackageInfo pi = a.getPackageManager().getPackageInfo(a.getPackageName(), 0);
            s.append("app=").append(a.getPackageName()).append(' ').append(pi.versionName).append('\n');
        } catch (Exception e) {
            s.append("app=").append(a.getPackageName()).append('\n');
        }
        ActivityManager am = (ActivityManager) a.getSystemService(Activity.ACTIVITY_SERVICE);
        if (am != null) {
            ActivityManager.MemoryInfo mi = new ActivityManager.MemoryInfo();
            am.getMemoryInfo(mi);
            s.append("memoria_total_mb=").append(mi.totalMem >> 20).append('\n');
            s.append("memoria_livre_mb=").append(mi.availMem >> 20).append('\n');
            s.append("memoria_baixa=").append(mi.lowMemory).append('\n');
            s.append("gles=").append(Integer.toHexString(am.getDeviceConfigurationInfo().reqGlEsVersion)).append('\n');
        }
        try {
            StatFs fs = new StatFs(GameMenu.userDir(a).getAbsolutePath());
            s.append("armazenamento_livre_mb=").append(fs.getAvailableBytes() >> 20).append('\n');
        } catch (Exception e) {
            /* (no such folder) */
        }
        DisplayMetrics dm = new DisplayMetrics();
        a.getWindowManager().getDefaultDisplay().getRealMetrics(dm);
        s.append("tela=").append(dm.widthPixels).append('x').append(dm.heightPixels)
         .append(" dpi=").append(dm.densityDpi).append('\n');
        s.append("taxa_hz=").append(a.getWindowManager().getDefaultDisplay().getRefreshRate()).append('\n');
        s.append("pasta=").append(GameMenu.userDir(a).getAbsolutePath()).append('\n');
        s.append("acesso_arquivos=").append(EidosActivity.haveFileAccessStatic(a)).append('\n');
        return s.toString();
    }

    private static String settings(Activity a) {
        StringBuilder s = new StringBuilder();
        SharedPreferences p = GameMenu.prefs(a);
        for (Map.Entry<String, ?> e : p.getAll().entrySet()) {
            s.append(e.getKey()).append('=').append(e.getValue()).append('\n');
        }
        return s.toString();
    }

    /* why Android ended the app's last runs (Android 11 and later) */
    private static void exits(Activity a, ZipOutputStream z) throws IOException {
        if (Build.VERSION.SDK_INT < 30) {
            text(z, "saidas.txt", "(só no Android 11 ou mais novo)\n");
            return;
        }
        ActivityManager am = (ActivityManager) a.getSystemService(Activity.ACTIVITY_SERVICE);
        List<ApplicationExitInfo> list = am != null ? am.getHistoricalProcessExitReasons(null, 0, 12) : new ArrayList<>();
        StringBuilder s = new StringBuilder();
        int traces = 0;
        for (ApplicationExitInfo e : list) {
            s.append(new Date(e.getTimestamp())).append("  ").append(reason(e.getReason()))
             .append("  status=").append(e.getStatus())
             .append("  pss_mb=").append(e.getPss() >> 10)
             .append("  ").append(e.getDescription() != null ? e.getDescription() : "").append('\n');
            if (traces < 3 && (e.getReason() == ApplicationExitInfo.REASON_CRASH_NATIVE
                               || e.getReason() == ApplicationExitInfo.REASON_ANR)) {
                try (InputStream in = e.getTraceInputStream()) {
                    if (in != null) {
                        String n = "saidas/" + e.getTimestamp()
                            + (e.getReason() == ApplicationExitInfo.REASON_ANR ? ".anr.txt" : ".tombstone.pb");
                        z.putNextEntry(new ZipEntry(n));
                        byte[] b = new byte[65536];
                        int k;
                        while ((k = in.read(b)) > 0) {
                            z.write(b, 0, k);
                        }
                        z.closeEntry();
                        traces++;
                    }
                } catch (IOException ex) {
                    /* (no trace) */
                }
            }
        }
        text(z, "saidas.txt", s.length() > 0 ? s.toString() : "(nenhuma)\n");
    }

    private static String reason(int r) {
        switch (r) {
        case ApplicationExitInfo.REASON_CRASH: return "travou (Java)";
        case ApplicationExitInfo.REASON_CRASH_NATIVE: return "travou (nativo)";
        case ApplicationExitInfo.REASON_ANR: return "nao respondia";
        case ApplicationExitInfo.REASON_LOW_MEMORY: return "pouca memoria";
        case ApplicationExitInfo.REASON_EXIT_SELF: return "saiu sozinho";
        case ApplicationExitInfo.REASON_SIGNALED: return "sinal";
        case ApplicationExitInfo.REASON_USER_REQUESTED: return "fechado pelo usuario";
        case ApplicationExitInfo.REASON_USER_STOPPED: return "parado pelo usuario";
        case ApplicationExitInfo.REASON_EXCESSIVE_RESOURCE_USAGE: return "uso excessivo";
        default: return "motivo " + r;
        }
    }

    private static String logcat() {
        StringBuilder s = new StringBuilder();
        try {
            Process p = Runtime.getRuntime().exec(new String[] { "logcat", "-d", "-t", "4000", "-v", "time" });
            try (BufferedReader r = new BufferedReader(new InputStreamReader(p.getInputStream(), StandardCharsets.UTF_8))) {
                String l;
                while ((l = r.readLine()) != null) {
                    s.append(l).append('\n');
                }
            }
        } catch (IOException e) {
            s.append("(sem logcat: ").append(e).append(")\n");
        }
        return s.toString();
    }
}
