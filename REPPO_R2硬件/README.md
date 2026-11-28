# REPPO R2 硬件 · v4 原理图导读

**创作团队**　purazone

v4 电路设计、完整原理图、图中裁片和网表由 purazone 以 **CERN-OHL-W-2.0** 授权。本导读正文与原创说明图采用 **CC BY 4.0**，转载时请署名 purazone，并标明修改。此版本提供原理图和网表，尚缺可编辑 PCB 工程与装配资料。[硬件许可全文](../LICENSES/CERN-OHL-W-2.0.txt) · [文档许可全文](../LICENSES/CC-BY-4.0.txt) · [授权范围](../LICENSES/README.md)

从 USB-C 接口可以沿两条路径读这块板。一条把 USB 或电池电源送到主控、屏幕和灯链，另一条把电脑的串口数据送到 ESP32-S3。主控启动后，通过一条共享 I²C 总线读时间、运动和电量，用独立的并口驱动显示屏，用 I²S 接收麦克风数据。

[完整原理图 PNG（6644 × 4704）](schematic/REPPO_R2_Schematic_v4.png) · [原始网表 TEL](netlist/Netlist_Reppo_R2_Schematic_v4_2026-11-28.tel) · [固件板级驱动](../REPPO_R2固件/components/BSP/)

图签标识为 `Reppo_R2_Schematic_v4` / `Reppo_R2_Board_v4`，图面更新日期为 2026-11-24，网表文件名日期为 2026-11-28。以下 18 张局部图均从同一张原图截取。网表可用文本编辑器打开，在 `$NETS` 下搜索信号名即可看到相连的“器件.焊盘”。例如 `DS_SDA` 中的 `U12.8` 是主控模组的第 8 脚，对应 GPIO15。

