# Travel Clock ESP32

一款支持**微雪 ESP32-S3-Touch-LCD-1.54** 和 **FoloToy AI Passport** 的像素旅行时钟。白天，骑手和宝可梦伙伴穿过草地与森林。凌晨，画面切换到帐篷和篝火旁。

| 微雪 · 240×240 | FoloToy AI Passport · 320×240 |
| :---: | :---: |
| ![微雪骑行首页](docs/screenshots/home.png) | ![AI Passport 骑行首页](docs/screenshots/passport-home.png) |
| ![微雪森林场景](docs/screenshots/forest.png) | ![AI Passport 森林场景](docs/screenshots/passport-forest.png) |
| ![微雪明后两天天气](docs/screenshots/weather.png) | ![AI Passport 今天、明天和后天的天气](docs/screenshots/passport-weather.png) |

截图来自两款设备各自的 macOS 模拟器，天气为模拟数据。

## 主要功能

- **日常计时**　日历、闹钟、计时器和番茄钟，支持自选铃声和分时调节亮度。
- **旅行与收集**　在商店解锁跟随伙伴、服饰和自行车，在花园收获植物。
- **桌面展示（微雪版）**　支持烟花时钟、自动旋转和 HoloCubic 分光棱镜模式。

## 快速开始

- **在 Mac 上体验**　安装 Xcode Command Line Tools 后，双击 [Run Simulator.command](ports/desktop/Run%20Simulator.command)。用方向键和 Enter 模拟三键操作，详见[模拟器说明](ports/desktop/README.md)。
- **刷入微雪设备**　按[编译与刷机指南](docs/flashing.md)配置 ESP-IDF 5.5.2，分别烧录固件和音频镜像。首次启动后，在设置中连接 Wi-Fi 并选择城市，即可查看天气。
- **使用 AI Passport**　请看 [320×240 横屏版说明](ports/ai-passport/README.zh_CN.md)。

微雪普通模式下，在主画面左右滑动或短按 **PWR** 切页，短按 **BOOT** 进入商店，短按 **PLUS** 进入花园。长按 **PWR** 约 1.5 秒打开操作菜单。

[完整使用指南](docs/usage.md) · [工程结构](ports/README.zh_CN.md) · [硬件、素材与调试](docs/development.md)

## 来源与许可

本项目参考了 [GVIEW-Engine](https://github.com/zhengjunlang-bit/GVIEW-Engine) 的 GVIEW Travel 2.5。原工程保留 MIT 许可，作者 bianlius 拥有权利的部分采用 [PolyForm Noncommercial 1.0.0](LICENSE)，未经授权不得商用。宝可梦音乐与像素素材需另行确认使用和再分发权利，详见[第三方声明](THIRD_PARTY_NOTICES.md)。
