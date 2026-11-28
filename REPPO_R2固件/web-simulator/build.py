#!/usr/bin/env python3
"""Compile the existing C UI, not a generated HTML approximation. Incremental build."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--emsdk", type=Path, default=Path(os.environ.get(
        "EMSDK", str(Path.home() / ".cache/reppo-web-simulator/emsdk"))))
    args = parser.parse_args()
    sdk = args.emsdk.resolve()
    emscripten = sdk / "upstream/emscripten"
    if not (emscripten / "emcc").exists():
        sys.exit("Emscripten missing. See web-simulator/README.md, or pass --emsdk /path/to/emsdk.")
    env = dict(os.environ)
    env["EM_CONFIG"] = str(sdk / ".emscripten")
    env["PATH"] = str(emscripten) + os.pathsep + env.get("PATH", "")
    build = HERE / ".build"
    build.mkdir(exist_ok=True)
    ui = ROOT / "components/ui_custom"
    generated = ui / "generated"
    sources = sorted((ROOT / "components/lvgl/src").rglob("*.c"))
    sources += sorted(generated.glob("*.c")) + sorted((ui / "custom").glob("*.c"))
    sources += sorted((generated / "guider_fonts").glob("*.c"))
    sources += sorted((generated / "guider_customer_fonts").glob("*.c"))
    portable = ["gash_machine", "keep_machine", "book_machine", "game_machine",
                "dino_game", "dino_render", "tilt_game", "tilt_render", "mole_game", "mole_render", "game_knock", "game_score_storage",
                "inspiration_ui", "inspiration_storage", "inspiration_service"]
    sources += [ROOT / "main" / (name + ".c") for name in portable]
    # GUI Guider keeps old, unused resources. Only compile referenced image descriptors.
    content = "\n".join(p.read_text(errors="replace") for p in sources if "lvgl/src" not in str(p))
    content += (generated / "gui_guider.h").read_text()
    identifiers = set(re.findall(r"\b[A-Za-z_]\w*\b", content))
    images = [p for p in sorted((generated / "images").glob("*.c")) if p.stem in identifiers]
    sources += images + [ROOT / "components/BSP/todo_storage/todo_label.c",
                         ROOT / "components/BSP/RGB/ws2812b.c", ROOT / "main/app_led.c",
                         HERE / "src/hardware.c", HERE / "src/runtime.c"]
    header = (generated / "gui_guider.h").read_text()
    objects = re.findall(r"lv_obj_t\s*\*\s*(\w+)\s*;", header)
    screens = re.findall(r"bool\s+(screen_\w+)_del\s*;", header)
    (build / "registry.h").write_text(
        "static const object_entry objects[] = {\n" + "".join(
            f'    {{"{name}", offsetof(lv_ui, {name})}},\n' for name in objects) + "};\n" +
        "static const screen_entry screens[] = {\n" + "".join(
            f'    {{"{name}", offsetof(lv_ui, {name}), offsetof(lv_ui, {name}_del), setup_scr_{name}}},\n'
            for name in screens) + "};\n")
    includes = [HERE / "src/stubs", HERE / "src", build, ROOT / "components/BSP/RGB", ROOT / "components/BSP/todo_storage", ROOT / "components/lvgl",
                ROOT / "components/lvgl/src", ui, ui / "custom", generated,
                generated / "guider_fonts", generated / "guider_customer_fonts", ROOT / "main"]
    cmake = """cmake_minimum_required(VERSION 3.20)
project(reppo_web_simulator C)
set(CMAKE_C_STANDARD 11)
add_executable(reppo
""" + "".join(f'    "{p}"\n' for p in sources) + ")\n" + """set_target_properties(reppo PROPERTIES SUFFIX ".js")
target_compile_options(reppo PRIVATE -O2 -Wno-incompatible-pointer-types -Wno-unused-variable)
target_compile_definitions(reppo PRIVATE LV_KCONFIG_IGNORE=1 LV_LVGL_H_INCLUDE_SIMPLE=1)
""" + f'target_compile_definitions(reppo PRIVATE LV_CONF_PATH={HERE / "src/lv_conf.h"})\n' + \
        f'target_compile_options(reppo PRIVATE "-ffile-prefix-map={ROOT}=.")\n' + \
        f'set_source_files_properties("{ROOT / "main/gash_machine.c"}" PROPERTIES COMPILE_OPTIONS "-include;todo_label.h")\n' + \
        f'set_source_files_properties("{ui / "custom/custom.c"}" "{ROOT / "main/game_machine.c"}" PROPERTIES COMPILE_DEFINITIONS "ESP_PLATFORM=1")\n' + \
        "target_include_directories(reppo PRIVATE\n" + "".join(f'    "{p}"\n' for p in includes) + ")\n" + """target_link_options(reppo PRIVATE -O2 -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864
    -sMODULARIZE=1 -sEXPORT_NAME=createReppo -sENVIRONMENT=web -sFORCE_FILESYSTEM=1 -sASYNCIFY=1
    "-sEXPORTED_RUNTIME_METHODS=['ccall','cwrap','UTF8ToString']"
    "-sEXPORTED_FUNCTIONS=['_main','_sim_pointer','_sim_key','_sim_encoder','_sim_charging','_sim_load_screen','_sim_speed','_sim_advance','_sim_focus_widget','_sim_set_text','_sim_hardware','_sim_imu','_sim_add_todo','_sim_add_inspiration']")
"""
    (build / "CMakeLists.txt").write_text(cmake)
    subprocess.run([str(emscripten / "emcmake"), "cmake", "-S", str(build),
                    "-B", str(build / "cmake"), "-G", "Ninja"], env=env, check=True)
    print(f"Building {len(sources)} C files, including {len(images)} original image assets.", flush=True)
    subprocess.run(["cmake", "--build", str(build / "cmake"), "-j", "8"], env=env, check=True)
    dist = HERE / "dist"
    dist.mkdir(exist_ok=True)
    for name in ["reppo.js", "reppo.wasm"]:
        shutil.copy2(build / "cmake" / name, dist / name)
    for path in (HERE / "web").iterdir():
        if path.is_file():
            shutil.copy2(path, dist / path.name)
    manifest = {"lvgl": "8.3.11", "resolution": [320, 170], "screens": screens,
                "sources": [str(p.relative_to(ROOT)) for p in sources],
                "note": "Shared LVGL/UI/business code; browser adapters replace hardware, not ESP32 CPU emulation."}
    (dist / "build-info.json").write_text(json.dumps(manifest, ensure_ascii=False, indent=2))
    print("Ready. Run: python3 web-simulator/serve.py", flush=True)


if __name__ == "__main__":
    main()
