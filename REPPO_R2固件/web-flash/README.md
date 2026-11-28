# REPPO R2 浏览器固件更新

此工具为已装有兼容引导程序和 [R2 正式固件分区表](../partitions.csv) 的 ESP32-S3 板更新应用。网页清单只向 `0x10000` 写入 `project-name.bin`，其余分区中的设备配置、待办、灵感与图片均保留。

新板、空白芯片或仅刷过独立产测分区表的设备，应从固件目录使用 `idf.py -p <串口> flash` 写入正式固件的引导程序、分区表及应用。需要同时初始化示例数据时，见[固件说明](../README.md)。

## 准备镜像

在固件目录激活 ESP-IDF 环境并编译，再复制应用镜像到网页目录。

```sh
idf.py build
# macOS / Linux
bash web-flash/scripts/prepare-firmware.sh
```

Windows PowerShell 使用 `.\web-flash\scripts\prepare-firmware.ps1`。两个脚本都从 `build/project-name.bin` 复制到 `web-flash/firmware/`。发布给他人使用的镜像应从空的设备凭据配置构建。

## 启动并更新

1. 在固件目录运行 `python3 -m http.server 8080 --bind 127.0.0.1 --directory web-flash`，或在 Windows 上双击 `web-flash/start-server.bat`。
2. 在桌面 Chrome 或 Edge 打开 [localhost:8080](http://localhost:8080)。页面通过 CDN 加载 ESP Web Tools，需要能访问该依赖。
3. 用 USB 数据线连接 REPPO R2，关闭占用端口的串口监视器。点击「更新应用固件」，选择设备的串口并确认，完成前保持 USB 连接。

对外部署时，将准备好的 `web-flash/` 放在 HTTPS 静态站点。[烧录清单](firmware/manifest.json) 与应用镜像需放在同一目录。
