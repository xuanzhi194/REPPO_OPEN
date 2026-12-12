# Reppo OS (ESP32-S3 + LVGL)

Reppo R2 是一块 ESP32-S3 桌面终端：320×170 横屏，带按压的旋转编码器。固件在 `main`，界面在 `components/ui_custom`。对应的可编辑界面工程位于 [REPPO_GUI_LVGL软件](../REPPO_GUI_LVGL软件/)。

欢迎学习、编译和优化固件。purazone 原创固件代码仅限非商业用途，**禁止商用**。固件编入的 LVGL、GUI Guider 模板及字体各自沿用原许可。[非商业使用许可](../LICENSE) · [授权范围与历史版本](../LICENSES/README.md) · [字体版权与许可](../LICENSES/fonts/README.md)

当前主链路：

- 主页进入待办、专注、阅读、游戏和设置。设置里可以切换中英文，选择记在 NVS。待办内容和 WiFi 名称始终可以显示中文。
- 时间以 RX8130 为准。WiFi 连上后用 SNTP 对北京时间（`CST-8`）并写回 RTC；手机 BLE 连接后仍会下发本地时间。
- 电量由 CW2015CHBD 读取，和 RTC、IMU 共用 I2C0。低电告警 ALRT# 接 GPIO8。充电状态仍看 TP4056 的 CHRG / STDBY。
- IMU（LSM6DSR）和 RTC 共用 I2C0。拿起唤醒、番茄钟晃动停闹仍然保留。语音改为合加速度大于 3g 的一下敲击；游戏页打开时不响应这次敲击。
- 游戏页先用左右倾斜选择 Dino Run、Tilt Orb 或 Mole Smash（打地鼠），再进入对应玩法。三个最高分都在 NVS 命名空间 `DinoGame`。

## 可选的联网语音

从本目录复制本地配置，再填写自己部署的 HTTPS 服务地址（末尾省略斜杠）和设备令牌：

```sh
cp main/voice_secrets.example.h main/voice_secrets.h
```

设备使用 `X-Reppo-Device` 请求头。服务需实现以下两个 POST 接口。模型供应商的 API 密钥仅放在服务端。

| 路径 | 请求 | 成功响应 |
| --- | --- | --- |
| `/api/device/voice/asr` | `audio/wav`，16 kHz、单声道、16 位 PCM | JSON，`text` 为转写文本 |
| `/api/device/voice/refine` | JSON，`kind` 为 `todo` 或 `idea`，`text` 为转写文本 | JSON，`content` 为字符串。待办格式为 `标题\|分钟`，灵感格式为包含 `title`、`text` 的 JSON 字符串 |

本仓库提供上述设备端实现。接入语音需要另行提供兼容的服务；未配置时设备会在开始录音前提示，已保存的灵感仍可离线查看。设备令牌会编入本地生成的固件，请使用空凭据构建公开的二进制文件。[历史文本摘要代理](server/ai_proxy/) 提供独立的 `/v1/ai/summary` 接口。

## GUI Guider 移植后必做修改

每次从 GUI Guider 导出后，先按[字库重建说明](font_library/README.md)恢复运行时字形及养成、阅读页面的字体绑定，再比较导出文件与 `components/ui_custom/`，按改动逐项合并。固件的 `custom/` 包含设备端增补的翻页时钟、字库、语言与硬件交互逻辑。`generated/events_init.c` 以及主页、Reppo、待办列表和 Wi-Fi 页也含移植差异。保留这些实现，并在编译前核对以下两处。

### 1. 删除 WiFi 配置页多余的键盘回调

必须删除 `components/ui_custom/generated/setup_scr_screen_wificfg.c` 中如下三行。本工程不用 Guider 顶层键盘；保留会导致 WiFi 页显示异常。

```c
#if LV_USE_KEYBOARD != 0 || LV_USE_ZH_KEYBOARD != 0
    lv_obj_add_event_cb(ui->screen_wificfg_ta_password, ta_event_cb, LV_EVENT_ALL, ui->g_kb_top_layer);
#endif
```

### 2. 动图 `lv_animimg_set_src` 多余的 `false`（已兼容，不用手改）

Guider 仍会生成第 4 个参数 `false`。本仓库 LVGL 在 `lv_animimg.h` 已加兼容宏，多余参数会被丢掉，不必再删。

