"""Check the release package against the install failure reported for build 4."""
import copy
import plistlib
import tempfile
import unittest
import zipfile
from pathlib import Path

from verify_ipa import MAP_DIR, PREFIX, ROOT, ipa_name, verify_ipa


class BundleLayoutTest(unittest.TestCase):
    ipa = ROOT / "build" / ipa_name()

    def test_map_path_matches_native_app(self):
        verify_ipa(self.ipa)
        with zipfile.ZipFile(self.ipa) as package:
            self.assertIn(MAP_DIR.encode() + b"\0", package.read(PREFIX + "SMS3Dmap"))
            self.assertIn(PREFIX + MAP_DIR + "/location.txt", package.namelist())

    def test_reject_invalid_layout_and_identifier(self):
        for reserved in ("Resources", "resources", "Contents", "Support Files", None):
            with self.subTest(reserved=reserved), tempfile.TemporaryDirectory() as tmp:
                changed = Path(tmp) / "test.ipa"
                with zipfile.ZipFile(self.ipa) as src, zipfile.ZipFile(changed, "w") as dst:
                    for entry in src.infolist():
                        info = copy.copy(entry)
                        data = src.read(entry)
                        if reserved:
                            info.filename = info.filename.replace(PREFIX + MAP_DIR + "/", PREFIX + reserved + "/")
                        elif entry.filename == PREFIX + "Info.plist":
                            plist = plistlib.loads(data)
                            del plist["CFBundleIdentifier"]
                            data = plistlib.dumps(plist)
                        dst.writestr(info, data, compress_type=zipfile.ZIP_STORED)
                with self.assertRaisesRegex(ValueError, "保留目录" if reserved else "CFBundleIdentifier"):
                    verify_ipa(changed)


if __name__ == "__main__":
    unittest.main()
