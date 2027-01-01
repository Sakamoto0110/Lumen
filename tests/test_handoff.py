"""Exercise the read-only handoff report without staging files or requiring an SDK."""
import contextlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import check_handoff as handoff
import crew_export


class HandoffTests(unittest.TestCase):
    def report(self, *, current=("models/a.glb",), reference=None, pending=(), changes=()):
        committed = {"models/a.glb", "models/b.glb", "src/game.cpp"}
        def git(*args):
            if args[0] == "status":
                return set(changes)
            if "--others" in args:
                return set(pending)
            return committed

        argv = ["check_handoff.py", "--product", "current.json", "--list"]
        if reference is not None:
            argv += ["--reference", "reference.json"]
        output = io.StringIO()
        with (patch.object(handoff, "REQUIRED", set()),
              patch.object(handoff, "names", side_effect=git),
              patch.object(handoff, "problem", return_value=""),
              patch.object(handoff, "assets", side_effect=[set(current), set(reference or ())]),
              patch.object(sys, "argv", argv), contextlib.redirect_stdout(output)):
            result = handoff.main()
        return result, output.getvalue()

    def test_complete(self):
        status, text = self.report(reference=["models/a.glb"])
        self.assertEqual(status, 0)
        self.assertIn("0 need review", text)

    def test_missing_from_glob(self):
        status, text = self.report(reference=["models/a.glb", "models/b.glb"])
        self.assertEqual(status, 1)
        self.assertIn("omitted from new export", text)
        self.assertIn("models/b.glb", text)

    def test_dirty_and_new(self):
        status, text = self.report(pending=["src/extra file.hpp"], changes=["MM src/game.cpp"])
        self.assertEqual(status, 1)
        self.assertIn("outside Git", text)
        self.assertIn("src/extra file.hpp", text)
        self.assertIn("src/game.cpp", text)

    def test_product_paths(self):
        for path in ("../outside", "C:/other", "/outside", r"..\other", "./escaped", ""):
            with (self.subTest(path=path),
                  patch.object(Path, "read_bytes", return_value=json.dumps({"assets": [path]}).encode()),
                  self.assertRaises(ValueError)):
                handoff.assets(Path("bad.json"))

    def test_lfs_pointer(self):
        with patch.object(Path, "open", return_value=io.BytesIO(b"version https://git-lfs.github.com/spec/v1\n")):
            self.assertEqual(handoff.problem("CMakeLists.txt"), "LFS pointer")

    def test_export_selects_the_package_used_by_cmake(self):
        with tempfile.TemporaryDirectory() as folder:
            build = Path(folder)
            sdk = build / "installed sdk"
            sdk.mkdir()
            (sdk / "sdk.json").write_text("{}", encoding="utf-8")
            cache = build / "CMakeCache.txt"
            header = f"CMAKE_HOME_DIRECTORY:INTERNAL={crew_export.ROOT}\nCMAKE_BUILD_TYPE:STRING=Release\n"
            for override, resolved in (("", sdk), (sdk, ""), (build / "obsolete", sdk)):
                with self.subTest(override=override, resolved=resolved):
                    cache.write_text(header + f"PIXIE_SDK_ROOT:UNINITIALIZED={override}\n"
                                     f"LUMEN_RESOLVED_SDK_ROOT:INTERNAL={resolved}\n", encoding="utf-8")
                    self.assertEqual(crew_export.cache(build)["PIXIE_SDK_ROOT"], sdk.resolve())

            for value in ("", ".", "relative", build / "missing"):
                cache.write_text(header + f"PIXIE_SDK_ROOT:PATH={value}\n", encoding="utf-8")
                with self.subTest(value=value), self.assertRaisesRegex(ValueError, "cmake --preset lumen"):
                    crew_export.cache(build)
            cache.write_text(header.replace("Release", "Debug") + f"PIXIE_SDK_ROOT:PATH={sdk}\n", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "Release cache"):
                crew_export.cache(build)

    def test_package_still_needs_licenses_if_manifest_omits_them(self):
        # A manifest and the files on disk can agree while both omit a notice.
        notices = {"LICENSE", "fonts/inter-license.txt", "third_party/nlohmann-json/LICENSE.MIT"}
        for omitted in sorted(notices):
            with self.subTest(omitted=omitted), tempfile.TemporaryDirectory() as folder:
                root = Path(folder)
                entries = []
                for name in sorted(notices - {omitted}):
                    path = root / name
                    path.parent.mkdir(parents=True, exist_ok=True)
                    path.write_bytes(b"notice")
                    entries.append({"path": name})
                doc = {"format": "pixie-test-build", "distributionClass": "local-private",
                       "player": "Lumen.exe", "profile": "local-development", "files": entries}
                (root / crew_export.MANIFEST).write_text(json.dumps(doc), encoding="utf-8")
                with self.assertRaisesRegex(ValueError, "Missing license notices") as error:
                    crew_export.validate(root)
                self.assertIn(omitted, str(error.exception))


if __name__ == "__main__":
    unittest.main()
