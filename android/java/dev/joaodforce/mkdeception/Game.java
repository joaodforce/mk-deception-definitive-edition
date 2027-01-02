package dev.joaodforce.mkdeception;

import android.content.pm.ApplicationInfo;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.net.wifi.WifiManager;
import java.nio.ByteBuffer;
import org.libsdl.app.SDLActivity;

/** The game's window. Nearly everything is SDL's; this adds how it is started and draws the signs of the touch buttons. */
public class Game extends SDLActivity {
    @Override protected String[] getLibraries() { return new String[] {"SDL3", "main"}; }

    /** Tests give the game its options here: am start -n .../.Game --es args "MKD_LATE=1 --screen 1". Only a build made for tests listens,
        and it makes no sound unless asked to with SDL_AUDIODRIVER=aaudio. */
    @Override protected String[] getArguments() {
        String said = getIntent() == null ? null : getIntent().getStringExtra("args");
        boolean tests = (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0;
        return !tests ? new String[0] : ("SDL_AUDIODRIVER=dummy " + (said == null ? "" : said)).trim().split("\\s+");
    }

    /** Whoever looks for a match on the local network asks everybody at once, and many phones do not listen to that unless an app says so. */
    private WifiManager.MulticastLock listens;
    @Override protected void onStart() {
        super.onStart();
        if (listens == null) {
            WifiManager wifi = (WifiManager)getApplicationContext().getSystemService(WIFI_SERVICE);
            if (wifi == null) return;
            listens = wifi.createMulticastLock("MKDeception"); listens.setReferenceCounted(false);
        }
        listens.acquire();
    }
    @Override protected void onStop() { if (listens != null) listens.release(); super.onStop(); }

    /** What src/pen_android.h wrote down, one step in a line, becomes a picture in pixels. */
    public void drawSigns(String said, ByteBuffer pixels, int w, int h, float across, float down) {
        Bitmap picture = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
        Canvas c = new Canvas(picture);
        c.scale(w / across, h / down);
        Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG), line = new Paint(Paint.ANTI_ALIAS_FLAG), text = new Paint(Paint.ANTI_ALIAS_FLAG);
        line.setStyle(Paint.Style.STROKE); line.setStrokeJoin(Paint.Join.ROUND); line.setStrokeCap(Paint.Cap.ROUND);
        text.setTextAlign(Paint.Align.CENTER); text.setTypeface(Typeface.create(Typeface.DEFAULT, Typeface.BOLD));
        Path path = new Path();
        for (String step : said.split("\n")) {
            String[] p = step.split(" ", 7);
            float[] v = new float[4];
            for (int i = 0; i < 4 && i + 1 < p.length; i++) v[i] = Float.parseFloat(p[i + 1]);
            switch (p[0].charAt(0)) {
            case 'F': fill.setColor(color(v)); break;
            case 'S': line.setColor(color(v)); break;
            case 'W': line.setStrokeWidth(v[0]); break;
            case 'M': path.moveTo(v[0], down - v[1]); break;
            case 'L': path.lineTo(v[0], down - v[1]); break;
            case 'Z': path.close(); break;
            case 'O': path.addOval(new RectF(v[0], down - v[1] - v[3], v[0] + v[2], down - v[1]), Path.Direction.CW); break;
            case 'R': path.addRect(new RectF(v[0], down - v[1] - v[3], v[0] + v[2], down - v[1]), Path.Direction.CW); break;
            case 's': c.drawPath(path, line); path.reset(); break;
            case 'f': c.drawPath(path, fill); path.reset(); break;
            case 'b': c.drawPath(path, fill); c.drawPath(path, line); path.reset(); break;
            case 'T': {
                Rect tall = new Rect();
                text.setTextSize(v[2]);
                float wide = text.measureText(p[6]), room = Float.parseFloat(p[5]);
                if (wide > room) text.setTextSize(v[2] * room / wide);
                text.getTextBounds("H", 0, 1, tall);
                text.setColor(color(new float[] {v[3], v[3], v[3], 1}));
                c.drawText(p[6], v[0], down - v[1] + tall.height() / 2f, text);
                break;
            }
            }
        }
        picture.copyPixelsToBuffer(pixels);
        picture.recycle();
    }
    private static int color(float[] v) {
        return Math.round(v[3] * 255) << 24 | Math.round(v[0] * 255) << 16 | Math.round(v[1] * 255) << 8 | Math.round(v[2] * 255);
    }
}
