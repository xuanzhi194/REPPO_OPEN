# REPPO 浏览器 UI 模拟器

直接运行此 ESP32 工程的 **LVGL 8.3.11 + GUI Guider C 页面、图片、字体、事件回调和可移植业务代码**。屏幕原生分辨率为 320×170。网页的设备外壳用于承载预览，屏幕里的内容由 LVGL 实时绘制，不是 HTML 仿制页面。

## 直接使用

在固件目录准备下文所列的 Emscripten、CMake 和 Ninja，再构建和启动本地服务：

```sh
python3 web-simulator/build.py
python3 web-simulator/serve.py
```

打开 **http://127.0.0.1:8766/**。构建产物保存在 `dist/`。之后可以直接启动本地服务查看，无需连接开发板。请通过 HTTP 服务访问，直接双击 `index.html` 的 `file://` 方式无法加载 WebAssembly。

如果端口被其他应用占用：

```sh
python3 web-simulator/serve.py --port 8770
```

## 操作

| 功能 | 操作 |
| --- | --- |
| 触摸屏预览 | 点击、拖动设备屏幕；坐标自动映射回 320×170 |
| 模拟旋钮 | 屏幕右侧圆形旋钮：拖动旋转、滚轮转动、点击确认；下方两个箭头也可以转动 |
| 切换焦点 | 左右方向键、上下方向键、Tab / Shift+Tab |
| 控件内左右 | Shift+左右方向键 |
| 确认 | Enter / 空格，或按下网页旋钮 |
| 游戏暂停 / 返回 | Esc（按原项目游戏的事件逻辑处理） |
| 直接查看页面 | 左侧页面列表；窄窗口下为顶部横向列表 |
| 控制时间 | 暂停 / 继续、1× / 2× / 5× / 10×、前进 10 秒 |
| 截图 | 导出设备原生 320×170 PNG |
| 检查控件 | 右侧控件列表显示 C 控件名、实际位置、尺寸、焦点和可见性 |
| 临时改文本 | 选择 label / textarea，在“运行时文本”里编辑并应用 |
| 数据注入 | “模拟输入”里修改电池 / Wi-Fi / BLE，调整 IMU，添加待办或灵感 |

文本编辑只影响当前运行实例；重新创建该页面会恢复源码的内容。它不是 GUI Guider 工程编辑器，也不会反写生成 C 代码。

## 复用范围

- `components/lvgl/src`：原项目完整 LVGL 软件渲染、控件、动画和计时器。
- `components/ui_custom/generated`：18 个页面、`events_init.c`、`widgets_init.c`、原始字体和图片；只编译引用到的图片资源。
- `components/ui_custom/custom`：原始 `custom.c`、语言切换和中文字库。
- `main`：扭蛋、养树、电子书、Dino / Tilt / Mole 三个游戏与绘制、游戏成绩、灵感库的可移植实现。
- `web-simulator/src/runtime.c`：浏览器显示 / 指针 / 按键驱动、时间调度、硬件服务适配、页面和控件检查。
- `components/BSP/RGB/ws2812b.c` 和 `main/app_led.c`：原始 10 颗 WS2812B 灯效、游戏输出优先级以及报警 / 答案生成任务。
- `web-simulator/src/hardware.c`：以协作式 fiber 执行原灯效任务，将 `led_strip_set_pixel / refresh / clear` 的真实 RGB 输出送到网页；LCD 亮灭、充电输入和蜂鸣任务的等待也在这里适配。
- `dist/build-info.json`：本次构建使用的全部源文件和页面清单。

原 ESP32 文件没有改动。为兼容 `gash_machine.c` 非 ESP 构建中缺少的函数声明，构建器仅对该源文件额外包含现有 `todo_label.h`，并链接原 `todo_label.c`。

页面直跳由浏览器适配器补齐预览上下文：待办详情和恢复页需要读取原待办列表的标签，因此即使从侧栏直接打开，也会先准备对应的列表数据。页面跳转等待进行中的转场结束，转场期间不接收重复设备输入。

