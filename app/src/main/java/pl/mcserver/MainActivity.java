package pl.mcserver;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.os.Environment;
import android.os.Handler;
import android.view.KeyEvent;
import android.view.View;
import android.view.inputmethod.EditorInfo;
import android.widget.Button;
import android.widget.EditText;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.*;
import java.net.Inet4Address;
import java.net.InetAddress;
import java.net.NetworkInterface;
import java.util.Collections;

public class MainActivity extends Activity implements ServerService.Listener {

    private TextView tvIp, tvStatus, tvConsole;
    private EditText etRam, etCmd, etUrl;
    private ScrollView scroll;
    private final Handler ui = new Handler();
    private static volatile boolean installing = false;

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        setContentView(R.layout.activity_main);
        tvIp = (TextView) findViewById(R.id.tvIp);
        tvStatus = (TextView) findViewById(R.id.tvStatus);
        tvConsole = (TextView) findViewById(R.id.tvConsole);
        etRam = (EditText) findViewById(R.id.etRam);
        etCmd = (EditText) findViewById(R.id.etCmd);
        etUrl = (EditText) findViewById(R.id.etUrl);
        etUrl.setText(getSharedPreferences("cfg", 0).getString("jreUrl", ""));
        scroll = (ScrollView) findViewById(R.id.scroll);
        if (ServerService.LOG.length() == 0)
            ServerService.log("[app] Android " + android.os.Build.VERSION.RELEASE + ", " + android.os.Build.MODEL
                    + ", ABI: " + android.os.Build.CPU_ABI + ". Kliknij Instaluj, potem Start.");

