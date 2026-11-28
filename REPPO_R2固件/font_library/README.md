# 界面字库来源

本目录保存两份用于移植的合并字库。正式固件和 GUI 模拟器分别编译各自 `generated/guider_fonts/`、`generated/guider_customer_fonts/` 下的页面字模。合并字库与部分页面字模共用 LVGL 符号名，使用时应选择其中一份参与链接。

| 字库 | 用途 | 输入字体 |
| --- | --- | --- |
| Source Han Serif SC Regular | 番茄钟按钮和中文自定义字库 | [思源宋体](../../REPPO_GUI_LVGL软件/import/font/SourceHanSerifSC-Regular.otf) |
| Liberation Sans Regular | 养成页换算标签、阅读正文和国际音标，保留原英文段落的换行 | [Liberation Sans 2.00.1](../../REPPO_GUI_LVGL软件/import/font/LiberationSans.ttf) |
| Source Han Sans SC Regular | 16 px 宋体扩展字库中的换行控制符 U+000A | [思源黑体](../../REPPO_GUI_LVGL软件/import/font/SourceHanSansSC_Regular.otf) |
| Font Awesome 5 | LVGL 控件所用的 60 个私用区符号 | [Font Awesome 5](../../REPPO_GUI_LVGL软件/import/font/FontAwesome5.woff) |

迁移前，宋体对应的页面字体名为 `AdobeFangsongStdRegular`，Liberation Sans 对应的页面字体名为 `arial`。保留原页面字号。思源宋体的 14、16 px 常规字模都包含 ASCII 和 60 个 LVGL 图标。两份合并字库分别覆盖 3,665 个码点（宋体，16 px）和 174 个码点（Liberation Sans，14 px）。宋体大字库里的换行控制符 U+000A 使用思源黑体的空字形。

## 复核和重新生成

设计工程在 GUI Guider 1.10.1-GA 中以思源黑体 Regular 显示阅读正文和养成对话，以便原生导出。发布版使用 Liberation Sans，使英文换行与原设备一致。编辑后先导出，再从仓库根目录运行下面的命令。这一步重新生成扩展音标和字体资源，将两个控件绑定到发布字体，并同步所需声明、Make 源文件列表和已有的 MicroPython 预览。其他设备端差异按[固件 GUI 合并说明](../README.md)处理。

```sh
# 一次性准备转换器，可将依赖安装在仓库之外
npm install --prefix "$HOME/.cache/reppo-fonts" lv_font_conv@1.5.3
python3 "REPPO_R2固件/font_library/rebuild_fonts.py" \
  --converter "$HOME/.cache/reppo-fonts/node_modules/.bin/lv_font_conv"
```

若 `lv_font_conv` 1.5.3 已在 PATH 中，可省略 `--converter`。加上 `--check` 会在临时目录重新生成，并逐字节比较已发布文件，发现差异时返回非零退出码。准备好转换器后，生成只读取仓库内的字体。

Liberation Sans 保留从 GUI Guider 字体资源复制的原始 TTF，SHA-256 为 `e5b0af421ea2bfbc1ac8d251d647268087ae82786234c57f757d1f0b90fa8b49`。阅读页的 246 字节和 371 字节英文样文在 310 像素宽度下分别为 6 行和 10 行，与原工程实测一致。

[码点清单](glyphs.json) 定义原页面字符、附加音标、LVGL 图标及各字号的行高和基线。[脚本](rebuild_fonts.py) 共生成 14 份独立字模。其中 12 份同步写入 GUI 工程和固件的 `generated/{guider_fonts,guider_customer_fonts,MicroPython}`，另 2 份写入本目录。页面适配仅涉及 `screen_keep_label_conversion`（14 px）和 `screen_book_label_content`（16 px），并补齐 `gui_guider.h` 和 `fonts_list.mk`。现有旧版 Python 预览或自定义字库声明若仍使用旧家族名，也会同步到发布字体。原生导出的开源思源字体文件可供编辑器复用。

字模采用 4 bpp、无压缩。已有思源宋体常规输出所用的字距调整记录在码点清单的 `kerning` 项，其余使用固定字形进宽。C 注释中的 `U+…` 或二进制文件的 `cmap` 表可用于核对各子集。

- Liberation Sans 自身覆盖完整的扩展音标和组合字符。常规 14、16 px C 字库各有 95 个 ASCII 字符和 60 个 Font Awesome 图标；14 px 客户字库有 44 个字符。MicroPython 的 14 px 字库有 181 个字符，包含预览所需的扩展音标；16 px 阅读字库包含常规 ASCII 与图标。
- 重新生成后保留 C 导出的 `line_height` 与 `base_line`，二进制导出则保留其 `head` 表的 ascent / descent。分页和对齐需要在 320 × 170 像素的实际画布上复核。
