package org.androidsnow.installer;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.DialogInterface;
import android.net.LocalSocket;
import android.net.LocalSocketAddress;
import android.os.Bundle;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStreamReader;

public class MainActivity extends Activity {
    private Button mUpdate;
    private Button mErase;
    private TextView mLog;
    private ScrollView mScroll;
    private boolean mBusy;
    private boolean mInstalled;

    @Override
    protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        LinearLayout column = new LinearLayout(this);
        column.setOrientation(LinearLayout.VERTICAL);
        int pad = (int) (24 * getResources().getDisplayMetrics().density);
        column.setPadding(pad, pad, pad, pad);

        TextView intro = new TextView(this);
        intro.setTextSize(16);
        intro.setText("Copies the Android on this USB drive to the Chromebook's internal storage. "
                + "Keep the charger plugged in and the drive connected.");
        column.addView(intro);

        mUpdate = button(column, "Update (keeps apps and files)");
        mUpdate.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                confirmUpdate();
            }
        });
        mErase = button(column, "Install (erases everything)");
        mErase.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                confirmErase();
            }
        });

        mLog = new TextView(this);
        mLog.setTextSize(15);
        mLog.setPadding(0, pad, 0, 0);
        mScroll = new ScrollView(this);
        mScroll.addView(mLog);
        column.addView(mScroll);
        setContentView(column);

        if (BootReceiver.runningFromInternal()) {
            mLog.setText("Android is already running from internal storage.");
            enable(false);
        } else {
            run("check");
        }
    }

    private Button button(LinearLayout column, String text) {
        Button b = new Button(this);
        b.setText(text);
        column.addView(b, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT));
        return b;
    }

    private void enable(boolean on) {
        mUpdate.setEnabled(on && mInstalled);
        mErase.setEnabled(on);
    }

    private void confirmUpdate() {
        new AlertDialog.Builder(this)
                .setTitle("Update the internal Android?")
                .setMessage("Replaces the system with the one on this drive. Apps and files stay.")
                .setPositiveButton("Update", new DialogInterface.OnClickListener() {
                    @Override
                    public void onClick(DialogInterface d, int w) {
                        MainActivity.this.run("update");
                    }
                })
                .setNegativeButton("Cancel", null)
                .show();
    }

    private void confirmErase() {
        final EditText typed = new EditText(this);
        typed.setSingleLine();
        new AlertDialog.Builder(this)
                .setTitle("Erase the internal storage?")
                .setMessage("Every app and file on it is lost. Type ERASE to continue.")
                .setView(typed)
                .setPositiveButton("Erase and install", new DialogInterface.OnClickListener() {
                    @Override
                    public void onClick(DialogInterface d, int w) {
                        if (typed.getText().toString().trim().equals("ERASE")) {
                            MainActivity.this.run("erase");
                        } else {
                            mLog.append("\nNothing written: ERASE was not typed.\n");
                        }
                    }
                })
                .setNegativeButton("Cancel", null)
                .show();
    }

    private void run(final String command) {
        if (mBusy) {
            return;
        }
        mBusy = true;
        enable(false);
        mLog.setText("");
        new Thread(new Runnable() {
            @Override
            public void run() {
                talk(command);
            }
        }).start();
    }

    private void talk(String command) {
            boolean done = false;
            try (LocalSocket socket = new LocalSocket()) {
                socket.connect(new LocalSocketAddress("snow_install",
                        LocalSocketAddress.Namespace.RESERVED));
                socket.getOutputStream().write((command + "\n").getBytes("UTF-8"));
                BufferedReader reply = new BufferedReader(
                        new InputStreamReader(socket.getInputStream(), "UTF-8"));
                String line;
                while ((line = reply.readLine()) != null) {
                    if (line.startsWith("EXIT ")) {
                        done = true;
                        break;
                    }
                    show(line);
                }
            } catch (IOException e) {
                show("STOP: cannot reach the installer service: " + e.getMessage());
            }
            if (!done) {
                show("The installer did not report an end.");
            }
            runOnUiThread(new Runnable() {
                @Override
                public void run() {
                    mBusy = false;
                    enable(true);
                }
            });
    }

    private void show(final String line) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (line.startsWith("Android is installed") || line.startsWith("DONE")) {
                    mInstalled = true;
                }
                mLog.append(line + "\n");
                mScroll.post(new Runnable() {
                    @Override
                    public void run() {
                        mScroll.fullScroll(ScrollView.FOCUS_DOWN);
                    }
                });
            }
        });
    }
}
