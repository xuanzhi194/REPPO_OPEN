# REPPO R2 界面工程

创作团队 **purazone**

欢迎学习、修改和优化界面。purazone 原创的 GUI 代码及美术素材仅限非商业用途，**禁止商用**。NXP、LVGL 和字体等第三方内容各自沿用原许可。[非商业使用许可](../LICENSE) · [授权范围与历史版本](../LICENSES/README.md)

这里保存了 REPPO R2 的屏幕布局、交互事件、字体和美术素材。用 NXP GUI Guider 打开 [reppo_r1_gui.guiguider](reppo_r1_gui.guiguider) 可以编辑界面。文件名沿用早期工程，当前保存的是 R2 使用的 320 × 170 横屏设计，包含主页、待办、专注、设置、阅读等 18 个页面。工程记录的编辑器版本是 **1.10.1-GA**，模拟目标为 **LVGL 8.3.10、16 位色**。

| 位置 | 在这里做什么 |
| --- | --- |
| [reppo_r1_gui.guiguider](reppo_r1_gui.guiguider) | 在编辑器中打开工程，调整控件、页面样式和事件。 |
| [import/image](import/image)、[import/font](import/font) | 查找导入的原图、动画帧和字体。工程以相对路径引用图片，移动工程时需保留这层目录。 |
| [generated](generated) | 查看导出的 C 页面、事件、图像数组、字体字模以及 MicroPython 资源。页面初始化位于各个 `setup_scr_screen_*.c`。 |
| [custom](custom) | 维护预览中的自定义交互、状态和语言处理。 |
| [lvgl](lvgl)、[lvgl-simulator](lvgl-simulator/README.md)、[lib/native](lib/native) | 使用随工程的 LVGL 源码、SDL2 桌面模拟器和预编译的高级控件库。 |
| [ports](ports)、[temp](temp) | 查看 Linux、QNX 移植入口，以及 Guider 保存的目标板和模拟器配置头文件。 |

## 编辑与预览

已使用 GUI Guider 1.10.1-GA 打开工程并重新导出 18 个 C 页面。重建字库后，已在 Apple Silicon macOS 上编译 SDL2 模拟器，并核对番茄钟、养成对话和阅读正文的画面。

1. 使用工程保存时的 GUI Guider **1.10.1-GA** 打开本目录的 `.guiguider` 文件。以当前入口页 `screen_reppo` 为起点，可沿页面跳转查看主页 `screen_main` 和各功能页。
2. 图片替换与控件改动在编辑器内完成。重新生成代码时，检查 `generated/` 中的页面、事件和资源差异。
3. 在模拟器中检查页面切换、旋钮焦点及中英文文本是否超出控件。已有 C 导出也可以直接在桌面上编译运行。[桌面模拟器说明](lvgl-simulator/README.md)

### 重新生成字体

| 页面 | 控件与字号 | 设备与桌面模拟器采用的字体 |
| --- | --- | --- |
| 番茄钟 `screen_pomodoro` | 秒表、倒计时按钮 14 px，开始、重置按钮 16 px（默认状态） | [思源宋体 Regular](import/font/SourceHanSerifSC-Regular.otf) |
| 养成 `screen_keep` | 对话文字 14 px | [Liberation Sans Regular](import/font/LiberationSans.ttf) |
| 阅读 `screen_book` | 正文 16 px | [Liberation Sans Regular](import/font/LiberationSans.ttf) |

在 GUI Guider 中选择「生成代码 → C」。设计文件中养成对话和阅读正文使用[思源黑体 Regular](import/font/SourceHanSansSC_Regular.otf) 作为编辑器预览字体。在本项目上，1.10.1-GA 直接为这两处导出 Liberation Sans 时会停在生成步骤。

重新导出后，从仓库根目录运行下列命令。脚本将这两个控件的运行时字库切换为 Liberation Sans，并重建动态文本所需的字形，包括国际音标。桌面模拟器和固件使用同一套字库，以保持原阅读换行及养成对话宽度。需要 `lv_font_conv` 1.5.3。[字库重建说明](../REPPO_R2固件/font_library/README.md) · [字体许可](import/font/Licenses)

```sh
python3 'REPPO_R2固件/font_library/rebuild_fonts.py'
```

## 把界面改动带到固件

ESP32-S3 固件使用自己的 **LVGL 8.3.11** 和独立的 UI 组件。先比较本次 Guider 导出的差异，再把需要的页面、事件、图片和字模合入 [固件 UI 组件](../REPPO_R2固件/components/ui_custom)。对 `custom/` 逐文件合并，保留固件侧的翻页时钟、中文字库、语言处理和设备回调。两个目录已有独立改动，整目录覆盖会丢失设备端代码。

Wi-Fi 页面导出后需按固件说明检查顶层键盘回调。最后从固件目录重新配置和编译，在真机上检查显示、旋钮焦点和按键行为。[固件移植说明](../REPPO_R2固件/README.md)

## 第三方许可

NXP 模板、生成代码及高级控件库带有各自的许可标识。`lib/native/` 中的 `libdecoder.a`、`libopenh264.a` 和 `librlottie.a` 参与桌面模拟器链接。来源清单另列 OpenH264、rlottie、SDL2 和 LVGL 等组件。请保留这些随附条款及版权信息。[NXP 许可原文](LICENSE.txt) · [组件来源清单](SCR.txt) · [LVGL 许可](lvgl/LICENSE)

本项目目标为 ESP32-S3。NXP 许可第 1.2 和 2.1(e) 条将所涉源码的分发与授权系统关联，当前工程材料尚未证明该目标获得相应授权。随附开源字体的版权和许可可在字体目录查阅。[字体许可](import/font/Licenses) · [NXP 对非 NXP 平台的答复](https://community.nxp.com/t5/GUI-Guider/Gui-Guider%E7%94%A8%E4%BA%8E%E9%9D%9ENXP%E7%9A%84%E4%BA%A7%E5%93%81%E6%98%AF%E5%90%A6%E5%8F%AF%E4%BB%A5%E8%B4%AD%E4%B9%B0License/m-p/2292230/highlight/true)

面向 ESP32-S3 分发时，可按项目清单核对生成页面、模拟器依赖、字体原件与板端字模。[许可选型与第三方文件清单](../docs/licensing.md)
