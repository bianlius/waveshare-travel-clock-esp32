# 工程与开发参考

[返回首页](../README.md)

Travel Clock ESP32 参考了 [GVIEW-Engine](https://github.com/zhengjunlang-bit/GVIEW-Engine) 中的 GVIEW Travel 2.5，支持微雪 ESP32-S3-Touch-LCD-1.54 和 FoloToy AI Passport。两款设备共用应用逻辑，各自构建固件。工程可独立编译，无需另行获取 GVIEW-Engine 仓库。

共用页面、资源和数据位于 `main/`，GVIEW 渲染器、字体和视口计算位于 `components/`。各设备的 LCD／SPI 驱动随板级实现存放。

## 共用代码与设备适配

页面、宝可梦动画、商店、存档、网络及闹钟运行逻辑只维护一份；两种固件和模拟器
直接编译共用源码。硬件启动、显示、实体按键和音频驱动分别放在
`ports/waveshare/` 与 `ports/ai-passport/`，模拟主机服务放在 `ports/desktop/`。
新增公共源文件只需登记一次 `main/shared_sources.txt`；各构建入口读取同一份清单。
目录、接口和新增功能约定见[工程结构说明](../ports/README.zh_CN.md)。

## 电脑模拟（macOS）

AI Passport 的 **320×240 横屏**构建目标见 [ports/ai-passport](../ports/ai-passport/README.zh_CN.md)，共用当前页面及素材，操作沿用微雪版；包含独立的固件门禁和横屏模拟器。

双击 [Run Simulator.command](../ports/desktop/Run%20Simulator.command) 编译并打开当前版本；已编译应用位于 `artifacts/desktop/GVIEW Travel Simulator.app`。模拟器复用正式页面、渲染器、原生字体及全部 61 种伙伴，包含最低 100 金币的定价与原版人物服饰预览。方向键和 Enter 对应设备左右键与中键，按住或配合 Shift 执行长按；也可直接点击窗口里的按钮。

模拟存档独立保存，网络、天气和传感器使用模拟值。操作、构建与后台检查见 [桌面模拟器说明](../ports/desktop/README.md)。

模拟器下方的“上一只／下一只”按钮或 `[`／`]` 快捷键可直接循环切换全部宝可梦，显示当前名称和序号；所选伙伴在本机免费解锁并保存，方便查看动画。

## 工程资源与构建产物

`main/`、`components/`、`assets/`、`ports/`、`tools/`、`tests/` 是当前工程。构建与当前素材编辑所需的资源已纳入仓库。

小遥已从当前游戏和商店移除；相关美术、参考图、生成器和历史实现保留在本机 `artifacts/retired-characters/may-2026-11-14-before-removal.zip`，不参与当前固件编译。

`build/` 是可重新生成的编译缓存。最近一次通过构建的固件、配套 ELF／MAP、音频镜像、烧录参数与角色截帧保留在本机 `artifacts/firmware/`，文件校验和见该目录的 `SHA256SUMS.txt`；清理 `build/` 后可按[编译与刷机指南](flashing.md)重新构建。`artifacts/` 不纳入版本控制。

## 硬件

- ESP32-S3、16 MB Flash、8 MB PSRAM
- 240×240 ST7789 屏幕、CST816 触摸、ES8311 音频
- LCD：GPIO38/39/21/45/40/46；触摸：GPIO41/42，复位 GPIO47；音频：GPIO8/9/10/12，功放 GPIO7；电池采样：GPIO1、GPIO2

界面统一使用 320×240 内部画布，LCD 显示中央 240×240 区域（逻辑 x=40～279）。所有页面按 1:1 像素传输，普通图片、动画和 UI 图标不再随屏幕二次缩放。商店动画按所有帧的范围居中，设置菜单保留右侧半圆旋转布局，圆心在屏幕右侧之外，原始图标按 1:1 像素显示；花园使用原版风格的 224×98 三色草地资源，完整轮廓和实心绿色中心按 1:1 像素绘制，草地底图带稀疏的浅绿色细草纹，无黑影，植物保持资源原尺寸并以根部落在草地内。普通界面文字统一使用 16×16 汉字、8×16 英文数字的原生像素字形；首页时间保留较大的 22 像素高的点阵字形，天气卡片文字也按 LCD 实际像素绘制。板载 QMI8658 加速度计默认开启自动旋转，每 100 毫秒检测一次姿态；竖立稳定约 0.4 秒后，画面自动切换至 0°、90°、180° 或 270°，触摸坐标随画面转换。平放或接近斜角时保持当前方向；未检测到传感器时保持默认方向。可在系统设置中关闭自动旋转，关闭后保持当前方向；开关状态会保存，重启后继续生效。

## 功耗与渲染

省电策略：音频停止后约 2 秒关闭采样计时器、音频解码器和功放，播放时再开启；首页音乐音量设为 0 时停止 MP3 解码。静态页面画面与上一帧相同时跳过 SPI 传输；屏幕亮度不随无操作时间改变，渲染帧率也不因亮度降低而改变。亮度按五组每日定时值切换，默认 07:00 为 4 档、09:00 为 8 档、17:00 为 6 档、19:00 为 4 档、23:00 为 2 档；已有自定义定时值保持不变。电池 ADC 每 10 秒采样一次。

渲染任务按 40 ms 的绝对周期运行，超时后跳过已过期的周期，不连续补画旧帧；LCD 发送完成后用信号量归还图像缓冲区，绘制下一帧与上一帧的发送可以重叠。微雪森林背景共用约 5.8 KB 的不透明像素段缓存，颜色变化继续实时生效；前景树沿用原有缓存。每 5 秒输出 `[travel_perf]`，包含实际帧率、绘制／准备／等待／发送平均耗时、最慢绘制耗时、森林帧数及超时帧数，便于真机对照。

## 首页与森林素材

首页太阳在右边缘额外覆盖 4 像素并裁剪，避免缓慢位移后出现空隙；闪烁星星、商店服饰预览及花园植物均限制在微雪屏幕的可见区域内；滚动的场景元素保留原有运动方式。

首页把地面、海面、骑行场景和云一起下移 70 像素，保留原版云贴近地面的相对位置；顶部时间、太阳和底部信息都处在 240×240 可视区域内。左上实时时间使用 18 号逻辑字、约 22 像素物理字形；时间与日期使用 6 像素左边距，太阳覆盖右侧可视边缘。飞行宠物的初始位置与每次动画目标都同步下移 70 像素，保持原版宠物与人物的相对距离、横向活动范围和飞行节奏。人物和车轮连同服饰每 8 秒在中心左右各 24 像素往返一次，起步和转向时减速、中段加速；向前时人物按原节奏踩踏，车轮正转速度提高约 50%；后退时脚部保持静止姿势，车轮继续低速正转，保持 1:1 像素显示。凌晨睡眠场景保留人物、帐篷与篝火。首页插画在白天和夜间均约每 20 分钟向左缓慢移动最多 4 像素再回原位；时间、日期、天气、电量、城市、温度和植物提示随顶部图层向左最多 3 像素、向下最多 2 像素。所有变化都在可视区域内，以减少长期静止画面造成的残影风险。睡眠时隐藏骑行图层。其他场景图案不在每帧插值放大，太阳保留原有光晕渐变。首页扩展画布使用完整像素索引，避免底部图案回绕到顶部。首页实际渲染仅覆盖 LCD 可见的 240×240 区域，减少森林场景里不可见树木的绘制工作。

森林原版素材保留作为顶部树冠的生成输入；`tools/pack_imagegen_forest.py` 将 `assets/forest_top/` 中的树冠打包为当前使用的图片资源。首页的云、房屋、草、海面等固定尺寸图片仍按现有坐标绘制。

首页恢复原有场景切换，森林按原来的随机条件出现；使用图片技能为 `treeF0`～`treeF3`、`senlinB` 生成顶部树冠；五张素材都保持原宽、高 240 像素，使用原来的 1 位／4 位索引格式与调色板。树冠两侧留出透明边缘，避免树木进入屏幕中央时出现平直的裁切线。各图从原图第 30 行起到树根的像素原样保留；顶部新增树冠与原图前 30 行在接缝处融合。编辑后的透明 PNG 在 `assets/forest_top/`，可运行 `python3 tools/pack_imagegen_forest.py` 重新生成 `*Top.h`。森林沿用原版横向起点、滚动速度和回环坐标；纵向按原图高度锚定，树根仍贴近下移 70 像素后的草地，新增树冠向屏幕顶部展开。屏幕画面先合成到独立缓冲区，再由 SPI 任务发送，渲染任务按 25 帧/秒的节拍唤醒；四棵前景树在进入森林场景前预解码，首页滚动位移按原版 20 帧/秒的每秒速度换算。当前使用顶部树冠素材，配置位于 `main/PAGE/HOME/home.c`。

## 显示性能与文字渲染

森林性能诊断：原设置最高 20 帧/秒，森林绘制约 29 ms、画面准备约 8 ms、SPI 发送约 27 ms；启用树木预解码后绘制约 25～27 ms。把目标设为 30 帧/秒时实际约 24～25 帧/秒，因此正式目标设为 25 帧/秒。

显示诊断：ST7789 使用 240×240、RGB565、4 线 SPI；当前 SPI 模式为 0，实测时钟 40 MHz，森林整帧发送约 26～27 ms。板上 LCD 排线没有引出 TE 同步信号，因此移动画面仍可能出现扫描与写入相遇造成的撕裂。对照仓库原版 ESP32-C3 驱动，原版请求 80 MHz SPI、发送 320×170 像素，并把 ST7789 帧率寄存器 `C6` 设为 `0x01`（约 111 Hz）；本版发送 240×240 像素、使用 40 MHz SPI，也设置 `C6=0x01`。两版整帧数据量分别是 108800 和 115200 字节，实际差异主要来自 SPI 吞吐与面板时序，不取决于 CPU 性能。原版代码同样没有 TE 同步，不能据此认定它在所有运动场景都不会撕裂；仅改变 SPI 模式或图片资源无法保证消除撕裂。

普通文字在 LCD 实际像素上绘制；启用原生文字渲染的页面在缓冲区分配或绘制失败时会直接报错，避免悄悄回退到旧画布字体。滚动列表按多行文字自动增加行高，长 Wi-Fi 名称和密码会换行。搜索 Wi-Fi 列表的单行项目高 28 像素，双行项目高 44 像素；选中框和滚动位置按每项实际高度调整。成功、失败、金币不足等提示逐行按 LCD 实际字形宽度居中，整段在屏幕中央显示；文字全程保持原生像素绘制并定时消失，避免透明度变化时退回旧字体。页面切换或重建顶部按钮前清除旧提示，避免旧提示对象指向新页面对象。

## 花园素材

花园草地原资源 `floorPic`（255×98）原样保留。微雪适配图位于 `assets/garden/floorPicWS.png`，生成记录与提示词位于 `assets/garden/generation.json`；`python3 tools/pack_garden_floor.py` 读取原始生成图，输出适配 PNG 并打包为 224×98 的 `floorPicWS.h`。打包保留原版 RGB565 三色，只有草地外部透明，中心为连续的绿色种植区。

花园使用生成后打包的稀疏草纹底图，草纹尺寸很小、颜色仅使用原版三种柔和绿色；草面保持连续不透明，没有黑影。原版大型草叶叠加已移除。原始生成图为 `assets/garden/floorPicWS-sparse-generated.png`，设备使用 `assets/garden/floorPicWS.png`；`floorPicWS-smooth.png` 保留先前纯色版本。

## MP3 音频

首页音乐、闹钟、番茄钟和计时器的铃声共用 10 首 MP3。曲目包括真新镇、宝可梦中心、紫苑镇、训练家对战、若叶镇、自然公园、圆朱市、未白镇、113 号道路和凯那市，取自 [Pokémon Red](https://www.zophar.net/music/gameboy-gbs/pokemon-red)、[Pokémon Gold](https://www.zophar.net/music/gameboy-gbs/pokemon-gold) 和 [Pokémon Sapphire](https://www.zophar.net/music/gameboy-advance-gsf/pokemon-sapphire) 的音乐存档。默认首页曲目是未白镇。`tools/prepare_mp3.py` 下载并核验源文件，再编码为 12 kHz、单声道、40 kbps；`tools/pack_sound_data.py` 将 MP3 打包进 12 MB 的 `sounddata` 分区镜像。

MP3 保持原始 PCM 幅度，音量由 ES8311 控制。界面 0～100% 直接对应编解码器 0～100 档；0% 使用硬件静音，100% 对应默认音量曲线的 0 dB。播放中调节由音频任务应用，关闭编解码器后会记住音量并在下次播放时恢复。

```bash
python3 tools/prepare_mp3.py
python3 tools/pack_sound_data.py
```

固件和音频数据分开烧录。`idf.py flash` 烧录启动程序、分区表和应用；还需把 `build/sounddata.bin` 烧录到分区表指定的 `sounddata` 偏移（当前为 `0x312000`），否则音乐无法播放。

## 设备帧图检查

启用 `GVIEW_UI_AUDIT` 后，固件自动遍历页面并通过串口导出最终 LCD 帧；诊断模式会禁止写入设置和 Wi-Fi 存储，使用内存中的演示数据。捕获脚本需要 Python 的 pyserial 和 Pillow。

```bash
idf.py -DGVIEW_UI_AUDIT=ON -p <设备串口> flash
python3 tools/capture_ui.py --port <设备串口> --output artifacts/ui-audit
idf.py -DGVIEW_UI_AUDIT=OFF -p <设备串口> flash
```

导出目录包含各页面 PNG 与 `contact-sheet.png`。正常固件必须使用 `GVIEW_UI_AUDIT=OFF`。首页闹钟及植物提示、三项系统设置和加速车轮的检查：

```bash
python3 tests/test_home_sun.py
python3 tests/test_home_plant_hint_persistence.py
python3 tests/test_system_settings_navigation.py
python3 tests/test_home_bike_motion.py
```

九个商店分类、旧角色存档回退、购买保存和原版骑行动画的主机检查（需要 Pillow，无窗口）：

```bash
python3 tests/test_player_character.py
```

角色截帧位于 `build/player-character-check/characters.png`，分类文字截帧为同目录下的 `shop-bike.png` 和 `shop-headgear.png`。检查复用正式 GVIEW 引擎、原版人物资源和 LCD 原生字体，覆盖九个分类的单行显示；顶部按键提示未完整模拟。

购买／装备逻辑可在主机运行：

```bash
cc -std=c11 -Wall -Wextra -Werror tests/test_shop_model.c main/PAGE/SHOP/shop_model.c -o /tmp/gview-shop-model-test
/tmp/gview-shop-model-test
```

后台保存与重启首选网络、失败轮换、认证与 DHCP 超时、异步扫描恢复、迟到事件、32 字节中文 SSID、10 组记录及写入失败的回归检查：

```bash
python3 tests/test_wifi_reconnect.py
python3 tests/test_wifi_ssid.py
```

Wi-Fi 键盘的字符覆盖、三键导航和长度边界检查：

```bash
cc -std=c11 -Wall -Wextra -Werror tests/test_wifi_keyboard.c main/PAGE/INPUTTXT/wifi_keyboard.c -o /tmp/gview-wifi-keyboard-test
/tmp/gview-wifi-keyboard-test
```

顶部提示、短按优先和触摸映射的回归检查（含番茄钟启停、Wi-Fi 列表首尾、空列表、扫描中、连接中、混合行高滚动，以及长按松开不重复触发短按）：

```bash
python3 tests/test_button_hints.py
python3 tests/test_system_settings_navigation.py
python3 tests/test_power_menu_music_toggle.py
python3 tests/test_garden_persistence.py
```

## 许可与素材

许可说明见 [LICENSE](../LICENSE)：参考工程 GVIEW-Engine 保留原 [MIT 许可证](../LICENSES/GVIEW-Engine-MIT.txt)；`bianlius` 拥有权利的部分按 [PolyForm Noncommercial 1.0.0](../LICENSES/PolyForm-Noncommercial-1.0.0.md) 提供，未经授权不得商用。

第三方代码和素材的来源、许可范围见 [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md)。仓库包含宝可梦相关音乐与像素素材；这些素材不受上述两种许可证授权，来源标注不等于再分发许可。使用或再分发时请自行确认相应权利。