[电源路径](#电源路径) · [主控与下载](#主控与下载) · [时钟与传感器](#时钟与传感器) · [输入与输出](#输入与输出) · [安装与接地](#安装与接地)

## 电源路径

```mermaid
flowchart LR
    USB["USB-C VBUS"] --> D1["D1"] --> IN["USB_5V_IN"]
    IN --> CHG["U15 TP4056"] --> BAT["VBAT · 单节锂电池"]
    IN --> D3["D3"] --> SYS["VFINAL"]
    BAT --> Q3["Q3"] --> SYS
    SYS --> LDO["LDO1"] --> V33["VCC33 · 主控及外设"]
    SYS --> SW["U11"] --> RGB["V_RGB · RGB 灯链"]
    SYS --> KEY["U16 长按开关"]
    KEY -. VOL_EN .-> LDO
    KEY -. VOL_EN .-> SW
```

### USB-C 接口与输入电源

USB1 的两组 VBUS 触点汇合后经肖特基二极管 D1 接入 `USB_5V_IN`。CC1、CC2 分别通过 5.1 kΩ 的 R4、R3 下拉到地，使供电端能识别设备接入。两种插头方向的 D+ 触点并为一根线，D− 也同样并接，之后送往 U14 串口桥。

![USB1 的 VBUS、CC 下拉、D+/D− 与输入二极管 D1](schematic/sections/usb-c.png)

### 单节锂电充电

U15（TP4056）的 VCC、CE 接 `USB_5V_IN`，BAT 接 `VBAT`。电池连接器 U19 的 2 脚接 `VBAT`，1 脚接地。R7（3.3 kΩ）从 PROG 接地，用来设定充电电流。主控通过 GPIO19 读取 `BAT_CHARGE`（CHRG#）、通过 GPIO20 读取 `BAT_FULL`（STDBY#），二者均为低有效状态信号。

![TP4056、PROG 电阻 R7、状态线与电池连接器 U19](schematic/sections/charger.png)

### USB 与电池供电切换

`VFINAL` 是双电源汇合点。接入 USB 时，`USB_5V_IN` 经 D3 向它供电，同时抬高 P 沟道 MOSFET Q3（AO3401）的栅极，关断电池支路。拔掉 USB 后，R14（10 kΩ）将栅极下拉，电池经 Q3 向 `VFINAL` 供电。因此 `VFINAL` 随输入来源变化。

![D3、Q3 和栅极下拉 R14 构成的双电源切换支路](schematic/sections/power-path.png)

### 长按开关机

U16（EC190708-3-29CE-EBD7）直接由 `VFINAL` 供电，KEY 引脚读取编码器的按压信号 `BT_LV_ENTER`。图纸将长按时间标为 3 秒。U16 输出的 `VOL_EN` 同时控制 LDO1 和 U11，使主控电源和灯链电源可以一起开关。按键检测由 U16 完成，主控关机时仍有一条按键唤起供电的路径。

![U16 的 KEY 输入、VOL_EN 输出及直接供电支路](schematic/sections/power-key.png)

### 3.3 V 稳压

LDO1（ME6211C33M5G-N）从 `VFINAL` 取得输入，CE 接 `VOL_EN`，输出逻辑电源 `VCC33`。C5 和 C12 分别接在输入、输出端与地之间。`VCC33` 供给 U12 主控，也供给显示接口、蜂鸣器、IMU 和麦克风等外设。

![LDO1 及其 1 µF 输入、输出电容](schematic/sections/regulator.png)

### RGB 灯链供电

U11（SGM2553YN6G/TR）在 `VOL_EN` 有效时，将 `VFINAL` 接到灯链专用的 `V_RGB`。灯珠颜色由另一路 `WS2812B` 数据信号决定。

**v4 元件值核对**　原图和网表均将 ILIM 对地电阻 R1 标为 6.8 kΩ。厂商手册给出的推荐范围为 20–387 kΩ，该板的实际限流点需要结合装配和实测确认。[SGMICRO 数据手册，第 2–3 页](https://www.sg-micro.com/rect/assets/dc9ebb62-2e54-4caf-ab9f-1f6ae3210c46/SGM2553_SGM2553D.pdf)

![SGM2553 将 VFINAL 接入 V_RGB，ILIM 外接 R1](schematic/sections/rgb-supply.png)

### 电池电量检测

U23（CW2015CHBD）的 CELL 采样端通过 R21 接 `VBAT`，VDD 通过 R22 从同一电池取电。C20、C21 分别对这两条支路滤波。固件经 `DS_SDA` / `DS_SCL` 读电芯电压与估算剩余电量，`VBAT_ALERT` 则由 ALRT# 单独接到 GPIO8。配合 U15 的两根充电状态线，界面可以分别显示电量和充电状态。[电池驱动](../REPPO_R2固件/components/BSP/bat_percent/)

![CW2015 的 CELL 与 VDD 支路、I²C 和低电量提醒线](schematic/sections/fuel-gauge.png)

## 主控与下载

### ESP32-S3 主控和上电复位

U12 为 ESP32-S3-WROOM-1-N16R8 模组。C14、C15 在 3.3 V 输入旁去耦，R13（10 kΩ）和 C3（1 µF）组成 EN 脚的上拉与上电延时网络。`CHIP_PU` 同时接自动复位电路。原图在 GPIO35、GPIO36、GPIO37 处标注了本模组的使用限制。

![ESP32-S3-WROOM-1-N16R8 供电、EN 延时、外设信号及 GPIO 标注](schematic/sections/mcu.png)

| 接口 | 原理图网络与 ESP32-S3 GPIO |
| --- | --- |
| 共用 I²C | DS_SDA → 15，DS_SCL → 16 |
| 电量与充电状态 | VBAT_ALERT → 8，BAT_CHARGE → 19，BAT_FULL → 20 |
| 编码器与按压 | BT_LV_A → 1，BT_LV_B → 2，BT_LV_ENTER 经 D4 → 5 |
| 六轴 IMU | IMU_INT1 → 4，IMU_INT2 → 18 |
| 数字麦克风 | I2S_SCK → 42，I2S_WS → 41，I2S_SD → 40 |
| 灯链与蜂鸣器 | WS2812B → 17，BEEP_PWM → 7 |
| 屏幕控制 | TFT_RESX → 39，TFT_CSX → 38，TFT_DCX → 45，TFT_WRX → 48，TFT_RDX → 47，TFT_BLK → 3 |
| 屏幕数据 | TFT_DB0 至 TFT_DB7 依次接 21、14、13、12、11、10、9、46 |

### USB 转串口

USB1 的 D+、D− 接到 U14（CH340C）。从电脑发出的数据沿 U14 的 TXD 到达主控 `U0RXD`，主控输出则由 `U0TXD` 回到 U14 的 RXD。U14 由 `USB_5V_IN` 单独供电，所以串口桥的供电与 U12 的 3.3 V 使能分属两条路径。

![CH340C 的 USB 差分线、UART、握手线与电源](schematic/sections/usb-uart.png)

### 自动复位与下载模式

CH340C 的 DTR、RTS 经 R5、R6 和交叉连接的 Q1、Q2 控制两个输出。Q1 可拉低 `CHIP_PU` 复位主控，Q2 可拉低 `GPIO0` 选择下载模式。烧录工具按顺序切换 DTR、RTS，使主控在复位释放时采样到下载所需的启动脚状态。[乐鑫 ESP32-S3 启动模式说明](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/advanced-topics/boot-mode-selection.html)

![Q1、Q2 与 ESP32-S3 的 CHIP_PU、GPIO0](schematic/sections/auto-reset.png)

## 时钟与传感器

### 实时时钟与共用 I²C 上拉

U17（RX8130CE）保存日期和时间。VDD 和 VIO 接 `VCC33`，备用电源脚接 `VBAT`，主电源关闭后仍可由接入的电池维持走时。R19 将 SDA 上拉到 3.3 V，R20 将 SCL 上拉到 3.3 V，两者均为 4.7 kΩ。RTC、IMU 和电量计共用这对上拉和同一组 GPIO。

![RX8130CE 的主电源、备用电源与两根 I²C 上拉电阻](schematic/sections/rtc.png)

### 六轴惯性传感器

U21（LSM6DSRTR）提供三轴加速度和三轴角速度。CS 接 `VCC33` 选择 I²C 接口，SDO/SA0 接地，对应的七位地址为 `0x6A`。采样数据通过共用 I²C 读取，INT1、INT2 各有独立连线，可将传感器事件送至主控。C17、C18 分别给 I/O 与核心电源去耦。[IMU 驱动](../REPPO_R2固件/components/BSP/LSM6DSR/)

![LSM6DSRTR 的 I²C 选择、供电和两根中断线](schematic/sections/imu.png)

### I²S 数字麦克风

U22（ZTS6672）通过三根线把声音送入主控。ESP32-S3 输出位时钟 `I2S_SCK` 和字选择时钟 `I2S_WS`，麦克风在 `I2S_SD` 上输出采样数据。SELECT 接地，固定声道选择。C19 跨接 VDD 与地。[麦克风驱动](../REPPO_R2固件/components/BSP/MIC/)

![ZTS6672 的 BCLK、LRC、DATA、SELECT 和去耦电容](schematic/sections/microphone.png)

## 输入与输出

### 旋转编码器与确认键

SW1 转动时产生 A、B 两路相位错开的信号，固件读取 GPIO1、GPIO2 的变化顺序来判断方向。按下旋钮会使 `BT_LV_ENTER` 接地。此信号一路直达 U16 的 KEY 脚，另一路经主控分区中的 D4 到 GPIO5，使同一个旋钮兼具菜单确认和长按开关机功能。

![SW1 的 A、B、按压触点与接地端](schematic/sections/encoder.png)

### ST7789 屏幕与背光

FPC1 连接屏幕模组。11–18 脚依次为 `TFT_DB0` 至 `TFT_DB7`，八根数据线配合 5–9 脚的复位、片选、数据/命令、写和读信号组成 8080 并行接口。背光单独控制，`TFT_BLK` 经 R15 驱动 Q4，用低侧开关控制接到 FPC1 第 21–24 脚的背光支路。[LCD 引脚定义](../REPPO_R2固件/components/BSP/LCD/lcd.h)

![ST7789 屏幕的 FPC 引脚定义及 Q4 背光驱动](schematic/sections/display.png)

### 十颗可寻址 RGB 灯

GPIO17 的 `WS2812B` 信号送入第一颗灯 U1 的 DIN，各灯的 DOUT 连接下一颗的 DIN，最后一颗为 U10。灯珠的数据逐级传递，十颗灯的电源则并联在 `V_RGB` 和 GND 之间。C1、C2（各 4.7 µF）位于该电源支路上。固件按链上的顺序写入每颗灯的颜色。[灯链驱动](../REPPO_R2固件/components/BSP/RGB/)

![U1 至 U10 的单线数据级联与共用供电](schematic/sections/rgb-chain.png)

### 无源蜂鸣器

BUZZER1 的一端接 `VCC33`，另一端通过 Q5 接地。GPIO7 输出的 `BEEP_PWM` 经 R17（1 kΩ）驱动 Q5，以脉冲频率控制音调。R18 将基极下拉，在驱动端释放时保持关断，D2 跨接蜂鸣器两端，为关断时的感性电流提供回路。图中的 4 kHz 是蜂鸣器标称频率。

![PWM 基极驱动、Q5 低侧开关和 D2 续流路径](schematic/sections/buzzer.png)

## 安装与接地

### 接地螺丝孔

网表将 SCREW2、SCREW3、SCREW4 列为 M3 螺丝。三个安装位的焊盘均接板上 GND，因此与电源地、外设地处于同一网络。

![SCREW2、SCREW3 和 SCREW4 的公共接地](schematic/sections/mounting.png)
