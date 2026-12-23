import argparse
from pathlib import Path

from PIL import Image


RAMP = b' .:-=+*#%@'
TABLE = bytes(RAMP[round(i * (len(RAMP) - 1) / 255)] for i in range(256))


def convert(source, output, width):
    with Image.open(source) as image:
        height = max(1, round(width * image.height / (2 * image.width)))
        image.draft('L', (width, height))
        gray = image.convert('L').resize((width, height), Image.Resampling.LANCZOS)
        pixels = gray.tobytes().translate(TABLE)
    lines = [pixels[i:i + width] for i in range(0, len(pixels), width)]
    (output / source.with_suffix('.txt').name).write_bytes(b'\n'.join(lines) + b'\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='Convert JPG frames to ASCII text.')
    parser.add_argument('source', type=Path)
    parser.add_argument('--output', type=Path, default=Path('ascii'))
    parser.add_argument('--width', type=int, default=100)
    args = parser.parse_args()
    frames = sorted(args.source.glob('*.jpg'))
    if not frames or args.width < 1:
        parser.error('Provide a folder containing JPG frames and a positive width.')
    args.output.mkdir(parents=True, exist_ok=True)
    for frame in frames:
        convert(frame, args.output, args.width)
    print(f'Converted {len(frames)} frames to {args.output.resolve()}')