        ((Button) findViewById(R.id.btnInstall)).setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) { install(); } });
        ((Button) findViewById(R.id.btnStart)).setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) {
                int ram = 512;
                try { ram = Integer.parseInt(etRam.getText().toString().trim()); } catch (Exception ignored) {}
                Intent i = new Intent(MainActivity.this, ServerService.class);
                i.putExtra("ram", ram);
                startService(i);
            } });
        ((Button) findViewById(R.id.btnStop)).setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) { ServerService.stopServer(); } });
        ((Button) findViewById(R.id.btnSend)).setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) { sendCmd(); } });
        etCmd.setOnEditorActionListener(new TextView.OnEditorActionListener() {
            public boolean onEditorAction(TextView v, int id, KeyEvent e) {
                if (id == EditorInfo.IME_ACTION_SEND || id == EditorInfo.IME_NULL) { sendCmd(); return true; }
                return false;
            } });
    }

    @Override protected void onResume() {
        super.onResume();
        ServerService.listener = this;
        synchronized (ServerService.class) { tvConsole.setText(ServerService.LOG.toString()); }
        refreshIp();
        onState();
        scrollDown();
    }

    @Override protected void onPause() {
        super.onPause();
        if (ServerService.listener == this) ServerService.listener = null;
    }

    private void sendCmd() {
        String c = etCmd.getText().toString().trim();
        if (c.length() > 0) ServerService.sendCommand(c);
        etCmd.setText("");
    }

    private void scrollDown() {
        scroll.post(new Runnable() { public void run() { scroll.fullScroll(View.FOCUS_DOWN); } });
    }

    @Override public void onLine(String line) {
        tvConsole.append(line + "\n");
        if (tvConsole.length() > 40000) {
            CharSequence t = tvConsole.getText();
            tvConsole.setText(t.subSequence(t.length() - 30000, t.length()));
        }
        scrollDown();
    }

    @Override public void onState() {
        tvStatus.setText("Status: " + (ServerService.isRunning() ? "DZIALA" : "zatrzymany"));
        refreshIp();
    }

    private void refreshIp() {
        String ip = localIp();
        tvIp.setText("Lokalne IP: " + (ip == null ? "brak sieci" : ip + ":25565"));
    }

    static String localIp() {
        try {
            for (NetworkInterface ni : Collections.list(NetworkInterface.getNetworkInterfaces())) {
                if (!ni.isUp() || ni.isLoopback()) continue;
                for (InetAddress a : Collections.list(ni.getInetAddresses()))
                    if (a instanceof Inet4Address && !a.isLoopbackAddress()) return a.getHostAddress();
            }
        } catch (Exception ignored) {}
        return null;
    }

    // ---- instalacja ----
    // Paper 1.12.2 build 1620 (hash obiektu z PaperMC)
    private static final String SERVER_URL =
            "https://fill-data.papermc.io/v1/objects/3a2041807f492dcdc34ebb324a287414946e3e05ec3df6fd03f5b5f7d9afc210/paper-1.12.2-1620.jar";

    private static final String JRE_APK_URL =
            "https://github.com/Google61/PojavLauncher-android4/releases/download/ics_old/app-debug.apk";

    private static final Net.Progress PROG = new Net.Progress() {
        public void onProgress(int pct, long bytes) {
            ServerService.log("[app] pobrano " + (pct >= 0 ? pct + "% " : "") + "(" + bytes / 1048576 + " MB)");
        } };

    private void install() {
        final String jreUrl = etUrl.getText().toString().trim();
        getSharedPreferences("cfg", 0).edit().putString("jreUrl", jreUrl).commit();
        if (installing) { ServerService.log("[app] instalacja juz trwa, poczekaj"); return; }
        installing = true;
        new Thread(new Runnable() { public void run() {
            try {
                if (ServerService.isRunning()) { ServerService.log("[app] najpierw zatrzymaj serwer"); return; }
                long free = getFilesDir().getUsableSpace();
                if (free > 0 && free < 250L * 1048576L && ServerService.findJava(ServerService.jreDir(MainActivity.this), 3) == null) {
                    ServerService.log("[app] Za malo miejsca w pamieci wewnetrznej: wolne " + free / 1048576 + " MB, trzeba ok. 250 MB");
                    return;
                }
                File sd = new File(Environment.getExternalStorageDirectory(), "MCServer");
                File sdir = ServerService.serverDir(MainActivity.this);
                sdir.mkdirs();

                // 1) serwer: z karty SD -> wbudowany Paper w APK -> ewentualnie pobranie
                boolean have = false;
                for (String n : new String[]{"server.jar", "paper.jar"}) {
                    File l = new File(sd, n);
                    if (l.isFile()) { ServerService.log("[app] kopiuje " + n); copy(new FileInputStream(l), new File(sdir, n)); have = true; }
                }
                if (!have && !new File(sdir, "server.jar").isFile() && !new File(sdir, "paper.jar").isFile()) {
                    File out = new File(sdir, "paper.jar");
                    boolean bundled = false;
                    try {
                        InputStream ai = getAssets().open("paper.jar");
                        ServerService.log("[app] kopiuje wbudowany Paper 1.12.2-1620...");
                        copy(ai, out); bundled = true;
                        ServerService.log("[app] paper.jar OK (wbudowany, " + (out.length() / 1048576) + " MB)");
                    } catch (IOException noAsset) { /* brak w APK - pobierzemy */ }
                    if (!bundled) {
                        ServerService.log("[app] pobieram Paper 1.12.2-1620 z PaperMC...");
                        try {
                            Net.download(SERVER_URL, out, false, PROG);
                        } catch (Exception e) {
                            ServerService.log("[app] pobieranie: " + e + " - ponawiam (trustAll)");
                            Net.download(SERVER_URL, out, true, PROG);
                        }
                        if (!out.isFile() || out.length() < 1000000) {
                            out.delete();
                            throw new IOException("pobrany plik jest zbyt maly / uszkodzony");
                        }
                        ServerService.log("[app] paper.jar OK (" + (out.length() / 1048576) + " MB)");
                    }
                }

                // 2) JRE: archiwum jre* z karty SD -> URL z pola -> wbudowane w aplikacje
                File jre = ServerService.jreDir(MainActivity.this);
                File arch = null; boolean tmp = false;
                final String devAbi = String.valueOf(android.os.Build.CPU_ABI).toLowerCase();
                final boolean devX86 = devAbi.startsWith("x86");
                File[] list = sd.listFiles();
                if (list != null) for (File f : list) {
                    String n = f.getName().toLowerCase();
                    boolean wrongArch = devX86 ? (n.contains("arm") && !n.contains("x86")) : n.contains("x86");
                    if (!wrongArch && n.contains("jre") && (n.endsWith(".zip") || n.endsWith(".tar") || n.endsWith(".tar.xz")
                            || n.endsWith(".txz") || n.endsWith(".tar.gz") || n.endsWith(".tgz"))) { arch = f; break; }
                }
                if (arch == null && jreUrl.length() > 0) {
                    arch = new File(getFilesDir(), "jre.download"); tmp = true;
                    ServerService.log("[app] pobieram JRE: " + jreUrl);
                    Net.download(jreUrl, arch, false, PROG);
                }
                if (arch != null) {
                    ServerService.log("[app] rozpakowuje JRE z " + arch.getName() + " (chwila)...");
                    deleteRec(jre);
                    new File(jre, ".installed").delete();
                    Archive.extract(arch, jre);
                    if (tmp) arch.delete();
                    chmodRec(jre);
                    write(new File(jre, ".installed"), "ok\n");
                } else if (ServerService.findJava(jre, 3) == null || !new File(jre, ".installed").isFile()) {
                    deleteRec(jre);
                    InputStream bundledJre = null;
                    try { bundledJre = getAssets().open(devX86 ? "jre8-x86.tar.gz" : "jre8-arm.tar.gz"); } catch (IOException noAsset) { }
                    if (bundledJre != null) {
                        ServerService.log("[app] rozpakowuje wbudowane JRE 8 (ok. 100 MB, to potrwa 1-3 min)...");
                        Archive.extract(bundledJre, jre);
                    } else {
                        if (devX86) {
                            ServerService.log("[app] W APK nie ma jre8-x86.tar.gz. Skopiuj plik jre8-x86.tar.gz do /sdcard/MCServer/ i kliknij Instaluj.");
                            return;
                        }
                        // APK zbudowano bez jre8-arm.tar.gz -> pobierz JRE z GitHuba i wyciagnij z APK Pojava
                        ServerService.log("[app] W APK nie ma JRE - pobieram (ok. 46 MB) z GitHuba...");
                        File apk = new File(getFilesDir(), "jre-src.apk");
                        try {
                            try { Net.download(JRE_APK_URL, apk, false, PROG); }
                            catch (Exception e) {
                                ServerService.log("[app] pobieranie: " + e + " - ponawiam (trustAll)");
                                Net.download(JRE_APK_URL, apk, true, PROG);
                            }
                            if (apk.length() < 30L * 1048576L) throw new IOException("pobrany plik JRE jest zbyt maly: " + apk.length());
                            java.util.zip.ZipFile zf = new java.util.zip.ZipFile(apk);
                            try {
                                java.util.zip.ZipEntry ze = zf.getEntry("assets/components/jre/bin-arm.tar.xz");
                                if (ze == null) throw new IOException("brak JRE w pobranym APK");
                                ServerService.log("[app] rozpakowuje JRE 8 (ok. 100 MB, to potrwa 1-3 min)...");
                                Archive.extract(zf.getInputStream(ze), jre);
                            } finally { zf.close(); }
                        } finally { apk.delete(); }
                        // odchudzenie + symlink libjsig -> zwykly plik (jak w get-jre.sh)
                        for (String d : new String[]{"man", "lib/images", "lib/fonts", "lib/jfr", "lib/applet"})
                            deleteRec(new File(jre, d));
                        File jsig = new File(jre, "lib/aarch32/libjsig.so");
                        File jsigC = new File(jre, "lib/aarch32/client/libjsig.so");
                        if (jsig.isFile() && !jsigC.isFile()) { jsigC.getParentFile().mkdirs(); copy(new FileInputStream(jsig), jsigC); }
                    }
                    chmodRec(jre);
                    write(new File(jre, ".installed"), "ok\n");
                } else ServerService.log("[app] JRE juz zainstalowane");
                File j = ServerService.findJava(jre, 3);
                ServerService.log(j != null ? "[app] JRE OK: " + j : "[app] BRAK bin/java w JRE!");

                // 3) pliki konfiguracyjne
                File eula = new File(sdir, "eula.txt");
                if (!eula.isFile()) { write(eula, "eula=true\n");
                    ServerService.log("[app] zapisano eula=true (akceptujesz EULA Minecrafta)"); }
                File props = new File(sdir, "server.properties");
                if (!props.isFile()) { write(props, "server-port=25565\nonline-mode=false\nview-distance=4\n"
                        + "max-players=5\nspawn-protection=0\nmotd=Serwer na Androidzie\n");
                    ServerService.log("[app] zapisano server.properties (online-mode=false)"); }
                ServerService.log("[app] instalacja zakonczona");
            } catch (Throwable e) { ServerService.log("[app] blad instalacji: " + e); }
            finally { installing = false; }
        }}).start();
    }

    private static void copy(InputStream in, File out) throws IOException {
        OutputStream os = new FileOutputStream(out);
        byte[] buf = new byte[65536]; int n;
        while ((n = in.read(buf)) > 0) os.write(buf, 0, n);
        os.close(); in.close();
    }

    private static void write(File f, String s) throws IOException {
        FileOutputStream o = new FileOutputStream(f); o.write(s.getBytes("UTF-8")); o.close();
    }

    private static void chmodRec(File f) {
        if (f.isDirectory()) { File[] c = f.listFiles(); if (c != null) for (File x : c) chmodRec(x); }
        f.setReadable(true, false); f.setExecutable(true, false);
    }

    private static void deleteRec(File f) {
        if (f.isDirectory()) { File[] c = f.listFiles(); if (c != null) for (File x : c) deleteRec(x); }
        f.delete();
    }
}
