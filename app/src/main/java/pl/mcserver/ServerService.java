package pl.mcserver;

import android.app.Notification;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.PowerManager;

import java.io.BufferedReader;
import java.io.File;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.util.Map;

public class ServerService extends Service {

    public interface Listener { void onLine(String line); void onState(); }

    public static final StringBuilder LOG = new StringBuilder();
    public static volatile Process proc;
    public static volatile Listener listener;
    private static volatile boolean starting = false;
    private static final Handler H = new Handler(Looper.getMainLooper());
    private PowerManager.WakeLock wl;
    private static volatile long startMs;

    public static boolean isRunning() { return proc != null; }

    public static synchronized void log(final String s) {
        LOG.append(s).append('\n');
        if (LOG.length() > 40000) LOG.delete(0, LOG.length() - 30000);
        H.post(new Runnable() { public void run() {
            Listener l = listener; if (l != null) l.onLine(s);
        }});
    }

    private static void state() {
        H.post(new Runnable() { public void run() {
            Listener l = listener; if (l != null) l.onState();
        }});
    }

    public static void sendCommand(String cmd) {
        Process p = proc;
        if (p == null) { log("[app] serwer nie dziala"); return; }
        try {
            OutputStream os = p.getOutputStream();
            os.write((cmd + "\n").getBytes("UTF-8"));
            os.flush();
            log("> " + cmd);
        } catch (Exception e) { log("[app] blad wysylania: " + e); }
    }

    public static File serverDir(Context c) { return new File(c.getFilesDir(), "server"); }
    public static File jreDir(Context c) { return new File(c.getFilesDir(), "jre"); }

    /** Szuka bin/java w katalogu JRE (maks. 3 poziomy w dol). */
    public static File findJava(File dir, int depth) {
        File j = new File(dir, "bin/java");
        if (j.isFile()) return j;
        if (depth <= 0) return null;
        File[] ch = dir.listFiles();
        if (ch == null) return null;
        for (File f : ch) if (f.isDirectory()) {
            File r = findJava(f, depth - 1);
            if (r != null) return r;
        }
        return null;
    }


    /** Katalogi z bibliotekami JRE (x86: lib/i386, ARM: lib/aarch32) - nieistniejace sa pomijane przez linker. */
    static String libPath(File home) {
        String h = home.getAbsolutePath();
        return h + "/lib/i386/jli:" + h + "/lib/i386:" + h + "/lib/i386/server:"
             + h + "/lib/aarch32/jli:" + h + "/lib/aarch32:" + h + "/lib/aarch32/client:"
             + h + "/lib/arm:" + h + "/lib/arm/server:" + h + "/lib/arm/client:"
             + h + "/lib:" + h + "/lib/server";
    }

    static boolean isX86Jre(File home) { return new File(home, "lib/i386").isDirectory(); }

    @Override public IBinder onBind(Intent i) { return null; }

    @Override public int onStartCommand(Intent intent, int flags, int startId) {
        if (proc != null || starting) return START_NOT_STICKY;
        starting = true;
        final int ram = intent != null ? intent.getIntExtra("ram", 512) : 512;

        try {
            Intent open = new Intent(this, MainActivity.class);
            PendingIntent pi = PendingIntent.getActivity(this, 0, open, 0);
            Notification n = new Notification.Builder(this)
                    .setContentTitle("Serwer Minecraft")
                    .setContentText("Dziala w tle")
                    .setSmallIcon(android.R.drawable.ic_dialog_info)
                    .setContentIntent(pi).build();
            startForeground(1, n);
        } catch (Throwable e) { log("[app] powiadomienie: " + e); }

        try {
            PowerManager pm = (PowerManager) getSystemService(POWER_SERVICE);
            wl = pm.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "mcserver");
            wl.acquire();
        } catch (Throwable e) { log("[app] wakelock: " + e); }

