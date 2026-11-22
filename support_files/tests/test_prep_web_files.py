"""Host checks for offline, lossless and deterministic embedded web resources."""
import contextlib
import gzip
import io
from pathlib import Path
import re
import runpy
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / "prep_web_files.py"


def prepare(root):
    with contextlib.redirect_stdout(io.StringIO()):
        runpy.run_path(str(SCRIPT), init_globals={"Import": lambda _: None, "env": {"PROJECT_DIR": str(root)}})
    return (root / "include" / "webFiles.h").read_bytes()


def resources(header):
    arrays = re.findall(rb"const uint8_t (\w+)\[\] PROGMEM = \{(.*?)\};", header, re.S)
    return {name.decode(): bytes(int(value, 16) for value in re.findall(rb"0x([0-9A-F]{2})", data))
            for name, data in arrays}


class WebAssetsTest(unittest.TestCase):
    def test_lossless_and_independent_of_path_creation_order_or_mtime(self):
        sources = {"index.html": b"<p> Keep   spacing &amp; text </p>\n",
                   "style.css": b"p::before { content: ' a  b '; }\n",
                   "scripts.js": b"const pattern = /a  b/;\n// keep semantics\n"}
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory)
            outputs = []
            for folder, items in (("first", list(sources.items())), ("second", list(sources.items())[::-1])):
                root = base / folder
                (root / "webUi").mkdir(parents=True)
                for name, content in items:
                    (root / "webUi" / name).write_bytes(content)
                header = prepare(root)
                for name, content in sources.items():
                    self.assertEqual(gzip.decompress(resources(header)[name.replace(".", "_")]), content)
                outputs.append(header)
                (root / "webUi" / "checksum.sha256").unlink()
                self.assertEqual(prepare(root), header)
            self.assertEqual(*outputs)

    def test_changes_and_renames_invalidate_bundle(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "webUi").mkdir()
            source = root / "webUi" / "index.html"
            source.write_bytes(b"original")
            first = prepare(root)
            source.write_bytes(b"updated")
            second = prepare(root)
            self.assertNotEqual(first, second)
            source.rename(root / "webUi" / "login.html")
            third = prepare(root)
            self.assertNotEqual(second, third)
            self.assertEqual(gzip.decompress(resources(third)["login_html"]), b"updated")

    def test_missing_sources_fail_build(self):
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaises(FileNotFoundError):
                prepare(Path(directory))


if __name__ == "__main__":
    unittest.main()
