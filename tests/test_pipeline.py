import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from PIL import Image

from convert import convert


ROOT = Path(__file__).resolve().parents[1]


class FrameTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.frames = self.root / 'frames'
        self.frames.mkdir()

    def run_converter(self, *args):
        return subprocess.run(
            [sys.executable, ROOT / 'convert.py', 'frames', *args],
            cwd=self.root, capture_output=True, timeout=15,
        )


class ConverterTests(FrameTest):
    def test_brightness_and_row_layout(self):
        source = self.frames / 'sample.jpg'
        for gray, glyph in [(0, b' '), (255, b'@')]:
            with self.subTest(gray=gray):
                Image.new('L', (160, 90), gray).save(source)
                convert(source, self.root, 100)
                data = (self.root / 'sample.txt').read_bytes()
                self.assertEqual(data, (glyph * 100 + b'\n') * 28)

    def test_batch_with_custom_output_and_width(self):
        for name in ['0001.jpg', '0002.jpg', 'ignored.png']:
            Image.new('RGB', (64, 32)).save(self.frames / name)
        result = self.run_converter('--width', '20', '--output', 'custom')
        self.assertEqual(result.returncode, 0, result.stderr)
        output = self.root / 'custom'
        self.assertEqual(sorted(p.name for p in output.iterdir()), ['0001.txt', '0002.txt'])
        for path in output.iterdir():
            self.assertEqual(path.read_bytes(), (b' ' * 20 + b'\n') * 5)

    def test_empty_input(self):
        result = self.run_converter()
        self.assertEqual(result.returncode, 2, result.stderr)
        self.assertIn(b'JPG', result.stderr)

    def test_nonpositive_width(self):
        Image.new('L', (16, 9)).save(self.frames / '0001.jpg')
        for width in ['0', '-1']:
            with self.subTest(width=width):
                result = self.run_converter('--width', width)
                self.assertEqual(result.returncode, 2, result.stderr)
                self.assertIn(b'positive width', result.stderr)


@unittest.skipUnless(sys.platform == 'win32', 'Windows player')
class PlayerTests(FrameTest):
    @classmethod
    def setUpClass(cls):
        build = tempfile.TemporaryDirectory()
        cls.addClassCleanup(build.cleanup)
        cls.player = Path(build.name) / 'player.exe'
        subprocess.run(
            ['gcc', '-std=c11', '-Wall', '-Wextra', '-Wpedantic', ROOT / 'player.c',
             '-o', cls.player, '-lwinmm'], check=True, timeout=60,
        )

    def check_player(self):
        return subprocess.run(
            [self.player, '--check'], cwd=self.root, capture_output=True, timeout=10,
        )

    def test_converted_frames_pass(self):
        for n in range(1, 4):
            Image.new('RGB', (320, 180), 'red').save(self.frames / f'{n:04}.jpg')
        conversion = self.run_converter()
        self.assertEqual(conversion.returncode, 0, conversion.stderr)
        result = self.check_player()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(b'Checked 3 frames (100 x 28)', result.stdout)

    def test_missing_first_frame(self):
        result = self.check_player()
        self.assertEqual(result.returncode, 1)
        self.assertIn(b'0001.txt', result.stderr)

    def test_wrong_dimensions(self):
        folder = self.root / 'ascii'
        folder.mkdir()
        (folder / '0001.txt').write_bytes((b'@' * 99 + b'\n') * 28)
        result = self.check_player()
        self.assertEqual(result.returncode, 1)
        self.assertIn(b'Expected 100 x 28', result.stderr)

    def test_hd_color_length(self):
        folder = self.root / 'ascii_hd'
        folder.mkdir()
        (folder / '0001.txt').write_bytes((b'#' * 384 + b'\n') * 108)
        for delta, error in [(-1, b'Incomplete'), (0, None), (1, b'Extra data')]:
            with self.subTest(delta=delta):
                (self.root / 'colors.rgb').write_bytes(bytes(384 * 108 * 3 + delta))
                result = self.check_player()
                if error:
                    self.assertEqual(result.returncode, 1)
                    self.assertIn(error, result.stderr)
                else:
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertIn(b'Checked 1 frames (384 x 108)', result.stdout)
