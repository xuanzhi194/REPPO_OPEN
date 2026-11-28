#!/usr/bin/env python3
"""Rebuild the display fonts shared by the ESP-IDF and GUI exports."""

import argparse
import itertools
import json
import re
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

LIBRARY = Path(__file__).resolve().parent
FIRMWARE = LIBRARY.parent
GUI = FIRMWARE.parent / "REPPO_GUI_LVGL软件"
SANS = "SourceHanSansSC_Regular.otf"
SERIF = "SourceHanSerifSC-Regular.otf"
SYMBOLS = "FontAwesome5.woff"
LATIN = "LiberationSans.ttf"


def ranges(codepoints):
    """Compact sorted Unicode points into lv_font_conv range syntax."""
    result = []
    for _, items in itertools.groupby(enumerate(sorted(codepoints)), lambda pair: pair[1] - pair[0]):
        run = [codepoint for _, codepoint in items]
        result.append(hex(run[0]) if len(run) == 1 else f"{hex(run[0])}-{hex(run[-1])}")
    return ",".join(result)


def render(converter, work, output, codepoints):
    target = work / output["path"]
    target.parent.mkdir(exist_ok=True)
    source = SERIF if "SourceHanSerif" in target.stem else LATIN
    subsets = {source: set(codepoints)}
    extra = {SYMBOLS: {c for c in codepoints if 0xE000 <= c <= 0xF8FF}}
    if source == SERIF:
        extra[SANS] = codepoints & {0x0A}
    for face, subset in extra.items():
        if subset:
            subsets[source] -= subset
            subsets[face] = subset
    binary = target.suffix == ".fnt"
    size = target.stem.rsplit("_", 1)[1]
    args = [str(converter), "--size", size, "--bpp", "4", "--no-compress"]
    if not output.get("kerning"):
        args.append("--no-kerning")
    args += ["--format", "bin" if binary else "lvgl"]
    # Feed icon glyphs last so font-wide metrics come from the text face.
    faces = sorted(subsets, key=lambda name: 0 if name == source else 2 if name == SYMBOLS else 1)
    for face in faces:
        args += ["--font", face, "-r", ranges(subsets[face])]
    if not binary:
        args += ["--lv-include", "lvgl.h", "--lv-font-name", target.stem]
    subprocess.run(args + ["-o", output["path"]], cwd=work, check=True)
    height, baseline = output["lineHeight"], output["baseline"]
    if binary:
        data = bytearray(target.read_bytes())
        # LVGL v8 loader derives line height from ascent - descent in the head table.
        if data[4:8] != b"head":
            raise ValueError(f"Unexpected font header in {target.name}")
        struct.pack_into("<Hh", data, 16, height - baseline, -baseline)
        target.write_bytes(data)
    else:
        text = target.read_text(encoding="utf-8")
        if {int(cp, 16) for cp in re.findall(r"/\* U\+([\da-fA-F]+)", text)} != codepoints:
            raise ValueError(f"Incomplete glyph coverage in {target.name}")
        for key, value in (("line_height", height), ("base_line", baseline)):
            text = re.sub(rf"(    \.{key} = )([\d.]+),", rf"\g<1>{value},", text)
        sources = ", ".join(faces)
        text = re.sub(r"^ \* Opts: .*$", f" * Sources: {sources}\n * Generated with lv_font_conv 1.5.3. See font_library/README.md in the firmware.", text, count=1, flags=re.MULTILINE)
        target.write_bytes(text.encode("utf-8"))


