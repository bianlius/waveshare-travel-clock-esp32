# 微雪版编译与刷机

[返回首页](../README.md)

### 1. 安装工具并获取源码

按[乐鑫 ESP-IDF 5.5.2 安装指南](https://docs.espressif.com/projects/esp-idf/en/v5.5.2/esp32s3/get-started/)安装 ESP32-S3 编译环境。Windows 请打开安装程序提供的 **ESP-IDF Command Prompt**；macOS / Linux 请在终端执行 `. /你的/esp-idf/目录/export.sh`。工程和 ESP-IDF 的路径不要包含空格。

首次获取工程时执行：

```bash
git clone https://github.com/bianlius/waveshare-travel-clock-esp32.git
cd waveshare-travel-clock-esp32
```

项目已在 `CMakeLists.txt` 中指定 `esp32s3`，并包含 `sdkconfig.defaults`、分区表和 10 首 MP3，无需另行下载音频。已有本地工程时直接在工程目录继续。

### 2. 编译应用和音频镜像

在已激活 ESP-IDF 5.5.2 的终端、工程根目录中执行：

```bash
python tools/pack_sound_data.py
idf.py -DGVIEW_UI_AUDIT=OFF build
```

成功后会得到 `build/bootloader/bootloader.bin`、`build/partition_table/partition-table.bin`、`build/travel_clock_esp32.bin` 和 `build/sounddata.bin`。其中音频镜像由仓库内的 MP3 打包生成；`idf.py build` 不会自动生成音频镜像。构建产物位于 `build/`，不纳入 Git。

### 3. 烧录到设备

用可传输数据的 USB 线连接微雪 ESP32-S3-Touch-LCD-1.54。将下列命令中的 `PORT` 换成实际串口：Windows 如 `COM3`，macOS 如 `/dev/cu.usbmodem...`，Linux 如 `/dev/ttyACM0`。`idf.py flash` 烧录启动程序、分区表和应用；再把音频镜像写入当前分区表的 `sounddata` 地址 `0x312000`：

```bash
idf.py -p PORT flash
python -m esptool --chip esp32s3 -p PORT write_flash 0x312000 build/sounddata.bin
idf.py -p PORT monitor
```

串口没有出现时，按住 **BOOT** 键接入 USB 后松开；刷完后重新上电。微雪的[官方刷机教程](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.54/Firmware-Flashing)也有串口、下载模式和 Flash Download Tool 的图示。上述分开烧录方式在分区表不变时保留原有设置和花园存档。

### 可选：制作供 Flash Download Tool 使用的单文件镜像

若要按微雪教程在 `0x0` 烧录一个文件，可在编译和音频打包完成后执行：

```bash
python -m esptool --chip esp32s3 merge_bin --output build/travel-clock-full.bin --flash_mode dio --flash_freq 80m --flash_size 16MB 0x0 build/bootloader/bootloader.bin 0x8000 build/partition_table/partition-table.bin 0x10000 build/travel_clock_esp32.bin 0x312000 build/sounddata.bin
```

在 Flash Download Tool 中选择 **ESP32-S3 / USB**、`build/travel-clock-full.bin` 和地址 **`0x0`**。单文件镜像会覆盖设置、Wi-Fi 信息及花园存档。微雪教程中的固件下载链接是其官方测试固件，本项目请使用自己编译生成的镜像。

此前设备测试已覆盖屏幕、触摸、按键及 ES8311 音频播放；修改固件后请按实际设备重新验收。
