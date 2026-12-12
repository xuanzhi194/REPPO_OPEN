# REPPO R2

**创作团队：purazone**

> **欢迎大家复刻、学习和优化 REPPO R2，禁止商用。**
>
> 欢迎自己动手做一台，也欢迎通过 Issues 分享经验、通过 Pull Request 提交改进。purazone 在本版本中提供的原创内容仅限非商业用途，禁止据此销售整机或套件、售卖固件或提供收费服务。[非商业使用许可](./LICENSE) · [适用范围与历史版本](./LICENSES/README.md)

REPPO R2 是一款以 ESP32-S3 为主控的桌面终端。转动或按下旋钮，可以在 320 × 170 的屏幕上操作待办、番茄钟、电子书和体感小游戏。项目包括设备固件、可编辑的 GUI Guider 界面工程，以及 R2 v4 板的原理图和网表。

> **NXP GUI Guider 许可提示**　工程中标有 NXP 专有声明的生成代码、模板及相关组件受《NXP Online Code Hosting Software License Agreement》约束。按该协议，接收或使用相关软件即与 NXP 订立协议，其中的源码分发授权限于协议定义的 Authorized Systems。purazone 原创部分的许可范围见本页末尾。[随附 NXP 协议全文](./REPPO_GUI_LVGL软件/LICENSE.txt) · [第三方文件与适用范围](./docs/licensing.md)

想了解更多产品信息，欢迎访问 [REPPO 官网 www.reppo.top](https://www.reppo.top/)。在官网的创作工具中，你可以用自然语言改造 Reppo，比如输入“把主页标题改成我的名字”，再在浏览器里交互预览改动后的软件界面。项目创作目前向 VIP 会员开放。[进入在线创作与预览](https://www.reppo.top/projects.html)

## 从哪里开始

| 如果你想… | 入口 | 可以找到什么 |
| --- | --- | --- |
| 构建固件或修改设备行为 | [REPPO_R2固件](./REPPO_R2固件/README.md) | ESP-IDF 应用、板级驱动、固件实际编译的界面、分区表和主机测试 |
| 修改页面、控件、图片或字体 | [REPPO_GUI_LVGL软件](./REPPO_GUI_LVGL软件/README.md) | GUI Guider 工程文件、原始素材、生成代码及迁移到固件的方法 |
| 对照原理图理解硬件 | [REPPO_R2硬件](./REPPO_R2硬件/README.md) | 电源、主控、下载链路、显示与传感器等分区的局部图、位号和信号说明 |

## 构建与烧录

主固件使用 **ESP-IDF v5.3.5**，目标为 **ESP32-S3-WROOM-1-N16R8**（16 MB Flash、8 MB PSRAM）。从仓库根目录进入固件目录，在已激活该版本的 ESP-IDF 终端中运行：

```sh
cd "REPPO_R2固件"
idf.py build
```

连接设备后，用实际串口替换下例中的 `/dev/ttyUSB0`（Windows 下例如 `COM3`）。USB-C 接口通过 CH340C 连接主控下载串口。

```sh
idf.py -p /dev/ttyUSB0 flash monitor
```

仓库提供板级 `sdkconfig` 和分区表。普通更新默认保留 `storage` 中的待办、灵感记录和电子书。首次写入出厂示例数据时，请按固件文档中的 `REPPO_FLASH_FACTORY_STORAGE` 步骤单独操作。[固件与存储说明](./REPPO_R2固件/README.md)

离线功能可以直接构建。要使用联网语音转写和整理，在固件目录将 `main/voice_secrets.example.h` 复制为 `main/voice_secrets.h`，填入自己的 HTTPS 服务地址和设备令牌，再编译烧录。本地配置已加入 Git 忽略规则。语音服务需自行提供，模型供应商 API Key 保存在服务端。[语音配置与接口约定](./REPPO_R2固件/README.md#可选的联网语音)

在有 Python 3 和 `cc` 的开发机上，可以在固件目录运行回归测试，无需连接开发板。部分测试会启用 AddressSanitizer 和 UndefinedBehaviorSanitizer：

```sh
python3 -m unittest discover -s scripts/tests
```

## 工程之间如何配合

修改硬件驱动时，可以先在[完整原理图](./REPPO_R2硬件/schematic/REPPO_R2_Schematic_v4.png)定位元件，再用[网表](./REPPO_R2硬件/netlist/Netlist_Reppo_R2_Schematic_v4_2026-11-28.tel)核对网络和引脚。主应用在 [main](./REPPO_R2固件/main/)，板级驱动在 [components/BSP](./REPPO_R2固件/components/BSP/)。

GUI Guider 设计工程使用 LVGL 8.3.10。固件使用 LVGL 8.3.11，编译的是自己目录中的 [components/ui_custom](./REPPO_R2固件/components/ui_custom/)。修改界面并导出 C 代码后，先按 [GUI 工程说明](./REPPO_GUI_LVGL软件/README.md#重新生成字体)重建运行时字库，再将页面改动合入固件。养成和阅读页的最终换行效果可在浏览器或桌面模拟器中核对。

开发时还可以从这些入口运行独立工具：

- 在浏览器里预览固件中的界面，用网页控件模拟旋钮、电池和 IMU 输入。[浏览器模拟器](./REPPO_R2固件/web-simulator/README.md)
- 构建独立的产测固件，检查板载外设。该工程使用自己的分区表。[factory_test](./REPPO_R2固件/factory_test/)
- 从电脑通过 BLE 写入时间、电子书或词表，或测试图片传输。[设备交互脚本](./REPPO_R2固件/scripts/)

## 授权与署名

本版本的非商业使用许可涵盖 purazone 原创的固件、GUI 代码、美术、文档和硬件设计。分享原作或改进版时，请保留 purazone 署名和许可声明，并标明所做的修改。首版 `452eaef` 已授予的权利仍按当时的许可执行。[许可全文](./LICENSE) · [授权范围与版本说明](./LICENSES/README.md)

界面字体与点阵的来源和许可随仓库提供。GUI Guider 的专有生成代码及预编译库仍受 NXP 条款约束，公开分发 ESP32-S3 固件或模拟器前需要解决这部分授权。[字体版权与许可](./LICENSES/fonts/README.md) · [第三方分发说明](./docs/licensing.md)