def page_bindings(tree):
    """Apply the two runtime faces after GUI Guider exports its design fonts."""
    updates = {}
    python_ui = tree / "gui_guider.py"
    python_data = python_ui.read_bytes() if python_ui.is_file() else None
    header = tree / "gui_guider.h"
    makefile = tree / "guider_fonts/fonts_list.mk"
    declarations = header.read_bytes()
    sources = makefile.read_bytes()
    pages = {path: path.read_bytes() for path in tree.glob("setup_scr_*.c")}
    for page, widget, size in (("keep", "screen_keep_label_conversion", 14),
                               ("book", "screen_book_label_content", 16)):
        path = tree / f"setup_scr_screen_{page}.c"
        design = f"lv_font_SourceHanSansSC_Regular_{size}".encode()
        release = f"lv_font_LiberationSans_{size}".encode()
        # Preserve choices on other widgets, including a design font reused elsewhere.
        binding = rb"(lv_obj_set_style_text_font\s*\(\s*ui->" + widget.encode() + rb"\s*,\s*&)"
        pages[path] = re.sub(binding + design + rb"\b", rb"\g<1>" + release, pages[path])
        updates[path] = pages[path]
        if python_data is not None:
            lookup = (rb"(" + widget.encode() + rb"\.set_style_text_font\s*\(\s*test_font\s*\(\s*)"
                      rb"([\"'])(?:SourceHanSansSC_Regular|arial)\2(?=\s*,\s*" + str(size).encode() + rb"\b)")
            python_data = re.sub(lookup, rb'\g<1>"LiberationSans"', python_data)
        if not any(re.search(rb"\b" + design + rb"\b", content) for content in pages.values()):
            old_decl = b"LV_FONT_DECLARE(" + design + b")"
            new_decl = b"LV_FONT_DECLARE(" + release + b")"
            declarations = declarations.replace(old_decl, b"" if new_decl in declarations else new_decl)
            new_source = release + b".c"
            sources = sources.replace(design + b".c", b"" if new_source in sources.split() else new_source)
        if b"LV_FONT_DECLARE(" + release + b")" not in declarations:
            marker = declarations.find(b"LV_FONT_DECLARE(")
            if marker < 0:
                raise ValueError(f"Missing LVGL font declarations in {header}")
            declarations = declarations[:marker] + b"LV_FONT_DECLARE(" + release + b")\n" + declarations[marker:]
        if release + b".c" not in sources.split():
            sources = sources.rstrip() + b"\nGEN_CSRCS += " + release + b".c\n"
    updates[header] = declarations
    updates[makefile] = sources
    if python_data is not None:
        # Guider's C-only export may leave an older MicroPython preview in place.
        updates[python_ui] = python_data.replace(b'test_font("AdobeFangsongStdRegular",',
                                                  b'test_font("SourceHanSerifSC_Regular",')
    customer = tree / "guider_customer_fonts/guider_customer_fonts.h"
    if customer.is_file():
        updates[customer] = customer.read_bytes().replace(
            b"lv_customer_font_AdobeFangsongStdRegular_", b"lv_customer_font_SourceHanSerifSC_Regular_"
        ).replace(b"lv_customer_font_arial_", b"lv_customer_font_LiberationSans_")
    return updates


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--converter", type=Path, help="Path to lv_font_conv 1.5.3")
    parser.add_argument("--check", action="store_true", help="Rebuild and compare without changing any project files")
    args = parser.parse_args()
    executable = args.converter or shutil.which("lv_font_conv")
    if not executable:
        parser.error("Install lv_font_conv@1.5.3 or provide --converter.")
    converter = Path(executable).resolve()
    if subprocess.check_output([str(converter), "--version"], text=True).strip() != "1.5.3":
        parser.error("This project uses lv_font_conv 1.5.3.")
    recipe = json.loads((LIBRARY / "glyphs.json").read_text(encoding="utf-8"))
    sets = {k: set(map(ord, "".join(lines))) for k, lines in recipe["sets"].items()}
    with tempfile.TemporaryDirectory() as temp:
        work = Path(temp)
        for face in (SANS, SERIF, SYMBOLS, LATIN):
            shutil.copyfile(GUI / "import/font" / face, work / face)
        for output in recipe["outputs"]:
            glyphs = set.union(*(sets[k] for k in output["sets"]))
            render(converter, work, output, glyphs)
        trees = (GUI / "generated", FIRMWARE / "components/ui_custom/generated")
        updates = {}
        for tree in trees:
            updates.update(page_bindings(tree))
        for output in recipe["outputs"]:
            path = Path(output["path"])
            roots = (FIRMWARE,) if path.parts[0] == "font_library" else trees
            data = (work / path).read_bytes()
            for root in roots:
                updates[root / path] = data
        changed = []
        for dest, data in updates.items():
            if dest.is_file() and dest.read_bytes() == data:
                continue
            changed.append(dest.relative_to(FIRMWARE.parent))
            if not args.check:
                dest.parent.mkdir(parents=True, exist_ok=True)
                dest.write_bytes(data)
        for path in changed:
            print(path)
        if args.check and changed:
            parser.exit(1, "Font exports differ. Run without --check to refresh them.\n")
        print(f"Verified {len(recipe['outputs'])} fonts. Changed outputs: {len(changed)}.")


if __name__ == "__main__":
    main()
