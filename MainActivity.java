package fr.vaultex.chantonne;

import android.Manifest;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.media.AudioFormat;
import android.media.AudioRecord;
import android.media.MediaRecorder;
import android.net.Uri;
import android.os.Bundle;
import android.view.Gravity;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;

import java.io.ByteArrayOutputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;

public class MainActivity extends Activity {
    private static final int RATE = 44100;
    private static final int MAX_BYTES = RATE * 2 * 120;

    private Button record, resend;
    private TextView status;
    private GradientDrawable circle;
    private volatile boolean recording;
    private byte[] lastTake;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setGravity(Gravity.CENTER);
        root.setBackgroundColor(0xff14052e);
        root.setPadding(48, 48, 48, 48);

        TextView title = text("CHANTONNE", 32, 0xff23e6ff);
        status = text("", 18, Color.WHITE);

        circle = new GradientDrawable();
        circle.setShape(GradientDrawable.OVAL);
        circle.setColor(0xffff2fa8);
        record = new Button(this);
        record.setBackground(circle);
        record.setTextColor(Color.WHITE);
        record.setTextSize(24);
        record.setText("REC");
        record.setOnClickListener(v -> toggle());

        resend = new Button(this);
        resend.setText("Renvoyer la derniere prise");
        resend.setVisibility(View.GONE);
        resend.setOnClickListener(v -> send());

        int size = (int) (getResources().getDisplayMetrics().density * 220);
        LinearLayout.LayoutParams big = new LinearLayout.LayoutParams(size, size);
        big.setMargins(0, 64, 0, 64);

        root.addView(title);
        root.addView(record, big);
        root.addView(status);
        root.addView(resend);
        setContentView(root);

        showReady();
        pair(getIntent());
    }

    private TextView text(String s, int size, int color) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(size);
        t.setTextColor(color);
        t.setGravity(Gravity.CENTER);
        return t;
    }

    private SharedPreferences prefs() {
        return getSharedPreferences("pc", MODE_PRIVATE);
    }

    private void showReady() {
        status.setText(prefs().contains("h")
                ? "Touche le bouton et chantonne"
                : "Scanne le 2e QR code de Chantonne avec l'appareil photo");
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        pair(intent);
    }

    /* Lien chantonne://pair : on demande confirmation avant d'enregistrer le PC. */
    private void pair(Intent intent) {
        Uri uri = intent == null ? null : intent.getData();
        if (uri == null || !"chantonne".equals(uri.getScheme())) return;
        final String host = uri.getQueryParameter("h");
        final String port = uri.getQueryParameter("p");
        final String code = uri.getQueryParameter("c");
        intent.setData(null);
        if (host == null || port == null || code == null
                || !host.matches("[0-9.]+") || !port.matches("[0-9]+") || !code.matches("[0-9]+")) return;
        new AlertDialog.Builder(this)
                .setTitle("Associer ce PC ?")
                .setMessage("Tes prises seront envoyees a " + host)
                .setPositiveButton("Oui", (d, w) -> {
                    prefs().edit().putString("h", host).putString("p", port).putString("c", code).apply();
                    showReady();
                })
                .setNegativeButton("Non", null)
                .show();
    }

    private void toggle() {
        if (recording) {
            recording = false;
            return;
        }
        if (checkSelfPermission(Manifest.permission.RECORD_AUDIO) != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(new String[] { Manifest.permission.RECORD_AUDIO }, 1);
            return;
        }
        recording = true;
        record.setText("STOP");
        circle.setColor(0xffc62828);
        resend.setVisibility(View.GONE);
        new Thread(this::capture).start();
    }

    private void capture() {
        int buffer = Math.max(8192, AudioRecord.getMinBufferSize(RATE,
                AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_16BIT));
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        AudioRecord mic = null;
        try {
            mic = new AudioRecord(MediaRecorder.AudioSource.VOICE_RECOGNITION, RATE,
                    AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_16BIT, buffer * 2);
            mic.startRecording();
            byte[] chunk = new byte[4096];
            long start = System.currentTimeMillis();
            while (recording && out.size() < MAX_BYTES) {
                int n = mic.read(chunk, 0, chunk.length);
                if (n <= 0) break;
                out.write(chunk, 0, n);
                final long s = (System.currentTimeMillis() - start) / 1000;
                runOnUiThread(() -> status.setText("Enregistrement... " + s + " s"));
            }
            mic.stop();
        } catch (RuntimeException e) {
            runOnUiThread(() -> status.setText("Micro indisponible"));
        } finally {
            if (mic != null) mic.release();
        }
        recording = false;
        runOnUiThread(() -> {
            record.setText("REC");
            circle.setColor(0xffff2fa8);
            if (out.size() > 0) {
                lastTake = out.toByteArray();
                send();
            }
        });
    }

    private void send() {
        if (lastTake == null) return;
        if (!prefs().contains("h")) {
            status.setText("Associe d'abord ton PC avec le QR code");
            resend.setVisibility(View.VISIBLE);
            return;
        }
        final byte[] take = lastTake;
        final String url = "http://" + prefs().getString("h", "") + ":" + prefs().getString("p", "")
                + "/take?c=" + prefs().getString("c", "");
        status.setText("Envoi...");
        resend.setVisibility(View.GONE);
        new Thread(() -> {
            String result;
            try {
                HttpURLConnection c = (HttpURLConnection) new URL(url).openConnection();
                c.setConnectTimeout(5000);
                c.setReadTimeout(15000);
                c.setRequestMethod("POST");
                c.setDoOutput(true);
                c.setRequestProperty("Content-Type", "application/octet-stream");
                c.setFixedLengthStreamingMode(take.length);
                try (OutputStream o = c.getOutputStream()) {
                    o.write(take);
                }
                result = c.getResponseCode() == 200 ? "Prise envoyee !" : "Refuse par le PC : rescanne le QR code";
                c.disconnect();
            } catch (Exception e) {
                result = "PC introuvable : verifie le Wi-Fi et que Chantonne est ouvert";
            }
            final String message = result;
            runOnUiThread(() -> {
                status.setText(message);
                resend.setVisibility(View.VISIBLE);
            });
        }).start();
    }

    @Override
    protected void onStop() {
        recording = false;
        super.onStop();
    }
}