完成 WiFi 键盘删除后再执行 `idf.py reconfigure`（如有新 `.c`）和 `idf.py build`。

## Reppo Zero 手机自动校时

设备以手机的**本地墙钟**为准，RX8130 直接保存年月日时分秒，不转换 UTC，
也不推测时区。每次 App 建立 BLE 连接后主动同步一次，包括断开后重连。
WiFi 设置页继续保留。WiFi 已连接时，固件还会用 SNTP 对北京时间并写入同一颗 RTC；
两条路径都以最后一次成功写入为准。

### App 连接顺序

1. 连接设备，发现服务 `0x00FF` 和特征 `0xFF01`，安装通知处理并开启 notify。
   若 App 需要协商 MTU，可在此阶段完成；校时包只有 8/9 字节，无需扩大 MTU。
2. **准备实际写入时才读取手机当前本地时间**，向 `0xFF01` 写入 `0x10 TIME_SET`。
   不要使用扫描或建立连接之前缓存的时间。
3. 等待 `0x11 0x00`，表示 RTC 已写入且恢复走时，再执行 `0x06` 拉取 Todo 等操作。
   GATT write 成功只代表收包成功，不等于 RTC 已同步。
4. 收到 `0x11 0x01` 或等待结果超时（测试脚本为 5 秒）时，不标记同步成功；
   重试必须重新读取手机时间。同一连接一次只发一条校时请求；上一条尚未完成时，
   新的写入会返回 ATT 资源不足错误，应等上一条结果或重新连接后重试。

固件不会为了等手机而停止原有 RTC。收到有效时间后，主循环写入 RX8130，
随后刷新主页、timing 和 Keep 日期状态；断开连接后 RTC 继续自行走时。
通知暂不可用时，固件保留写入结果并重试；断开连接会清除该连接待处理的时间和通知，
正在写入的旧连接结果不会作为新连接的同步确认。

### `0x10 TIME_SET` 格式

| 字节 | 内容 |
| --- | --- |
| 0 | `0x10` |
| 1–2 | 年，小端，支持 2000–2099；2026 为 `0xEA 0x07` |
| 3 | 月，1–12 |
| 4 | 日，按实际月份和闰年校验 |
| 5 | 时，0–23 |
| 6 | 分，0–59 |
| 7 | 秒，0–59 |
| 8（可选） | 星期，0=周日 … 6=周六；设备最终按年月日计算星期 |

包含命令字的总长度必须为 8 或 9 字节。返回格式为 `0x11 status`，
`status=0` 表示成功，`status=1` 表示格式/日期错误或 RTC 写入失败。

### 本机验证

`python3 scripts/ble_send_phone_time.py` 使用运行脚本的电脑本地时间模拟手机下发，
需要安装 `bleak`。脚本会等到 RTC 成功确认后才报告成功。

无需设备的回归检查：

```sh
python3 -m unittest discover -s scripts/tests -p 'test_*.py' -v
```

实机联调应检查首次连接、断开重连、校时后断开仍走时、跨日同步及错误时间包。

## Todo 蓝牙 JSON 与标签

GATT 仍是服务 `0x00FF`、特征 `0xFF01`。校时成功后再同步待办。

下发：`0x02` 单包 JSON 数组，或 `0x03`/`0x04`/`0x05` 分片。拉取：`0x06`，设备 notify
`{"todo":[...],"taskDone":[...]}`。

每条 todo：

```json
{
  "content": "Read ten focused pages",
  "durationStr": "25MIN",
  "done": false,
  "plannedDate": "2026-09-08",
  "label": "study"
}
```

`label` 与扭蛋四类对齐，**可省略**（用户未选分类）：

| 约定值 | 含义 | 扭蛋 |
| --- | --- | --- |
| `work` / `1` / `工作` | 工作 | cat 0 |
| `study` / `2` / `学习` | 学习 | cat 1 |
| `life` / `3` / `生活` | 生活 | cat 2 |
| `fun` / `4` / `娱乐` | 娱乐 | cat 3 |
| 省略 / `""` / `null` | 未分类 | — |

也接受字段名 `category`、`tag`，或 `categoryIndex` 0–3。设备回读时固定输出
`label` 为上述英文小写 token（未分类为 `""`）。

