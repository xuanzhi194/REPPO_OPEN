# REPPO R2 授权与第三方分发说明

本清单针对 ESP32-S3 版 REPPO R2，以及仓库中由 GUI Guider 1.10.1-GA 导出的界面。随附第三方文件继续适用各自的许可。

## purazone 原创部分的授权

**欢迎复刻、学习和优化，禁止商用。** 本版本中 purazone 原创的固件、GUI 代码、美术、文档及硬件设计仅限非商业用途。可以制作自用设备、修改代码和电路、分享改进成果。分享时请保留署名、版权和许可声明，并注明修改。首版 `452eaef` 已授予的权利仍按当时的许可执行。[非商业使用许可](../LICENSE) · [适用文件与历史版本](../LICENSES/README.md)

当前[硬件目录](../REPPO_R2硬件/)提供 v4 原理图 PNG、网表和 18 张裁图。裁图继承原图权属，图中的 EDA 标志仍归相应权利人。若要让他人改板并复刻整板，应补齐可编辑的原理图和 PCB 布局布线工程、工程所需的器件符号与封装、BOM 和必要的装配信息；Gerber 与钻孔文件可作为制造输出一并提供。[OSHWA 对硬件设计源文件的定义](https://oshwa.org/definition/)

## GUI Guider 与 LVGL 哪些可以分发

**当前随附材料没有显示 NXP 已授权把这套生成界面面向 ESP32-S3 公开分发。** 工程中的 NXP 协议 v1.2 第 1.2、1.5 节界定了授权系统和 NXP 产品。第 2.1(e) 节允许为授权系统在 GitHub 等渠道分发源码，要求附协议并显著告知接收者适用条款。第 2.1(c) 节另行限制对象码分发，第 4 节保留第三方开源组件本身的许可。SCR 的部分条目同时列有 MIT 来源和 NXP 出站许可，并引用与随附协议标识不同的版本，实际授权范围应由适用协议或 NXP 书面确认。[项目随附协议](../REPPO_GUI_LVGL软件/LICENSE.txt) · [组件清单 SCR](../REPPO_GUI_LVGL软件/SCR.txt) · [NXP 对 ESP32 场景的答复](https://community.nxp.com/t5/GUI-Guider/%E5%9F%BA%E4%BA%8EGUI-Guider%E8%AE%BE%E8%AE%A1%E8%BD%AF%E4%BB%B6%E5%BC%80%E5%8F%91%E7%9A%84LVGL-UI%E7%95%8C%E9%9D%A2%E7%A8%8B%E5%BA%8F-%E7%94%A8%E4%BA%8E%E5%85%AC%E5%8F%B8%E7%9A%84%E4%BA%A7%E5%93%81%E5%BC%80%E5%8F%91%E4%BC%9A%E6%9C%89%E4%BE%B5%E6%9D%83%E7%9A%84%E9%97%AE%E9%A2%98%E5%90%97/m-p/2145789)

| 仓库里的具体内容 | 针对 REPPO R2 的发布处理 |
| --- | --- |
| LVGL 核心、可追溯的开源驱动，以及明确标有 `SPDX-License-Identifier: MIT` 的文件 | 可按各自的开源条款分发，保留版权和许可证。例如 [GUI 的 LVGL](../REPPO_GUI_LVGL软件/lvgl/LICENSE)、[固件的 LVGL](../REPPO_R2固件/components/lvgl/LICENCE.txt)、[模拟器 main.c](../REPPO_GUI_LVGL软件/lvgl-simulator/main.c) 和 [nxp_gg_utils.c](../REPPO_GUI_LVGL软件/ports/linux/nxp_gg_utils.c)。LVGL 内嵌库及字体仍要逐项看来源。 |
| 两套 UI 中带 NXP 专有声明的页面、事件、初始化代码、模板和 MicroPython 入口 | 覆盖 GUI 的 [generated](../REPPO_GUI_LVGL软件/generated/) 和 [custom](../REPPO_GUI_LVGL软件/custom/)，以及固件实际编译的 [components/ui_custom](../REPPO_R2固件/components/ui_custom/)。取得覆盖 ESP32-S3 的书面许可，或依据自有交互规格和美术原件，用上游 LVGL 独立实现。模板内加入的业务代码须厘清来源，协议第 5 节另有改作约定。 |
| [设计工程 .guiguider](../REPPO_GUI_LVGL软件/reppo_r1_gui.guiguider)、[板卡预览图](../REPPO_GUI_LVGL软件/import/board/simulator.png)、`temp/` 和 `ports/` | 设计文件混有布局、事件代码和板卡模板描述，预览图取自工具模板。可单独整理权属明确的原创布局说明、文案和原画。整份工程及模板须核清许可；同目录中带独立开源文件头的文件按其原许可处理。 |
| [lib/native](../REPPO_GUI_LVGL软件/lib/native/) 中的 libdecoder、OpenH264、rlottie 静态库，以及模拟器随附 DLL | SCR 将三份预编译静态库列为 NXP 出站许可。保留时需确认具体二进制的来源、目标平台和再分发权；也可移除未使用的高级控件依赖，或从许可明确的上游为所需功能重建。SDL2 等依赖分别携带自己的许可。[OpenH264 上游许可](https://github.com/cisco/openh264/blob/v2.1.1/LICENSE) · [rlottie 上游许可](https://github.com/Samsung/rlottie/blob/master/COPYING) |

板端固件与[浏览器模拟器](../REPPO_R2固件/web-simulator/)都会编译固件侧的 UI。准备分发时，要把源码、可下载的固件和交付浏览器的 WebAssembly 一起核对。取得 NXP 书面许可时，宜明确列出 ESP32-S3、源码仓库、固件镜像和浏览器预览包这几个用途。

## 项目中的字体和字模

开源字体以原权利人的条款随包分发。GUI 设计工程、板端 C 资源、MicroPython 的 `.fnt` 以及移植用合并字库均已迁移。字体家族、混合字形的来源、版权声明和许可全文见[字体清单](../LICENSES/fonts/README.md)，对应的实际子集和重新生成说明见[固件字库目录](../REPPO_R2固件/font_library/README.md)。

| 使用位置 | 当前字形来源 |
| --- | --- |
| 番茄钟、养成、阅读 | 番茄钟的仿宋字形改用思源宋体。养成和阅读的西文改用与 Arial 字宽兼容的 Liberation Sans Regular。为兼容 GUI Guider 1.10.1-GA 的 C 导出，这两个控件在编辑器画布中使用思源黑体，导出后由重建脚本绑定到 Liberation Sans。随附的字库保留了运行时需要的音标和 Font Awesome 图标。[字形来源与重建方法](../REPPO_R2固件/font_library/README.md) |
| 语音待办与灵感 | 语音页正文和标题均用思源黑体 Regular 替换 Arial Unicode，保留 16 px 正文、22 px 标题及各自完整字符集。[正文](../REPPO_R2固件/main/voice_todo_font.c) · [标题](../REPPO_R2固件/main/voice_todo_title_font.c) |
| LVGL 的 16 px 中文示例字库 | 思源宋体与 Font Awesome 图标，覆盖原来的 1,413 个码点。C 符号、配置项和示例文件名沿用 LVGL 8 的 `simsun` 接口，便于现有调用代码继续工作。 |
| LCD、产测、打地鼠 | LCD 与产测的 ASCII 点阵由公有领域的 Unscii-8 生成。游戏的 5 × 7 字形来自 X.Org `font-misc-misc` 1.1.3 发行包中的公有领域 `6x10.bdf`，去除留白后保留原游戏的字符单元与间距。[X.Org 源发行包](https://www.x.org/releases/individual/font/font-misc-misc-1.1.3.tar.xz) |
| 工程原有开源字体 | 编辑器素材、LVGL 示例和测试所带的字体各有版权与许可，独立分发 GUI、固件或预览包时，按实际用到的字形一并附上相应说明。[字体清单](../LICENSES/fonts/README.md) |

两份 LVGL 8 字体查找实现同步修正了字符映射的右边界。查找子集之后的第一个码点时会继续检查下一段映射，避免读取相邻字形。C 字库与动态加载的 `.fnt` 已用同一套字形数据核对。[LVGL 字体加载回归用例](../REPPO_R2固件/components/lvgl/tests/src/test_cases/test_font_loader.c)

## 发布 ESP32-S3 版本时

独立分发某个子项目时，请一并附上该部分的项目许可、字体许可及实际使用的第三方通知。NXP 员工在 2026 年 1 月答复，GUI Guider 仅支持 NXP 平台，未提供所询问的商业许可证。若团队没有另行取得覆盖 ESP32-S3 的书面授权，可以用上游 LVGL 独立实现界面，再构建固件和网页预览包。[NXP 关于非 NXP 平台商业许可的答复](https://community.nxp.com/t5/GUI-Guider/Gui-Guider%E7%94%A8%E4%BA%8E%E9%9D%9ENXP%E7%9A%84%E4%BA%A7%E5%93%81%E6%98%AF%E5%90%A6%E5%8F%AF%E4%BB%A5%E8%B4%AD%E4%B9%B0License/m-p/2292230/highlight/true)
