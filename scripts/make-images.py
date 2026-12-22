# make-images.py FONT_DIR [SHOT_DIR]: draws the README's pictures into docs/.
#   docs/x3inferno-title.png, -icon.png, -cover.png   by the x3-brand skill's x3brand.py
#   docs/x3inferno-menu.png                the menu, laid out as src/menu.cpp's paint() draws it, in Segoe UI
#   docs/x3inferno-example-*.png           from the user's own screenshots in SHOT_DIR (8.jpg ... 15.jpg,
#                                          which are not kept in the repository), cropped and framed
# FONT_DIR is x3Vice's assets/fonts (only the menu needs none of it). Needs Pillow.
import os, subprocess, sys, tempfile
from PIL import Image, ImageDraw, ImageFont

here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
docs = os.path.join(here, 'docs')
os.makedirs(docs, exist_ok=True)
BRAND = r'I:\VI\.claude\skills\x3-brand\scripts\x3brand.py'
TAGLINE = 'Plane crashes that burn and smoke for minutes'
out = lambda name: os.path.join(docs, 'x3inferno-%s.png' % name)
brand = lambda *a: subprocess.run([sys.executable, BRAND, *a], check=True)
BACK, ACCENT, TEXT, DIM = (8, 10, 14), (0, 140, 255), (235, 240, 248), (130, 142, 160)

brand('title', 'x3Inferno', TAGLINE, out('title'))
brand('icon', out('icon'),  # a flame over a line of ground
      'blue:262,52 348,170 318,206 398,300 398,378 338,440 174,440 114,378 114,292 184,188 212,236',
      'black:258,268 318,344 318,392 292,420 222,420 196,392 196,340', 'white:72,456 400,456 440,480 72,480')

# --- the menu, at twice its size on a 1080-line screen ---
S = 2
WIDTH, HEADER, ROW, FOOTER = 460, 46, 34, 30
rows = [('Wrecks burn and smoke', 'ON'), ('Helicopters too', 'ON'), ('Burn time', '‹ 180 s ›'), ('Fire and smoke size', '‹ 100% ›'),
        ('Fireball length', '‹ 300% ›'), ('Explosion smoke hangs', '‹ 500% ›'), ('Explosion smoke grows to', '‹ 250% ›'),
        ('Test: blow up a plane nearby', 'Enter')]
win = os.path.join(os.environ['WINDIR'], 'Fonts')
row_font = ImageFont.truetype(os.path.join(win, 'seguisb.ttf'), 17 * S)
head_font = ImageFont.truetype(os.path.join(win, 'segoeuiz.ttf'), 22 * S)
height = HEADER + len(rows) * ROW + FOOTER
menu = Image.new('RGB', (WIDTH * S, height * S), BACK)
d = ImageDraw.Draw(menu)
px = lambda v: v * S
d.rectangle([0, 0, px(4) - 1, px(height)], fill=ACCENT)
d.rectangle([px(4), px(HEADER) - px(2), px(WIDTH), px(HEADER) - 1], fill=ACCENT)
def middle(text, font, top, bottom, left=None, right=None, fill=TEXT):
    box = d.textbbox((0, 0), text, font=font)
    y = (top + bottom) / 2 - (box[1] + box[3]) / 2
    d.text((left if left is not None else right - box[2], y), text, font=font, fill=fill)
middle('x3Inferno', head_font, 0, px(HEADER - 2), left=px(18), fill=ACCENT)
middle('0.1.0', row_font, 0, px(HEADER - 2), right=px(WIDTH - 14), fill=DIM)
for i, (label, value) in enumerate(rows):
    top, bottom = px(HEADER + i * ROW), px(HEADER + (i + 1) * ROW)
    if i == 0:
        d.rectangle([px(4), top, px(WIDTH), bottom - 1], fill=ACCENT)
    middle(label, row_font, top, bottom, left=px(18), fill=(0, 0, 0) if i == 0 else TEXT)
    middle(value, row_font, top, bottom, right=px(WIDTH - 14), fill=(0, 0, 0) if i == 0 else ACCENT)
middle('↑↓ move    ←→ change    INSERT close', row_font, px(height - FOOTER), px(height), left=px(18), fill=DIM)
menu.save(out('menu'))

# --- the examples ---
if len(sys.argv) > 2:
    shots, tmp = sys.argv[2], tempfile.mkdtemp()
    def crop(n, box=None, ratio=16 / 9):
        # Off come the viewer's border and the status line under the picture; then the box, as
        # fractions (left, top, right, bottom), and the middle of that at the ratio.
        im = Image.open(os.path.join(shots, '%d.jpg' % n)).convert('RGB')
        w, h = im.size
        im = im.crop((6, 6, w - 6, h - 40))
        w, h = im.size
        if box:
            im = im.crop((int(box[0] * w), int(box[1] * h), int(box[2] * w), int(box[3] * h)))
            w, h = im.size
        if w / h > ratio:
            cut = int(w - h * ratio) // 2
            im = im.crop((cut, 0, w - cut, h))
        else:
            cut = int(h - w / ratio)
            im = im.crop((0, 0, w, h - cut))  # the sky stays, the foreground goes
        path = os.path.join(tmp, '%d.png' % n)
        im.save(path)
        return path
    brand('frame', out('example-1'), '--title', 'An airliner down on the apron', crop(14))
    brand('frame', out('example-2'), '--title', 'Fire along the wreck, smoke above it', crop(15))
    brand('strip', out('example-3'), '--title', 'Seen from near and far',
          crop(13, ratio=4 / 3), 'Near|a line of fire',
          crop(9, ratio=4 / 3), 'Further|a leaning column',
          crop(10, (0.25, 0.1, 0.75, 0.75), ratio=4 / 3), 'Far off|still in sight')
    brand('cover', 'x3Inferno', TAGLINE, out('cover'), '--image', crop(14), '--inset', out('menu'))
print('wrote', docs)
