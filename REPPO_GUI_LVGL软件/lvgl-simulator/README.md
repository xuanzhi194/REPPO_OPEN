# REPPO R2 桌面模拟器

模拟器通过 SDL2 建立窗口，在桌面运行 [界面工程](../README.md) 中的 C 页面和自定义交互。`main.c` 初始化 LVGL、显示和输入驱动，再调用 `setup_ui` 和 `custom_init`。

## 在 Apple Silicon Mac 上运行

需要 C 编译器、GNU Make 和 SDL2 开发库。随工程提供的 `lib/native/*.a` 含有 macOS arm64 对象。若已通过 Homebrew 安装 SDL2，在本目录执行以下命令。

```sh
sdl_prefix="$(sdl2-config --prefix)"
CPATH="$sdl_prefix/include" LIBRARY_PATH="$sdl_prefix/lib" make -j4
make run
```

生成的程序位于 `build/bin/simulator`。未接设备时仍可查看界面布局、动画和交互焦点。固件使用的板级驱动在 [固件目录](../../REPPO_R2固件) 中。

Windows、Linux 环境应使用为对应平台提供的 GUI Guider 模拟工具链及匹配架构的本地库。工程中也保留了 [Linux 和 QNX 移植文件](../ports)。
