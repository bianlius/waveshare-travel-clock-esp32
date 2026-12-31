# 新年快乐 · 烟花时钟预览

![金色烟花组成新年快乐，余烬随风飘落](embers.gif)

[完整视频（18 秒）](embers.mp4) 从 23:59:50 开始，前 10 秒正常燃放烟花，零点时四束烟花依次炸开成字。

这是独立的桌面效果预览，未接入固件。画面按微雪屏幕的 240×240 像素绘制，每秒 25 帧。手写笔画和余烬运动见 [embers.h](embers.h)。

安装 C 编译器和支持 libx264 的 FFmpeg 后，在仓库根目录执行以下命令。生成的视频和动图保存在 `artifacts/new-year/`。

```sh
sh tools/new-year-preview/render.sh
```
