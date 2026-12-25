package io.github.glitcherog.ssxuniverse;

import android.content.pm.ApplicationInfo;

import org.libsdl.app.SDLActivity;

/** SDL's activity, starting the launcher: all of it, SDL included, is in libmain.so. */
public class LauncherActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] {"main"};
    }

    /**
     * The program's command line, for test runs of a debuggable build only, as any app may start this one:
     * adb shell am start -n io.github.glitcherog.ssxuniverse/.LauncherActivity --es args "'--settings=display --log'"
     */
    @Override
    protected String[] getArguments() {
        boolean debuggable = (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0;
        String args = debuggable ? getIntent().getStringExtra("args") : null;
        return args == null || args.trim().isEmpty() ? new String[0] : args.trim().split("\\s+");
    }
}