SPIFFS `todo.csv` 列为 `name,duration_min,done,date,label`。旧的四列文件仍能读，缺的标签视为未分类。`screen_todosel` 在任务名上方显示 Work / Study / Life / Fun；未分类不显示。

语音待办由一下大于 3g 的敲击打开。识别后的日期默认是 RTC 上的今天；话里说到时长才写入分钟，没说到就留空。番茄钟闹钟、专注计时或游戏页打开时，这次敲击不会进入语音。

## screen_game：选关、Dino Run、Tilt Orb 和 Mole Smash

进入游戏页先到选关。三张卡片依次是 Dino Run、Tilt Orb 和 Mole Smash：向左或向右倾斜并稍停一下移动一格，一直斜着会继续移动；回正后停住。旋钮在 PLAY 和 HOME 之间选择，按下确认。停留在这一页时，大于 3g 的语音敲击不起作用。

Dino Run：点击跳跃，不能在空中再次起跳。仙人掌随机出现，速度逐渐增加到上限；撞击后点击 RETRY。转动旋钮暂停；暂停后继续旋转，在 RESUME 和 HOME 之间选择。

Tilt Orb：倾斜机身推动光球穿过从右侧驶来的光门，门缝里的点可以吃。转动或按下旋钮暂停，暂停后同样在 RESUME 和 HOME 之间选择。

Mole Smash（打地鼠）：一局 45 秒，草地上两排共六个洞。左右倾斜选列，前后倾斜选排，锤子停在瞄准的洞旁；敲一下机身或按一下旋钮砸下去。开局显示 READY? 时，当时的握持姿势被记为水平，暂停后继续也会重新记一次。

- 普通地鼠 10 分；戴安全帽的要敲两下，第一下打飞帽子，共 20 分；金色地鼠 50 分，停留时间短。
- 炸弹不要碰，砸中扣 3 秒并清空连击；放着不管会自己缩回去。
- 每连中 3 只倍率加 1，最高 x5。砸空、砸到炸弹会清空连击；地鼠自己跑掉不清空。
- 连续砸中 10 只，中间没有砸空也没碰炸弹，进入 6 秒 FEVER：得分翻倍、出鼠更快、不出炸弹。
- 时间到按得分给 0 到 3 颗星（500 / 2000 / 5000 分），破纪录显示 NEW BEST!。
- 运行中转动旋钮暂停；暂停后在 RESUME 和 HOME 之间选择。

敲击靠相邻两次加速度采样的突变来认，阈值是 `main/game_knock.h` 里的 `GAME_KNOCK_JERK_G`（0.35 g），两次敲击至少间隔 140 ms。敲击那一下会晃动读数，所以锤子用敲击前的瞄准位置，并在之后 150 ms 内不跟随倾斜。同一下既被旋钮又被敲击认到时只算一次。蜂鸣器给出砸中、连击、金鼠、炸弹、倒数和结算的短音，音量固定为 30%，遵守静音设置，番茄钟闹铃响着时不出声。

三个游戏的 HI 都在 NVS 命名空间 `DinoGame`：恐龙用 `best`，光球用 `tilt`，打地鼠用 `mole`。结束、暂停或退出时保存新纪录；分数没有超过纪录时不写入，失败后保留待保存值并每 5 秒重试。写入放在主任务的 LVGL 互斥锁外，游玩过程中不写 Flash。直接断电不会保存本局尚未结算的新纪录，可先暂停再关机。

当前输入层把实体按压转换成一次 ENTER 脉冲，因此退出不依赖长按，也不修改其他页面的旋钮规则。

灯效为低亮度青绿流水、恐龙起跳时向两侧展开的绿光、光球高度对应的灯位、里程碑闪光和碰撞红光。打地鼠时两颗灯跟着瞄准的那一列，砸中从该列向两侧扩散，金鼠闪金光，炸弹闪红光，FEVER 期间是彩虹流水，最后 5 秒两端红灯跳动。游戏灯会让位最近正在写入的现有灯效；退出只清理由游戏持有的灯帧。准备、暂停、结束和选关的灯效短暂显示后停止，保留原有自动息屏行为；运行中保持亮屏。

### 模块与 GUI Guider 覆盖

