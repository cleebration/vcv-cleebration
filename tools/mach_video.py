# Demo-Video „Tango-Quartett“: Titel → Fahrt über alle 19 Module → Schlusskarte, Ton = Offline-Render der Klangkerne.
# Aufruf: im Ordner mit quartett.wav (aus tools/render_quartett.cpp): python3 tools/mach_video.py <Ordner mit Modulbildern aus „Rack -t 2“>
import subprocess, sys
from PIL import Image, ImageDraw, ImageFont

B = sys.argv[1]  # Ordner mit den Modulbildern
W, H, FPS = 1920, 1080, 30
BG = (22, 23, 27)
ORDER = ['Blende', 'Ton', 'Sieb', 'Bogen', 'Pegel', 'Takt', 'Welle', 'Schritte', 'Leiter', 'Tango', 'Zufall',
         'Akkord', 'Dirigent', 'Balg', 'Saite', 'Echo', 'Raum', 'Mitschnitt', 'Bruecke']
F = '/usr/share/fonts/opentype/inter/'
fb = lambda s: ImageFont.truetype(F + 'Inter-Bold.otf', s)
fr = lambda s: ImageFont.truetype(F + 'Inter-Regular.otf', s)

ims = [Image.open(B + '/' + o + '.png').convert('RGB') for o in ORDER]
gap = 4
strip = Image.new('RGB', (sum(i.width for i in ims) + gap * (len(ims) - 1), ims[0].height), BG)
x = 0
for i in ims:
    strip.paste(i, (x, 0))
    x += i.width + gap
sh = 820
strip = strip.resize((round(strip.width * sh / strip.height), sh), Image.LANCZOS)
strip.save('strip.png')

FAM = [('STIMME', (242, 158, 56)), ('ZEIT', (92, 200, 184)), ('WERK', (199, 155, 242)), ('KLANG', (239, 138, 109)), ('BRÜCKE', (111, 168, 242))]

def karte(name, zeilen):
    c = Image.new('RGB', (W, H), BG)
    d = ImageDraw.Draw(c)
    y = 330
    for text, font, farbe in zeilen:
        w = d.textlength(text, font=font)
        d.text(((W - w) / 2, y), text, font=font, fill=farbe)
        y += font.size * 1.45
    # Familienstreifen
    bw = 160
    x0 = (W - bw * 5 - 20 * 4) / 2
    for k, (n, col) in enumerate(FAM):
        xx = x0 + k * (bw + 20)
        d.rectangle([xx, 800, xx + bw, 806], fill=col)
        w = d.textlength(n, font=fb(22))
        d.text((xx + (bw - w) / 2, 820), n, font=fb(22), fill=col)
    c.save(name)

karte('titel.png', [('cleebration Rack', fb(110), (240, 240, 245)),
                    ('Ein Trigger – ein ganzes Stück', fr(54), (190, 190, 200)),
                    ('Tango-Quartett · 19 Module für VCV Rack 2', fr(38), (140, 140, 150))])
karte('ende.png', [('cleebration Rack', fb(96), (240, 240, 245)),
                   ('19 Module für VCV Rack 2 · gratis · Open Source', fr(48), (190, 190, 200)),
                   ('Drück START am Dirigenten – der Rest spielt von selbst.', fr(38), (140, 140, 150))])

dauer = float(subprocess.check_output(['ffprobe', '-v', 'error', '-show_entries', 'format=duration', '-of', 'csv=p=0', 'quartett.wav']))
T1, T3 = 5.0, 7.0
T2 = dauer - T1 - T3 + 1.0  # 0,5 s Überblendung je Seite
weg = strip.width - W
y0 = (H - sh) // 2
flt = (
    f"[1:v]scale={W}:{H},setsar=1,format=yuv420p,trim=0:{T1},setpts=PTS-STARTPTS[a];"
    f"color=c=0x16171b:s={W}x{H}:r={FPS}:d={T2}[bg];"
    f"[bg][2:v]overlay=x='-{weg}*(0.5-0.5*cos(PI*t/{T2}))':y={y0}:shortest=0,format=yuv420p[b];"
    f"[3:v]scale={W}:{H},setsar=1,format=yuv420p,trim=0:{T3},setpts=PTS-STARTPTS[c];"
    f"[a][b]xfade=transition=fade:duration=0.5:offset={T1 - 0.5}[ab];"
    f"[ab][c]xfade=transition=fade:duration=0.5:offset={T1 + T2 - 1.0}[v];"
    f"[0:a]afade=t=out:st={dauer - 2.0}:d=2,aresample=48000[au]"
)
cmd = ['ffmpeg', '-y', '-v', 'error', '-i', 'quartett.wav',
       '-loop', '1', '-framerate', str(FPS), '-t', str(T1), '-i', 'titel.png',
       '-loop', '1', '-framerate', str(FPS), '-t', str(T2), '-i', 'strip.png',
       '-loop', '1', '-framerate', str(FPS), '-t', str(T3), '-i', 'ende.png',
       '-filter_complex', flt, '-map', '[v]', '-map', '[au]',
       '-c:v', 'libx264', '-preset', 'veryfast', '-crf', '20', '-r', str(FPS),
       '-c:a', 'aac', '-b:a', '192k', '-movflags', '+faststart', '-shortest', 'Demo-Video Tango-Quartett.mp4']
subprocess.run(cmd, check=True)
print('fertig', dauer)
