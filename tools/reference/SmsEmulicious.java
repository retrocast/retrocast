/* Emulicious's Master System / Game Gear core without a window, for
 * tools/reference/sms_emulicious.py: runs a game from power-on with no input
 * and no BIOS (ours starts the cartridge directly) and writes OUT/NNNNN.ram
 * (the 8 KB of work RAM) and OUT/NNNNN.ppm (the picture) at the given frames.
 *   java -cp Emulicious.jar SmsEmulicious.java ROM sms|gg FRAMES(a,b,...) OUT [BIOS]
 * Uses Emulicious's classes as its own window does (platform.Emulicious:
 * createMasterSystem, createGameGear); https://emulicious.net */
import components.cartridge.SMSCartridge;
import components.input.ButtonInputProvider;
import components.input.SMSButtons;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.OutputStream;
import java.util.HashSet;
import java.util.Set;
import output.SMSDisplayWindow;
import output.SMSSoundOutput;
import platform.DisplayWindow;
import system.GameGear;
import system.MasterSystem;

public class SmsEmulicious {
    public static void main(String[] a) throws IOException {
        boolean gg = a[1].equals("gg");
        Set<Integer> want = new HashSet<>();
        int last = 0;
        for (String f : a[2].split(",")) { int n = Integer.parseInt(f); want.add(n); last = Math.max(last, n); }
        DisplayWindow dw = new DisplayWindow();
        SMSDisplayWindow display = new SMSDisplayWindow(dw, 0, false);
        SMSSoundOutput sound = new SMSSoundOutput(null, 44100, 80, gg ? 2 : 1);
        sound.setSoundEnabled(false);
        MasterSystem m = gg ? new GameGear(display, sound, 0) : new MasterSystem(false, display, sound, 0, false);
        m.setButtons(new SMSButtons(new ButtonInputProvider() {  /* no buttons held */
            public boolean isButtonDown(int b) { return false; }
            public void setButtonMap(int[][] map) {}
            public int[] getButtonMap(int i) { return new int[0]; }
            public void setRequireWindowFocus(boolean b) {}
            public void addButtonListener(ButtonInputProvider.ButtonListener l) {}
            public void removeButtonListener(ButtonInputProvider.ButtonListener l) {}
        }));
        if (a.length > 4) m.setBIOS(new SMSCartridge(a[4], null));  /* optional: the console's BIOS runs first */
        m.insertCartridge(new SMSCartridge(a[0], null));
        m.reset();
        for (int f = 1; f <= last; f++) {
            m.execute(m.getCyclesPerFrame());
            if (!want.contains(f)) continue;
            try (OutputStream o = new FileOutputStream(String.format("%s/%05d.ram", a[3], f))) {
                int[] ram = m.getRAM();
                for (int i = 0; i < 0x2000; i++) o.write(ram[i]);
            }
            int w = 342, h = 262;  /* a whole NTSC line by every line (PAL: 313), as getPixels lays it out */
            int[] px = new int[w * h];
            display.getPixels(px);
            try (OutputStream o = new java.io.BufferedOutputStream(new FileOutputStream(String.format("%s/%05d.ppm", a[3], f)))) {
                o.write(String.format("P6\n%d %d\n255\n", w, h).getBytes());
                for (int c : px) { o.write(c >> 16 & 255); o.write(c >> 8 & 255); o.write(c & 255); }
            }
        }
        System.exit(0);
    }
}
