from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import subprocess
import tempfile
import unittest


class TimingFlipClockTests(unittest.TestCase):
    def test_rendering_rollovers_and_screen_recreation(self):
        root = Path(__file__).resolve().parents[2]
        ui = root / "components/ui_custom"
        generated = ui / "generated"
        lvgl = root / "components/lvgl"
        sources = sorted((lvgl / "src").rglob("*.c"))
        sources.extend([
            generated / "setup_scr_screen_timing.c",
            ui / "custom/timing_flip_clock.c",
            root / "scripts/tests/flip_clock/render_test.c",
        ])
        for name in ("_AAA_clock_bg_320x170", "_AAA_shandian_icon_alpha_9x13",
                     "_AAA_clock_wifiduan_icon_alpha_15x15", "_AAA_clock_wifi_icon_alpha_14x14"):
            sources.append(generated / "images" / f"{name}.c")
        for name in ("montserratMedium_16", "SourceHanSansSC_Medium_17", "SourceHanSansSC_Medium_52"):
            sources.append(generated / "guider_fonts" / f"lv_font_{name}.c")

        sanitize = "-fsanitize=address,undefined"
        flags = ["-std=c11", "-O1", "-g", sanitize, "-fno-omit-frame-pointer",
                 "-DLV_CONF_SKIP=1", "-DLV_KCONFIG_IGNORE=1", "-DLV_COLOR_DEPTH=16",
                 "-DLV_MEM_CUSTOM=1", "-DLV_USE_LOG=1", "-DLV_LOG_PRINTF=1",
                 "-DLV_LOG_LEVEL=LV_LOG_LEVEL_WARN", "-DLV_ASSERT_HANDLER=abort();"]
        for include in (root / "components", lvgl, lvgl / "src", generated, ui / "custom"):
            flags.extend(["-I", str(include)])
        compiler = os.environ.get("CC", "cc")
        with tempfile.TemporaryDirectory(prefix="reppo-flip-clock-") as temp:
            def compile_one(pair):
                index, source = pair
                obj = str(Path(temp) / f"{index}.o")
                compiled = subprocess.run([compiler, *flags, "-c", str(source), "-o", obj],
                                          capture_output=True, text=True)
                self.assertEqual(compiled.returncode, 0, compiled.stdout + compiled.stderr)
                return obj

            with ThreadPoolExecutor(max_workers=6) as pool:
                objects = list(pool.map(compile_one, enumerate(sources)))
            binary = str(Path(temp) / "render_test")
            subprocess.run([compiler, sanitize, *objects, "-lm", "-o", binary], check=True)
            snapshots = os.environ.get("REPPO_FLIP_CLOCK_SNAPSHOTS")
            if snapshots:
                Path(snapshots).mkdir(parents=True, exist_ok=True)
            env = dict(os.environ, ASAN_OPTIONS="detect_leaks=0:halt_on_error=1",
                       UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1")
            result = subprocess.run([binary], env=env, capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertNotIn("[Warn]", result.stdout + result.stderr)
            self.assertNotIn("[Error]", result.stdout + result.stderr)


if __name__ == "__main__":
    unittest.main()
