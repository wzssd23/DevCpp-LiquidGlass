# DevCpp Liquid Glass

为 Windows 版 Dev-C++ 4.9.9.2 添加液体玻璃视觉效果。补丁使用桌面壁纸生成模糊背景，并为可识别的工具栏按钮、标签和弹出菜单绘制高光。它独立运行，无需替换 Dev-C++ 的程序文件。

## 快速使用

1. 确认 Dev-C++ 位于 `D:\Dev-Cpp\devcpp.exe`。如果安装在其他目录，请先按下方说明修改路径并编译。
2. 下载 [LiquidGlass.exe](./LiquidGlass.exe)，双击运行。若 Dev-C++ 尚未打开，补丁会自动启动它。
3. 将鼠标移到工具栏按钮上，或打开「文件」菜单查看效果。
4. 按 **Ctrl + Alt + G** 或再次运行 `LiquidGlass.exe` 即可关闭效果并恢复原界面。关闭对应的 Dev-C++ 主窗口时，补丁也会退出。

## 自定义安装路径与编译

下载 [LiquidGlass.cpp](./LiquidGlass.cpp)。如果你的安装目录不同，请同时修改源码中的两处路径，保留 C++ 字符串中的双反斜杠。

| 位置 | 默认值 |
| --- | --- |
| 文件开头的 `exe` 常量 | `L"D:\\Dev-Cpp\\devcpp.exe"` |
| `CreateProcessW` 的工作目录 | `L"D:\\Dev-Cpp"` |

先退出正在运行的补丁。在源码所在目录使用 Windows MinGW 的 g++ 执行以下命令，无需额外的第三方库。

```sh
g++ LiquidGlass.cpp -O2 -mwindows -loleacc -loleaut32 -lole32 -luuid -lgdi32 -luser32 -o LiquidGlass.exe
```

## 常见问题

- **双击后没有效果**　检查安装路径，并确认其他程序没有占用全局快捷键 Ctrl + Alt + G。补丁注册快捷键失败时会直接退出。
- **部分控件没有高光**　效果取决于 Windows 能否识别控件及其边界，部分自绘控件可能无法识别。
- **更换壁纸后背景没有变化**　退出并重新运行补丁，以重新读取壁纸。
