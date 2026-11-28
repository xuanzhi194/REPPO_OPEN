#!/usr/bin/env python3
"""Compile and run the whack-a-mole rules and knock filter without ESP-IDF or LVGL."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest


class MoleGameTests(unittest.TestCase):
    def build_and_run(self, extra_flags):
        compiler = shutil.which("cc")
        self.assertIsNotNone(compiler, "A host C compiler (cc) is required")
        root = Path(__file__).resolve().parents[2]
        fixture = Path(__file__).resolve().parent / "mole_game" / "core_test.c"
        with tempfile.TemporaryDirectory(prefix="reppo-mole-test-") as temp:
            binary = Path(temp) / "mole_game_test"
            build = subprocess.run(
                [compiler, "-std=c11", "-Wall", "-Wextra", "-Werror", *extra_flags,
                 "-I", str(root / "main"), str(root / "main" / "mole_game.c"),
                 str(root / "main" / "game_knock.c"), str(fixture), "-lm", "-o", str(binary)],
                text=True, capture_output=True,
            )
            self.assertEqual(build.returncode, 0, build.stdout + build.stderr)
            env = dict(os.environ, ASAN_OPTIONS="detect_leaks=0:halt_on_error=1",
                       UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1")
            result = subprocess.run([str(binary)], text=True, capture_output=True,
                                    env=env, timeout=60)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            return result.stdout

    def test_rules_with_firmware_optimisation(self):
        # Same -O3 -ffast-math as the firmware component.
        print(self.build_and_run(["-O3", "-ffast-math"]), end="")

    def test_rules_with_sanitizers(self):
        self.build_and_run(["-O1", "-g", "-fsanitize=address,undefined",
                            "-fno-omit-frame-pointer"])


if __name__ == "__main__":
    unittest.main()