- `main/dino_game.c/h`、`main/tilt_game.c/h`、`main/mole_game.c/h`：不依赖 LVGL 或 ESP-IDF 的规则状态机、碰撞、计分。
- `main/dino_render.c/h`、`main/tilt_render.c/h`、`main/mole_render.c/h`：代码绘制场景和菜单，不依赖导出的图片或字体名。选关画面也在 `tilt_render.c`。打地鼠的像素字（数字、大写字母和少量符号）在 `mole_render.c` 里。
- `main/game_machine.c/h`：选关、三个游戏的生命周期、独立焦点组、IMU 倾斜、输入、灯效和打地鼠的音效队列。
- `main/imu_motion.c/h`：26 Hz 采样。游戏读取最近一次加速度；语音在合加速度大于 3g 时进入，游戏页打开时跳过。
  打地鼠进行中由 `imu_motion_game_mode(true)` 把 LSM6DSR 临时切到 104 Hz、每 10 ms 读一次，用来认敲击；暂停、结束或离开后回到 26 Hz。拿起、晃动的判断节奏不变。
- `main/game_knock.c/h`：敲击识别，不依赖 ESP-IDF。
- `main/game_score_storage.c/h`：最高分读写，NVS 命名空间 `DinoGame`，键 `best`、`tilt` 和 `mole`。
  启动时只读加载；UI 回调只更新内存，存储轮询负责提交及失败重试。
- `custom.c/h`：保留 `screen_game_custom_init` / `screen_game_buttion_add` 入口。
  `custom.c` 中是 Guider 预览用的弱符号，固件由 `main/game_machine.c` 的强符号实现玩法。
- `app_main_loop.c`：在现有 LVGL 互斥锁内调用 `game_machine_poll()`，锁外调用
  `game_machine_led_poll()` 和 `game_machine_storage_poll()`，无需新建游戏任务。

将界面设计侧的变更合入固件 `custom.c/h` 时保留这两个弱符号入口。
只要仍导出 `screen_game`，固件页面轮询就能挂接，不需要在 `generated/events_init.c/h`
或 `setup_scr_screen_game.c` 中添加游戏代码。Guider 单独预览显示入口占位；完整玩法在固件中。

所有游戏控件、定时器和输入状态只在主 UI 任务中访问。游戏使用一个绘制对象、一个
33ms LVGL 定时器和自己的焦点组；Guider 清空页面子对象、切屏或删除页面时均停止并释放。
实际切回主页放在事件处理完成后的页面轮询中，避免在点击事件栈内删除当前控件。
物理采用固定 10ms 步长，每帧最多补算 100ms，避免其他工作短暂阻塞后角色或障碍瞬移。

RGB 的新接口使用现有灯带互斥量，获取不到锁就跳帧，不在 LVGL 锁内调用灯带驱动。
200ms 的现有灯效优先窗口属于近期写入保护，不保存或恢复其他页面的静态灯帧。

### 游戏回归检查

```sh
python3 -B -m unittest discover -s scripts/tests -p 'test_dino_game.py' -v
python3 -B -m unittest discover -s scripts/tests -p 'test_tilt_game.py' -v
python3 -B -m unittest discover -s scripts/tests -p 'test_mole_game.py' -v
python3 -B -m unittest discover -s scripts/tests -p 'test_game_led.py' -v
python3 -B -m unittest discover -s scripts/tests -p 'test_game_machine.py' -v
idf.py build
```

前四项覆盖三套规则核心、敲击识别和灯带驱动；`test_game_machine.py` 编译工程自带 LVGL，以模拟按键、倾斜采样和软件显示检查选关、反复进入/退出，以及 Guider 的先清空、后延迟切屏，并启用内存/未定义行为检查。可设置 `REPPO_GAME_SNAPSHOTS` 为输出目录，保存选关、光球、跳跃、暂停、结束以及打地鼠各状态的 PPM 截图。实机仍需检查旋钮手感、倾斜方向、敲击阈值、蜂鸣器音量、帧率和灯效亮度；这些主机测试不会连接或烧录设备。


## 灵感闪记：共享语音入口与本地灵感本

一次大于 3g 的敲击打开共享入口，旋钮选择「记待办」「记灵感」「看灵感」，按下确认。
本次开机内记住上次录音模式。设置页的滚动列表也会追加「灵感闪记」，可直接离线回看，
不依赖敲击或 IMU。专注运行、番茄钟闹铃、游戏及语音页面打开期间仍保留原有敲击屏蔽。

