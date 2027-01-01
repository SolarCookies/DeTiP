package com.detip.game;

import android.Manifest;
import android.content.ActivityNotFoundException;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.Settings;

import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.net.UnknownHostException;
import java.nio.ByteBuffer;

import javax.net.ssl.SSLHandshakeException;
import javax.net.ssl.SSLPeerUnverifiedException;

/** The app's one screen: SDL's activity, which runs the program's main on a thread of its own (docs/native_android.md). */
public class DetipActivity extends SDLActivity {
    /** The string extra whose words are the program's command line: adb shell am start -n ... --es args "--fps on". */
    private static final String ARGUMENTS = "args";

    /** What httpsRequest answers in the status' place when there was no answer. */
    private static final int NO_ANSWER = -1;
    private static final int NO_SERVER = -2;
    private static final int BAD_CERTIFICATE = -3;

    /** Held while the game is in front: the phone's Wi-Fi then passes on the broadcasts System Link finds games with. */
    private WifiManager.MulticastLock broadcasts;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        // Makes the folder the player copies the game's content into, there from the first start on.
        getExternalFilesDir(null);
        super.onCreate(savedInstanceState);
        WifiManager wifi = (WifiManager) getApplicationContext().getSystemService(Context.WIFI_SERVICE);
        if (wifi != null) {
            broadcasts = wifi.createMulticastLock("DeTiP");
            broadcasts.setReferenceCounted(false);
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (broadcasts != null) {
            broadcasts.acquire();
        }
    }

    @Override
    protected void onPause() {
        if (broadcasts != null) {
            broadcasts.release();
        }
        super.onPause();
    }

    /**
     * One request over HTTPS: the status as four bytes, the highest first, then the body. Waits for the answer. Called by RexLiveless
     * (thirdparty/RexLiveless/src/http_tls_android.cpp) on threads of its own.
     */
    public static byte[] httpsRequest(String method, String url, String token, String contentType, byte[] body, int timeoutMs) {
        HttpURLConnection connection = null;
        try {
            connection = (HttpURLConnection) new URL(url).openConnection();
            connection.setRequestMethod(method);
            connection.setConnectTimeout(timeoutMs);
            connection.setReadTimeout(timeoutMs);
            connection.setUseCaches(false);
            if (!token.isEmpty()) {
                connection.setRequestProperty("Authorization", "Bearer " + token);
            }
            if (body.length > 0 || method.equals("POST") || method.equals("PUT")) {
                connection.setRequestProperty("Content-Type", contentType);
                connection.setDoOutput(true);
                connection.setFixedLengthStreamingMode(body.length);
                connection.getOutputStream().write(body);
            }
            int status = connection.getResponseCode();
            return answer(status, readAll(status >= HttpURLConnection.HTTP_BAD_REQUEST ? connection.getErrorStream() : connection.getInputStream()));
        } catch (UnknownHostException unknown) {
            return answer(NO_SERVER, new byte[0]);
        } catch (SSLHandshakeException | SSLPeerUnverifiedException refused) {
            return answer(BAD_CERTIFICATE, new byte[0]);
        } catch (IOException failed) {
            return answer(NO_ANSWER, new byte[0]);
        } finally {
            if (connection != null) {
                connection.disconnect();
            }
        }
    }

    private static byte[] answer(int status, byte[] body) {
        return ByteBuffer.allocate(Integer.BYTES + body.length).putInt(status).put(body).array();
    }

    /** All of a stream, which is null for an answer without a body. */
    private static byte[] readAll(InputStream stream) throws IOException {
        ByteArrayOutputStream all = new ByteArrayOutputStream();
        if (stream != null) {
            byte[] part = new byte[16384];
            for (int read = stream.read(part); read != -1; read = stream.read(part)) {
                all.write(part, 0, read);
            }
        }
        return all.toByteArray();
    }

    @Override
    protected SDLSurface createSDLSurface(Context context) {
        return new DetipSurface(context);
    }

    /** The height in pixels the game draws at, 0 for the screen's own. Called by the program (platform_android.cpp). */
    public void setSurfaceLines(int lines) {
        runOnUiThread(() -> {
            if (mSurface != null) {
                ((DetipSurface) mSurface).setLines(lines);
            }
        });
    }

    /** The storage all apps share, null while the player has not allowed it. Called by the program (platform_android.cpp). */
    public String sharedStorage() {
        boolean isAllowed = Build.VERSION.SDK_INT >= Build.VERSION_CODES.R ? Environment.isExternalStorageManager() : checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED;
        return isAllowed ? Environment.getExternalStorageDirectory().getPath() : null;
    }

    /** Asks the player for it: from Android 11 on a page of the system's settings, before that a question. Called by the program. */
    public void askForSharedStorage() {
        runOnUiThread(() -> {
            if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R) {
                requestPermissions(new String[] {Manifest.permission.WRITE_EXTERNAL_STORAGE}, 0);
                return;
            }
            try {
                startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION, Uri.parse("package:" + getPackageName())));
            } catch (ActivityNotFoundException missing) {
                startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));  // the list of all apps
            }
        });
    }

    @Override
    protected String[] getLibraries() {
        return new String[] {"detip_native"};
    }

    @Override
    protected String getMainFunction() {
        return "main";
    }

    @Override
    protected String[] getArguments() {
        String arguments = getIntent().getStringExtra(ARGUMENTS);
        return arguments == null || arguments.trim().isEmpty() ? new String[0] : arguments.trim().split("\\s+");
    }
}
