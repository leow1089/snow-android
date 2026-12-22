package org.androidsnow.installer;

import android.content.BroadcastReceiver;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;

import java.io.BufferedReader;
import java.io.FileReader;
import java.io.IOException;

/** Shows the app only when Android was started from the USB drive. */
public class BootReceiver extends BroadcastReceiver {
    @Override
    public void onReceive(Context context, Intent intent) {
        int state = runningFromInternal()
                ? PackageManager.COMPONENT_ENABLED_STATE_DISABLED
                : PackageManager.COMPONENT_ENABLED_STATE_DEFAULT;
        context.getPackageManager().setComponentEnabledSetting(
                new ComponentName(context, MainActivity.class), state,
                PackageManager.DONT_KILL_APP);
    }

    static boolean runningFromInternal() {
        try (BufferedReader mounts = new BufferedReader(new FileReader("/proc/mounts"))) {
            String line;
            while ((line = mounts.readLine()) != null) {
                String[] field = line.split(" ");
                if (field.length > 1 && field[1].equals("/system")) {
                    return field[0].contains("12200000.dwmmc0");
                }
            }
        } catch (IOException e) {
            return false;
        }
        return false;
    }
}
