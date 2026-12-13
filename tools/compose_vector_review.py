#!/usr/bin/env python3
"""Compose review artifacts from real SDL captures (optional Pillow dependency)."""
from pathlib import Path
import argparse
import json
import shutil
from PIL import Image, ImageDraw, ImageFont

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--input', type=Path, default=Path('build/vector-v3-review'))
parser.add_argument('--output', type=Path, default=Path('docs/vector-v3'))
args = parser.parse_args()
root, out = args.input, args.output
out.mkdir(parents=True, exist_ok=True)
for path in root.glob('*.bmp'):
    Image.open(path).save(path.with_suffix('.png'))
for name in ['reference', 'native', 'messages', 'contacts', 'map', 'settings']:
    shutil.copyfile(root / (name + '.png'), out / (name + '-1280x720.png'))
try:
    font = ImageFont.truetype('DejaVuSans.ttf', 18)
except OSError:
    font = ImageFont.load_default()
comparison = Image.new('RGB', (2560, 756), '#06050a')
draw = ImageDraw.Draw(comparison)
draw.text((24, 7), 'HTML ORIGINAL — panneau normalisé à 1280 × 720', font=font, fill='#c4a1ff')
draw.text((1304, 7), 'LVGL NATIF — cinq rubriques, radar V2 conservé', font=font, fill='#c4a1ff')
comparison.paste(Image.open(root / 'reference.png').convert('RGB'), (0, 36))
comparison.paste(Image.open(root / 'native.png').convert('RGB'), (1280, 36))
comparison.save(out / 'comparison.png')
frames = ['native-0000', 'native-0250', 'native-0500', 'native-0800', 'native-1200', 'native']
labels = ['0 ms', '250 ms', '500 ms', '800 ms', '1200 ms', '2800 ms']
timeline = Image.new('RGB', (1280, 1176), '#06050a')
draw = ImageDraw.Draw(timeline)
for index, (frame, label) in enumerate(zip(frames, labels)):
    x, y = (index % 2) * 640, (index // 2) * 392
    draw.text((x + 15, y + 4), label, font=font, fill='#c4a1ff')
    timeline.paste(Image.open(root / (frame + '.png')).convert('RGB').resize((640, 360)), (x, y + 32))
timeline.save(out / 'opening.png')
metrics = json.loads((root / 'browser-metrics.json').read_text())
metrics['fonts'] = {key: value['result']['fonts'] for key, value in metrics['fonts'].items()}
(out / 'browser-metrics.json').write_text(json.dumps(metrics, indent=2, ensure_ascii=False) + '\n')
print(f'Review artifacts written to {out}')
