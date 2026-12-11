# 平板游戏系统：LVGL 9.6 更新包

## 已导入旧版时

将本包中的 `tablet-lvgl` 文件夹复制到工程的 `src` 目录，覆盖同名文件。你之前的 `main.c` 和 `CMakeLists.txt` 已接入相同的文件名与入口，这次不需要再加源文件或改函数名。

保存你正在编辑的文件，在 VS Code 底栏点击 **生成**，成功后按 **F5**。

## 首次导入时

将整个 `tablet-lvgl` 文件夹复制到 `src`。在工程根目录的 `CMakeLists.txt` 中，将原来的 `list(APPEND MAIN_SOURCES src/main.c)` 替换成：

```cmake
list(APPEND MAIN_SOURCES
    src/main.c
    src/tablet-lvgl/tablet_games.c
    src/tablet-lvgl/tablet_wallpaper.c
    src/tablet-lvgl/tablet_font.c
)
```

在 `src/main.c` 顶部添加：

```c
#include "tablet-lvgl/tablet_games.h"
```

在 `main()` 里保留 `lv_init()` 和原来的循环，将显示初始化和演示调用改为：

```c
sdl_hal_init(TABLET_WIDTH, TABLET_HEIGHT);
tablet_games_start();
```

## 运行后怎么用

- 启动直接进入 1024×600 桌面。点击 **设置 → 壁纸** 选山湖、雾蓝、塞舌尔白沙滩、海边金色日落或傍晚的开阔海面。点底部短横条回桌面；月历和应用栏没有底板。
- 右上角打开 **控制中心**，可切换深色、全屏或进入设置。
- 通过 **最近任务** 回到之前打开的应用。当前进程内保留本局；俄罗斯方块切走时自动暂停，回来后点继续。退出程序后不保留棋局。
- 主题与壁纸保存在程序工作目录下的 `tablet-display.cfg`；该目录不可写时，设置只在本次运行中生效。
- 壁纸和中文字体已内嵌，无需额外资源文件或网络。字体子集许可证见 `FONT-OFL.txt`。

### 海边照片来源

- [塞舌尔白沙滩 · Datingscout / Unsplash](https://unsplash.com/photos/a-sandy-beach-with-palm-trees-and-clear-water-KxKzp4e7gak)
- [海边金色日落 · Taylor Cowling / Unsplash](https://unsplash.com/photos/ocean-during-golden-hour-ZeqXEuIfOQk)
- [傍晚的开阔海面 · Hannah Reding / Unsplash](https://unsplash.com/pt-br/fotografias/foto-panoramica-da-hora-dourada-no-horizonte-do-mar-Ym-xDwD5K4A)