        new Thread(new Runnable() { public void run() { runServer(ram); } }).start();
        return START_NOT_STICKY;
    }

    private void runServer(int ram) {
        try {
            File jre = jreDir(this);
            File java = findJava(jre, 3);
            File dir = serverDir(this);
            File jar = new File(dir, "server.jar");
            if (!jar.isFile()) jar = new File(dir, "paper.jar");
            if (java == null) { log("[app] Brak JRE - wpisz URL JRE albo wgraj archiwum jre* do /sdcard/MCServer i kliknij Instaluj"); return; }
            if (!jar.isFile()) { log("[app] Brak server.jar - kliknij Instaluj"); return; }
            java.setExecutable(true, false);
            File home = java.getParentFile().getParentFile();

            String abi = android.os.Build.CPU_ABI;
            final boolean x86jre = isX86Jre(home);
            log("[app] JRE: " + (x86jre ? "x86 (Android 4.4 + libapi19)" : "ARM 32-bit") + ", ABI urzadzenia: " + abi);
            if (!x86jre && (abi == null || !abi.toLowerCase().startsWith("armeabi")))
            {
                boolean hou = new File("/system/bin/houdini").exists() || new File("/proc/sys/fs/binfmt_misc/arm_exe").exists();
                log("[app] UWAGA: ABI urzadzenia to " + abi + ", a wbudowane JRE jest ARM 32-bit. Translator ARM (houdini): "
                        + (hou ? "jest - sprobuje uruchomic, ale moze byc wolno/niestabilnie" : "NIE znaleziono - Java prawdopodobnie sie nie uruchomi"));
            }

            java.util.ArrayList<String> cmd = new java.util.ArrayList<String>();
            cmd.add(java.getAbsolutePath());
            cmd.add("-Xms" + Math.max(32, ram / 2) + "M");
            cmd.add("-Xmx" + ram + "M");
            cmd.add("-XX:-UsePerfData");
            cmd.add("-XX:ErrorFile=" + new File(dir, "hs_err.log").getAbsolutePath());
            if (x86jre) {   // JRE x86 ma tylko VM "server" - ograniczamy do C1 i lekkiego GC (slaby tablet)
                cmd.add("-XX:TieredStopAtLevel=1");
                cmd.add("-XX:+UseSerialGC");
                cmd.add("-XX:ReservedCodeCacheSize=48m");
            }
            cmd.add("-Dfile.encoding=UTF-8");
            cmd.add("-Djava.io.tmpdir=" + new File(dir, "tmp").getAbsolutePath());
            cmd.add("-jar"); cmd.add(jar.getName()); cmd.add("nogui");
            ProcessBuilder pb = new ProcessBuilder(cmd);
            new File(dir, "tmp").mkdirs();
            pb.directory(dir);
            pb.redirectErrorStream(true);
            Map<String, String> env = pb.environment();
            env.put("JAVA_HOME", home.getAbsolutePath());
            String lib = libPath(home);
            String old = env.get("LD_LIBRARY_PATH");
            env.put("LD_LIBRARY_PATH", old == null ? lib : lib + ":" + old);
            env.put("HOME", dir.getAbsolutePath());

            new File(dir, "hs_err.log").delete();
            startMs = System.currentTimeMillis();
            log("[app] start: " + java + " -Xmx" + ram + "M -jar " + jar.getName());
            proc = pb.start();
            state();

            BufferedReader br = new BufferedReader(new InputStreamReader(proc.getInputStream(), "UTF-8"));
            String line;
            while ((line = br.readLine()) != null) log(line);
            int code = proc.waitFor();
            log("[app] serwer zakonczony, kod " + code);
            if (code != 0 && code != 143 && System.currentTimeMillis() - startMs < 60000) diag(java, home, dir);
            if (code == 137 || code == 9)
                log("[app] Android ubil proces (brak pamieci RAM) - zmniejsz pole RAM (MB), np. do 192-256");
            else if (code == 134 || code == 139 || code == 132 || code == 4)
                log("[app] Java sie wywalila (natywny blad) - zrob zrzut tej konsoli i wyslij; sprobuj tez mniejszego RAM");
            else if (code == 126 || code == 127)
                log("[app] nie mozna uruchomic java (brak biblioteki/uprawnien lub zla architektura) - kliknij Instaluj jeszcze raz");
        } catch (Throwable e) {
            log("[app] blad: " + e);
        } finally {
            proc = null;
            starting = false;
            state();
            if (wl != null && wl.isHeld()) wl.release();
            stopForeground(true);
            stopSelf();
        }
    }

    /** Lagodne zatrzymanie: komenda stop, a po 20 s ubicie procesu. */
    public static void stopServer() {
        final Process p = proc;
        if (p == null) return;
        sendCommand("stop");
        new Thread(new Runnable() { public void run() {
            try { Thread.sleep(20000); } catch (InterruptedException ignored) {}
            if (proc == p) { log("[app] wymuszam zamkniecie"); p.destroy(); }
        }}).start();
    }

    private static String sh(String... cmd) {
        try {
            ProcessBuilder b = new ProcessBuilder(cmd);
            b.redirectErrorStream(true);
            Process q = b.start();
            BufferedReader r = new BufferedReader(new InputStreamReader(q.getInputStream(), "UTF-8"));
            StringBuilder sb = new StringBuilder(); String l; int n = 0;
            while ((l = r.readLine()) != null && n++ < 200) sb.append(l).append('\n');
            q.waitFor();
            return sb.toString();
        } catch (Throwable e) { return "(blad: " + e + ")\n"; }
    }

    /** Diagnostyka po nieudanym starcie Javy: test -version, logcat (komunikaty linkera), translator ARM. */
    private void diag(File java, File home, File dir) {
        try {
            log("[diag] ---- DIAGNOSTYKA (zrob zrzut ekranu tej konsoli) ----");
            log("[diag] /system/lib/arm: " + (new File("/system/lib/arm/libc.so").exists() ? "jest libc.so" : "BRAK libc.so"));
            log("[diag] binfmt arm_exe: " + new File("/proc/sys/fs/binfmt_misc/arm_exe").exists()
                    + ", houdini: " + new File("/system/bin/houdini").exists());
            String lib = libPath(home);
            String[][] tests = {
                {java.getAbsolutePath(), "-version"},
                {java.getAbsolutePath(), "-Xint", "-Xmx64M", "-Xss512k", "-XX:+UseSerialGC", "-version"},
            };
            for (String[] t : tests) {
                ProcessBuilder b = new ProcessBuilder(t);
                b.redirectErrorStream(true);
                b.environment().put("JAVA_HOME", home.getAbsolutePath());
                b.environment().put("LD_LIBRARY_PATH", lib);
                Process q = b.start();
                BufferedReader r = new BufferedReader(new InputStreamReader(q.getInputStream(), "UTF-8"));
                StringBuilder sb = new StringBuilder(); String l;
                while ((l = r.readLine()) != null) sb.append(l).append(" | ");
                int c = q.waitFor();
                log("[diag] " + java.getName() + " " + t[1] + (t.length > 2 ? " ..." : "") + " -> kod " + c + " " + sb);
            }
            File hs = new File(dir, "hs_err.log");
            if (hs.isFile()) {
                log("[diag] --- hs_err.log (raport awarii JVM) ---");
                BufferedReader hr = new BufferedReader(new InputStreamReader(new java.io.FileInputStream(hs), "UTF-8"));
                try {
                    String hl; int hn = 0; boolean nat = false, st = false;
                    while ((hl = hr.readLine()) != null && hn < 60) {
                        if (hl.startsWith("Native frames")) { nat = true; hn += 0; }
                        if (hl.startsWith("#") || hl.startsWith("siginfo") || hl.startsWith("Stack:") || hl.startsWith("Java frames")) { log("[hs] " + hl); hn++; }
                        else if (nat && (hl.startsWith("C") || hl.startsWith("V") || hl.startsWith("j") || hl.startsWith("v") || hl.startsWith("[") || hl.startsWith("J"))) { log("[hs] " + hl); hn++; }
                        else if (hl.length() == 0) nat = false;
                    }
                } finally { hr.close(); }
                hs.delete();
            }
            String lc = sh("logcat", "-d", "-v", "brief", "-t", "300");
            int shown = 0;
            for (String l : lc.split("\n")) {
                String lo = l.toLowerCase();
                if (lo.contains("linker") || lo.contains("dlopen") || lo.contains("cannot") || lo.contains("houdini")
                        || lo.contains("java") || lo.contains("libjvm") || lo.contains("libjli") || lo.contains("signal")
                        || lo.contains("fatal") || lo.contains("abort") || lo.contains("libc")) {
                    log("[logcat] " + l); if (++shown >= 25) break;
                }
            }
            if (shown == 0) log("[diag] logcat: brak istotnych wpisow");
            log("[diag] ---- KONIEC DIAGNOSTYKI ----");
        } catch (Throwable e) { log("[diag] blad diagnostyki: " + e); }
    }
}
