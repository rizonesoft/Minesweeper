"""Compare the Windows renderer with the approved page and its resource tables."""
import hashlib
import json
import math
import os
from pathlib import Path
import re
import subprocess
import unittest

ROOT = Path(__file__).resolve().parents[1]
SPEC = (ROOT / "design/SPEC.md").read_text(encoding="utf-8")
LAYOUT = json.loads((ROOT / "design/layout.json").read_text(encoding="utf-8"))
SIZE = 64, 80


def render():
    # GitHub's Linux machines run no Windows program: there the Windows build has kept what it printed.
    if kept := os.environ.get("IMPOSSIBLE_APPEARANCE"):
        output = Path(kept).read_text(encoding="utf-8")
    else:
        program = Path(os.environ["IMPOSSIBLE_BUILD"]) / "appearance-tests.exe"
        output = subprocess.check_output([str(program)], timeout=30, text=True)
    return {line.split()[0]: list(map(int, line.split()[1:])) for line in output.splitlines()}


def argb(css):
    return int((css[6:] or "ff") + css[:6], 16)


def font_source():
    page = (ROOT / "design/minesweeper.html").read_bytes()
    return hashlib.sha256(b"".join(re.findall(rb"@font-face\{[^}]+\}", page))).hexdigest()


COLOUR = re.compile(r"(?i)(?:0x|#)[0-9a-f]{6,8}[ul]*\b")


