# 字体来源与再分发许可

按字形来源识别本项目的字体。OTF、TTF、WOFF 源文件、LVGL 的 C 点阵、`.fnt` 和固件中的嵌入形式，均保留相应字形的版权和许可。同一个 LVGL 字库可以包含不同来源的字形。例如番茄钟按钮使用思源宋体显示文字，并使用 Font Awesome 5 显示图标。重新分发字体或包含点阵的构建产物时，请随附对应声明和下列许可全文。

| 字体与版权声明 | 在本项目中的用途 | 条款与来源 |
| --- | --- | --- |
| **Source Han Sans SC**。Copyright © 2014, 2015 Adobe Systems Incorporated。**Source Han Serif SC**。© 2017–2023 Adobe。两者保留字体名 `Source` | 思源黑体用于固件语音待办和灵感页的正文、标题，也提供 16 px 思源宋体扩展字库的换行控制符 U+000A。思源宋体用于番茄钟及中文合并字库，也与 Font Awesome 5 一起用于两份 LVGL 的内置 16 px CJK 字形和同名示例二进制 | [SIL OFL 1.1 全文](SIL-OFL-1.1.txt) · [思源黑体](https://github.com/adobe-fonts/source-han-sans) · [思源宋体](https://github.com/adobe-fonts/source-han-serif) |
| **Liberation Sans Regular 2.00.1**。Digitized data copyright (c) 2010 Google Corporation，Copyright (c) 2012 Red Hat, Inc.。保留字体名 Arimo、Tinos、Cousine、Liberation | GUI 的养成与阅读页西文、国际音标与组合字符。覆盖 GUI 和固件中的 C、MicroPython 二进制导出以及 `font_library` 对应合并字库 | [本版字体的版权声明及 SIL OFL 1.1 全文](Liberation-Sans-OFL.txt) · [Liberation Fonts 上游](https://github.com/liberationfonts/liberation-fonts) |
| **Noto Sans SC**。Copyright 2014–2021 Adobe，保留字体名 `Source` | 固件 `ui_chrome_font_14.c`、`ui_todo_cjk_font.c` 中的 Noto 字形 | [SIL OFL 1.1 全文](SIL-OFL-1.1.txt) · [Noto Sans SC 的版权声明](https://github.com/google/fonts/blob/main/ofl/notosanssc/OFL.txt) |
| **Montserrat**。Copyright 2011 The Montserrat Project Authors | 随附的 Montserrat Medium、两份 LVGL 的 Montserrat 系列及其界面、演示和测试用子集 | [SIL OFL 1.1 全文](SIL-OFL-1.1.txt) · [Montserrat 项目](https://github.com/JulietaUla/Montserrat) |
| **Font Awesome 5 Free**。Copyright (c) Font Awesome | LVGL 内置图标、与 Montserrat 或思源宋体合并的图标，以及相关 WOFF。品牌图标涉及各自的商标权 | [字体适用的 SIL OFL 1.1 全文](SIL-OFL-1.1.txt) · [Font Awesome 5 授权说明](https://github.com/FortAwesome/Font-Awesome/blob/5.15.4/LICENSE.txt) |
| **DejaVu Sans**。Copyright © 2003 Bitstream, Inc.，Copyright © 2006 Tavmjong Bah。DejaVu 的修改属公有领域 | 固件 LVGL 随附的 DejaVuSans.ttf，以及两份 LVGL 中的波斯语、阿拉伯语和希伯来语内置点阵 | [所含 Bitstream、Arev 等字体条款全文](DejaVu-LICENSE.txt) · [DejaVu 项目](https://github.com/dejavu-fonts/dejavu-fonts) |
| **Ubuntu Mono 0.80**。Copyright 2011 Canonical Ltd. | 固件 LVGL 的 Tiny TTF 测试将该字体嵌在 `tests/src/test_fonts/ubuntu_font.c`。同目录 `font_3.c`、`font_3.fnt` 是从该份字形制作的 20 px 测试子集 | [Ubuntu Font Licence 1.0 全文](Ubuntu-Font-Licence-1.0.txt) · [Canonical 许可说明](https://canonical.com/legal/font-licence) |
| **Lato Regular**。Copyright (c) 2010–2011 by tyPoland Lukasz Dziedzic，保留字体名 `Lato` | 固件 LVGL 的 FreeType 示例 `examples/libs/freetype/Lato-Regular.ttf` | [SIL OFL 1.1 全文](SIL-OFL-1.1.txt) · [Lato 上游许可](https://github.com/google/fonts/blob/main/ofl/lato/OFL.txt) |
| **Unscii-8**。作者 Ville-Matias Heikkilä（Viznut）将这个基本字库声明为 public domain / CC0 | 两份 LVGL 的内置 Unscii 点阵、随附的 unscii-8.ttf、固件 LCD 与产测中的相关小字号字形。上游的 `unscii-16-full` 含另外来源的字形，属单独版本 | [CC0 1.0 全文](CC0-1.0.txt) · [作者的版本与许可说明](https://github.com/viznut/unscii#readme) |
| **X.Org Misc Fixed 6×10**。原始 BDF 声明为 public domain font | 由 `font-misc-misc-1.1.3/6x10.bdf` 提取的游戏 5×7 点阵 | [X.Org 原始发行包](https://www.x.org/releases/individual/font/font-misc-misc-1.1.3.tar.xz) |

GUI 的 Abel、Acme、Advent Pro、Aguafina Script、Alatsi、Alex Brush、Amatic SC、Amiko、Antonio、Architects Daughter 等字体，各有自己的版权、保留名称与 OFL 文本。[逐字体声明](../../REPPO_GUI_LVGL软件/import/font/Licenses/)

## LVGL 兼容文件名

`lv_font_simsun_16_cjk` 与 `LV_FONT_SIMSUN_16_CJK` 是 LVGL 8 原有的符号和开关。本项目保留它们供已有调用使用，两份 C 点阵和示例二进制均已从思源宋体及 Font Awesome 5 重新栅格化，保留原来的 1,413 个码位。具体来源可在 C 点阵头部的转换参数中核对。`font_3` 则保留原有加载器测试的接口和文件名，C 字体与二进制由同一份 Ubuntu Mono 字体生成。
