# C 语言终端 ASCII 字符动画

将视频抽帧后转换为 ASCII 字符画，再用 Windows C 程序在终端中播放。项目由 Python 图片转换脚本和 C 播放器组成，当前主流程生成标准灰度字符画；播放器保留了高分辨率彩色帧的兼容代码，但仓库暂未提供对应的生成脚本。

## 功能

- 使用 FFmpeg 将视频按指定帧率抽取为 JPG。
- 使用 Python + Pillow 将 JPG 批量转换为 TXT 字符画。
- C 播放器按音频时钟播放 10 FPS 字符画，终端尺寸变化时自动重新布局。
- 播放器兼容 `RGB`、`Letters`、`Mono` 三种显示模式；当前转换脚本只生成标准灰度字符画，彩色模式需要额外的高分辨率帧和 `colors.rgb` 数据。
- 播放时按 `Space` 暂停/继续，按 `C` 切换颜色模式，按 `Q` 或 `Esc` 退出。

## 环境

- Windows Terminal（需要启用 ANSI/Virtual Terminal 支持）
- Python 3
- Pillow：`python -m pip install Pillow`
- FFmpeg：将视频抽帧时使用
- GCC、MinGW 或 Visual Studio C 编译器

本机推荐目录：

```text
D:\FFmpeg\bin\ffmpeg.exe
D:\Orca\orca-work\
```

## 快速开始

### 1. 准备视频并抽帧

将视频放入 `videos/`，例如 `videos/input.mp4`，在项目根目录执行：

```powershell
ffmpeg -i videos/input.mp4 -vf fps=10 frames/%04d.jpg
```

播放器按每帧 100 毫秒运行，因此推荐使用 `fps=10`。`frames/` 中的图片应按 `0001.jpg`、`0002.jpg` 的格式连续编号。

### 2. 转换为字符画

```powershell
python convert.py frames --output ascii --width 100
```

默认输出到 `ascii/`，每张图片生成一个同名 TXT 文件。默认宽度为 100 列，高度会根据原图比例和字符高度补偿自动计算。

### 3. 编译播放器

播放器使用 Windows 多媒体 API 播放 WAV 音频，MinGW 编译命令如下：

```powershell
gcc player.c -o player.exe -lwinmm
```

也可以使用 Visual Studio 的开发者终端编译；需要链接 `winmm.lib`。

### 4. 播放

将 `player.exe` 放在包含 `ascii/` 的项目目录中，然后运行：

```powershell
.\player.exe --mute
```

如果项目目录中存在 `music.wav`，直接运行 `player.exe` 会尝试同步播放它。`fullscreen.cmd` 会在 Windows Terminal 中新开窗口运行播放器。

播放器会优先查找 `ascii_hd/0001.txt`；如果该文件不存在，则使用 `ascii/0001.txt`。当前仓库的 `convert.py` 只生成后者，因此推荐使用标准模式。`ascii_hd/` 和 `colors.rgb` 属于尚未自动化的实验性输入格式。

## 播放控制

| 按键 | 操作 |
|---|---|
| `Space` | 暂停或继续 |
| `C` | 在 RGB、Letters、Mono 模式间切换（仅在存在 `colors.rgb` 时生效） |
| `Q` 或 `Esc` | 退出 |

终端至少需要约 65 列 × 19 行。基础字符画建议使用 100 列 × 28 行；窗口过小时播放器会提示放大终端。程序会使用 ANSI 光标定位和颜色转义序列，因此应在 Windows Terminal 中运行，而不是旧版控制台窗口。

## 播放前检查

播放器提供不播放动画的检查模式：

```powershell
.\player.exe --check
```

它会检查字符画帧的尺寸；如果使用实验性的高分辨率模式，还会检查 `colors.rgb` 是否与帧数匹配。当前检查逻辑不会报告中间缺失的帧编号。

## 自动化测试

在项目根目录运行：

```powershell
python -m pip install -r requirements.txt
python -m unittest discover -s tests -v
```

测试在临时目录生成图片和字符帧，不需要 FFmpeg 或本地视频。Windows 下需要将 MinGW GCC 加入 `Path`，测试会编译 `player.c` 并运行 `--check`。其他系统只运行转换测试。

GitHub Actions 在推送和拉取请求时运行同一套 Windows 测试，也可以在 **Actions → ASCII Animation CI → Run workflow** 手动触发。终端显示、按键和音画同步仍需手动验证。

## 项目文件

```text
README.md        项目说明
convert.py       JPG 批量转 ASCII TXT
player.c         Windows C 播放器
fullscreen.cmd   在 Windows Terminal 中启动播放器
videos/          原始视频（本地目录）
frames/          视频抽取的 JPG（本地生成）
ascii/           基础字符画 TXT（本地生成）
ascii_hd/        高分辨率字符画 TXT（实验性，本地生成）
```

视频、图片序列、字符画、音频和编译产物默认被 `.gitignore` 排除，不会随普通 `git add .` 上传。仓库只保存源代码、脚本和文档。

## 参考

项目参考 B 站视频《用 C 语言搓出阿哈〈无中生有〉！》（BV1YWsa6VE3K）。请仅使用自己拥有或获准使用的视频和音频素材。