灵感模式按「开始说」后，听到提示音再讲话。最长录音 15 秒，讲话后的连续约 1.2 秒
安静会提前结束；待办模式仍为 4 秒、约 0.6 秒静音结束。页面显示实测麦克风音量、
录音进度及秒数。识别和 AI 整理需要 WiFi，历史回看不需要联网。麦克风只在录音时启用，
识别完成后即释放 WAV，不让音频缓冲占着后续整理阶段的内存。

AI 整理灵感时保留原意、语气与细节，输出短标题和正文，不自动转换为待办。原始转写与
整理正文都保留，正文最多约 240 个字符。若整理请求失败，仍可预览和保存识别到的原话。
预览页提供「全文」「保存」「重说」「返回」，只有后台确认写入成功后才显示「已存入灵感本」。
写入失败或空间不足时保留当前草稿；返回入口可选「继续」，也可以先回看并删除旧记录后再保存。
草稿仅在 RAM 中，尚未确认保存时断电不会保留。

回看列表按最新顺序每页显示 3 条；旋钮选择，按下查看。详情页旋钮滚动正文，单击切换
原始转写/整理正文，双击返回。列表「删除」针对最近选中的记录，确认页显示标题；
选择「保留」不会删除。删除后会复用空槽，不自动覆盖旧灵感。

### 存储、容量与更新

- 文件：共享 SPIFFS 的 `/spiffs/inspirations.dat`；不占 Todo 列表或 NVS done 标记。
- 上限 500 条，每条固定 1632 字节，全部正文占 816000 字节（约 0.78 MiB，不含文件系统开销）。
- 每条包含 20 字节时间、64 字节标题、768 字节原话、768 字节正文，以及版本标记/序号/CRC。
  文本按完整 UTF-8 字符截断，时间未校准时留空，不制造假日期。
- 只保留偏移索引、当前页和详情缓存；大缓冲、队列载荷及索引放在 PSRAM。
  独立存储任务负责读写，不在 LVGL 锁内访问文件。
- 保存前检查共享分区余量，至少保留约四分之一给文件系统回收及其他数据；因此已有
  电子书/待办占用过大时，可能未到 500 条就提示空间不足。
- CRC 校验、先写正文后提交头部；启动忽略不完整/损坏记录，保留其他可读记录。
  文件系统本身的损坏仍需要实际硬件恢复与验证。

普通 `idf.py flash` 现在默认不刷 `storage`，避免固件更新覆盖灵感、待办和导入的电子书。
网页 app-only 烧录方式仍适用。只有首次出厂准备需要初始化样例数据时，显式使用：

```sh
idf.py -DREPPO_FLASH_FACTORY_STORAGE=ON reconfigure
idf.py build flash
# 出厂初始化完成后切回普通更新配置，避免以后误刷用户数据：
idf.py -DREPPO_FLASH_FACTORY_STORAGE=OFF reconfigure
```

### 模块与验证

`main/inspiration_storage.c` 管理固定记录、校验、排序及删除；
`main/inspiration_service.c` 管理后台请求/回复；`main/inspiration_ui.c` 以 LVGL 代码创建入口、
列表、详情、预览和确认页面，不修改 Guider 生成目录。
`main/voice_todo.c` 复用现有录音、识别和动画，分别处理待办与灵感提示词。

```sh
python3 -B -m unittest discover -s scripts/tests -p 'test_*.py' -v
# 可选：保存真实 LVGL 渲染的中英文页面、录音及整理状态 PPM 截图
REPPO_INSPIRATION_SNAPSHOTS=/absolute/output/dir \
  python3 -B -m unittest discover -s scripts/tests -p 'test_inspiration_ui.py' -v
idf.py build
```

主机测试覆盖重启恢复、容量、UTF-8 边界、半条写入、CRC 损坏、删除复用，以及真实 LVGL
输入、翻页、滚动、原话切换、保存失败、延迟回复和反复进出。实机需验证麦克风收音、
15 秒录音与 TLS 的连续内存余量、云端响应和旋钮手感；串口会打印录音前内部堆/PSRAM
剩余量及最大连续空闲块。