模拟器只对 `custom.c` 和 `game_machine.c` 启用其现有的 ESP 平台分支，让灯效和 LCD 控制调用实际发生；对应驱动由浏览器适配器提供。GPIO17 / 10 颗灯珠来自原驱动配置。开机、BLE 配对、番茄钟黑屏进度 / 到时、答案生成、游戏移动 / 跳跃 / 结束灯效会跟随项目状态运行。灯带的颜色数值来自原 C 代码，网页中的扩散光晕不代表实机的光学亮度。

旋转仍按原 `lv_port_indev.c` 的 keypad 路径进入 LVGL。上一项使用 `LV_KEY_PREV = 11`，下一项使用 `LV_KEY_NEXT = 9`；键盘左键、逆向滚轮和逆时针旋钮统一使用这一语义。

## 模拟边界

| 能力 | 当前行为 |
| --- | --- |
| 页面、原图片 / 字体、动画、按键事件 | 运行原 C 实现 |
| 待办、番茄钟 / 秒表、扭蛋、游戏、灵感库 | 运行已接入的原业务逻辑；需要后台硬件任务的事件由浏览器适配器处理 |
| 电子书 | 使用原 `book_machine.c` 的非 ESP 预览示例书；尚未接入真机 SPIFFS / BLE 导入路径 |
| 图片展示 | 使用 GUI Guider 中的原预置图片；尚未接入真机图片上传和存储桥接 |
| Wi-Fi / BLE | 模拟状态、网络列表和连接完成；不访问无线硬件 |
| IMU | 由两个滑块注入加速度，供原体感游戏读取 |
| WS2812B 流水灯 | 运行原灯效 C 代码，呈现每颗灯的 RGB 输出；支持模拟时间暂停 / 加速 |
| LCD 亮灭和亮度 | 原专注 / 休眠 / 唤醒逻辑驱动网页屏幕亮灭 |
| 充电状态 | “USB 充电已接入”模拟输入；原休眠充电灯效按电量运行 |
| 录音、云端 AI、蜂鸣器声音 | 不运行实际功能；用数据注入或事件信息辅助验证，报警任务的等待和灯效仍运行 |
| NVS | 语言设置和游戏记录映射到本网站的 localStorage |
| 待办 / 归档 / 灵感文件 | 当前 WebAssembly 实例的内存文件系统；刷新或重启后重置 |
| 时间 | LVGL 使用模拟时钟；“时钟”页面使用电脑当前时间，不随模拟加速 |
| 浏览器后台 / 关闭网页 | 后台标签可能受浏览器限速，长时间离开后不补跑；关闭网页后停止 |
| ESP32 指令、完整 FreeRTOS、GPIO 电气 / 总线时序 | 不仿真；灯效任务通过协作调度适配，不能用来验证芯片性能、任务优先级、耗电或电气兼容性 |

暂停会冻结 LVGL 的模拟时间及输入轮询；页面直跳、检查控件等网页工具仍可使用。需要继续操作屏幕里的控件时，请先恢复运行。

## 修改 UI 后重新构建

已有本地 Emscripten SDK 时：

```sh
python3 web-simulator/build.py
```

默认寻找 `$EMSDK` 或 `~/.cache/reppo-web-simulator/emsdk`，也可以指定：

```sh
python3 web-simulator/build.py --emsdk /absolute/path/to/emsdk
```

首次准备编译器可参考 [Emscripten 官方安装文档](https://emscripten.org/docs/getting_started/downloads.html)。本次使用 Emscripten **4.0.23**；另外需要 CMake 和 Ninja：

```sh
mkdir -p ~/.cache/reppo-web-simulator
git clone https://github.com/emscripten-core/emsdk.git ~/.cache/reppo-web-simulator/emsdk
cd ~/.cache/reppo-web-simulator/emsdk
./emsdk install 4.0.23
./emsdk activate 4.0.23
```

回到固件目录执行 `build.py`。构建器会自动读取 `gui_guider.h` 的页面和控件、编译 C 代码、复制网页资源并更新 `dist/`。构建完成后刷新浏览器。增量对象文件保存在忽略目录 `.build/`，不会影响 ESP-IDF 的 `build/`。

只修改网页的 HTML / CSS / JS 时，也可以把 `web/` 中对应文件复制到 `dist/` 后刷新，不必重编译 C。

## 验证记录

详见 [VALIDATION.md](VALIDATION.md)。