class Appearance(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rows = render()

    def test_resources(self):
        for literal in ("0xff123456u", "0x123456UL"):
            self.assertRegex(literal, COLOUR)
        for path in (ROOT / "src").rglob("*"):
            if path.suffix in (".c", ".h") and path.name != "colours.c":
                self.assertNotRegex(path.read_text(encoding="utf-8"), COLOUR, str(path))
        entries = re.findall(r"^\| `(\w+)`[^\n]*?`#(\w+)`\s*\| `#(\w+)`", SPEC, re.M)
        self.assertGreaterEqual(len(entries), 39)
        for role, dark, light in entries:
            self.assertEqual(self.rows[role][:2], [argb(dark), argb(light)], role)
        for role, colour in zip(("primaryTop", "primaryBottom", "primaryText"), ("ffb267", "ff9a3d", "231504")):
            self.assertEqual(self.rows[role][:2], [argb(colour)]*2)
        self.assertEqual(self.rows["boardFlag"][:2], [argb("ffa252"), argb("a83f00")])
        for role, pair in {
            "tileEdge": ("ffffff38", "ffffffb0"), "opaqueFlyout": ("2b323c", "f9fbfd"),
            "primaryEdge": ("ffffff40",)*2, "primaryShade": ("0000002e",)*2,
            "hit": ("c42b1c",)*2, "hitText": ("ffffff",)*2, "toggleKnob": ("0b2733", "ffffff"),
            "surfaceTop": ("1f2936","eef4fa"), "surfaceMiddle": ("1b232f","eaf0f7"),
            "surfaceBottom": ("1a2434","e6eef8"),
        }.items():
            self.assertEqual(self.rows[role][:2], list(map(argb,pair)), role)
        groups = {
            "button": "primaryTop primaryBottom key key2 t1 t2 ControlFillColorDefault ControlFillColorSecondary ControlFillColorTertiary ControlAltFillColorSecondary",
            "buttonText": "primaryText primaryEdge primaryShade shade tileEdge",
            "highlight": "cyan orange hot hit SubtleFillColorSecondary SubtleFillColorTertiary",
            "highlightText": "hitText toggleKnob",
            "grey": "TextFillColorDisabled",
            "window": "dialogtop flyout base open surfaceTop surfaceMiddle surfaceBottom opaqueFlyout SolidBackgroundFillColorBase CardBackgroundFillColorDefault SmokeFillColorDefault",
            "text": "frame line flag boardFlag one two three four TextFillColorPrimary TextFillColorSecondary TextFillColorTertiary ControlStrokeColorDefault ControlStrokeColorSecondary ControlStrongStrokeColorDefault CardStrokeColorDefault DividerStrokeColorDefault SurfaceStrokeColorFlyout SurfaceStrokeColorDefault",
        }
        for system, roles in groups.items():
            for role in roles.split():
                self.assertEqual(self.rows[role][2], self.rows[system][0], role)

    def test_changing_digits(self):
        for weight in (300,400,600,700,900):
            self.assertEqual(self.rows["digits"+str(weight)], [max(self.rows[str(weight)][16:26])])

    def test_large_gradient(self):
        self.assertEqual(self.rows["corners"], [argb("1f2936"), argb("1a2434")])

    def test_manual_theme(self):
        self.assertEqual(self.rows["manual"], [0,2,0,1,2,1])

    def test_primary(self):
        for theme in ("dark", "light"):
            pixels = self.rows[theme+"primary"]
            self.assertEqual(len(pixels), 32*16)
            for index, pixel in enumerate(pixels):
                y = index // 16
                for shift, start, end in ((16,255,255), (8,178,154), (0,103,61)):
                    expected = start+(end-start)*(y+.5)/32
                    if y == 0:
                        expected += (255-expected)*64/255
                    if y == 31:
                        expected *= 1-46/255
                    self.assertAlmostEqual((pixel >> shift)&255, expected, delta=1)
        self.assertEqual(self.rows["contrastprimary"], [self.rows["button"][0]&0xffffff]*512)

    def test_surface(self):
        w, h = SIZE
        for theme, stops in (("dark", ("1f2936","1b232f","1a2434")), ("light", ("eef4fa","eaf0f7","e6eef8"))):
            ramp = [bytes.fromhex(s) for s in stops]
            dx, dy = math.sin(math.radians(160)), -math.cos(math.radians(160))
            for mode in ("opaque", "mica", "inactive", "restored", "fallback"):
                pixels = self.rows[theme + mode]
                self.assertEqual(len(pixels), w*h)
                for index, pixel in enumerate(pixels):
                    if mode == "inactive":
                        self.assertEqual(pixel, self.rows["SolidBackgroundFillColorBase"][int(theme == "light")])
                        continue
                    x, y = index%w, index//w
                    t = ((x+.5)*dx + (y+.5)*dy)/(w*dx+h*dy)
                    j, f = (0,t/.55) if t <= .55 else (1,(t-.55)/.45)
                    alpha = 204 if mode in ("mica","restored") else 255
                    self.assertEqual(pixel >> 24, 0 if mode == "fallback" else alpha)
                    for channel in range(3):
                        expected = (ramp[j][channel]*(1-f)+ramp[j+1][channel]*f)*alpha/255
                        self.assertAlmostEqual((pixel >> (16-8*channel)) & 255, expected, delta=1)
        self.assertEqual(self.rows["contrast"], self.rows["window"]*(w*h))

    def test_embedded(self):
        data = (Path(os.environ["IMPOSSIBLE_BUILD"]) / "Minesweeper.exe").read_bytes()
        fonts = ROOT / "assets/fonts"
        self.assertIn("SIL OPEN FONT LICENSE", (fonts / "OFL.txt").read_text(encoding="utf-8"))
        for weight in ("Light", "Regular", "Semibold", "Bold"):
            face = (fonts / f"SeleniumUI-{weight}.ttf").read_bytes()
            self.assertTrue(face and face in data, weight)

    def test_faces(self):
        for weight in (300,400,600,700,900):
            widths = self.rows[str(weight)]
            self.assertEqual(len(widths), 98)
            self.assertTrue(all(width > 0 for width in widths))
            if weight >= 700:
                self.assertEqual(len(set(widths[16:26])), 1)
        self.assertEqual(self.rows["900"], self.rows["700"])

    def test_reference_advances(self):
        # Reuse the recorded Chromium measurements when the Windows proof
        # runs without Playwright. Check the embedded page fonts have not moved.
        reference = json.loads(Path(__file__).with_name("selenium-advances.json").read_text(encoding="utf-8"))
        self.assertEqual(reference["source"], font_source())
        for weight in (300,400,600,700,900):
            for char, advance in reference[str(weight)].items():
                index = ("".join(map(chr, range(32,127))) + "·×…").index(char)
                actual = self.rows[str(weight)][index]*24/65536
                self.assertAlmostEqual(actual, advance, delta=.25, msg=(weight,char))

    @unittest.skipIf(os.name == "nt", "live browser measurements run in WSL")
    def test_page_advances(self):
        from playwright.sync_api import sync_playwright
        items = [item for state in LAYOUT.values() for item in state["items"] if item.get("text")]
        sizes = sorted({item["type"][0] for item in items})
        chars = sorted(set("".join(item["text"] for item in items)))
        alphabet = "".join(map(chr, range(32,127))) + "·×…"
        with sync_playwright() as pw:
            browser = pw.chromium.launch(args=["--disable-lcd-text", "--font-render-hinting=none"])
            page = browser.new_page()
            page.goto((ROOT / "design/minesweeper.html").as_uri())
            for weight in (300,400,600,700,900):
                for size in sizes:
                    advances = page.evaluate("""async ([w,s,chars]) => {
                      const ctx = document.createElement('canvas').getContext('2d');
                      ctx.font = w+' '+s+'px Selenium';
                      if (!(await document.fonts.load(ctx.font, chars.join(''))).length) throw Error('missing face');
                      return chars.map(c => ctx.measureText(c).width);
                    }""", [weight, size, chars])
                    for char, advance in zip(chars, advances):
                        actual = self.rows[str(weight)][alphabet.index(char)]*size/65536
                        self.assertAlmostEqual(actual, advance, delta=.25, msg=(weight,size,char))
            browser.close()
