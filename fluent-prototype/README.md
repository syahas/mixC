# Motion Timeline Workbench · Fluent UI 样机

这是原工作台的独立 C++/Qt 6 样机。它复制现有编辑器代码，使用独立的应用设置和布局目录。项目文件兼容原工作台的 .mtw 格式。请用项目副本做对照试验。

样机使用 [EnigmaLauncher/QFluentWidgets](https://github.com/EnigmaLauncher/QFluentWidgets) 社区 C++ 移植版的按钮、主按钮、图标和样式资源。停靠面板、时间线、项目存储和渲染继续使用工作台已有实现。组件上游许可证在 vendor/QFluentWidgets/LICENSE。现有无边框逻辑的许可证在 src/qtframeless-LICENSE.txt。

## Windows 构建

先把 Qt MinGW 与编译器的 bin 目录加到 PATH。从本目录运行下面的命令。只需获取固定提交，无需初始化上游子模块。

```powershell
git clone https://github.com/EnigmaLauncher/QFluentWidgets.git vendor/QFluentWidgets
git -C vendor/QFluentWidgets checkout cd377e6f7f1fd9b32f971251e7400aa3afce9fbc
cmake -S . -B build -G Ninja -DCMAKE_MAKE_PROGRAM=C:/Qt/Tools/Ninja/ninja.exe -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.12.1/mingw_64
cmake --build build
windeployqt --release --no-translations .\build\motion-timeline-fluent.exe
$env:SHOTCUT_PATH = 'D:\pj\Shotcut'
.\build\motion-timeline-fluent.exe
```

SHOTCUT_PATH 指向包含 melt.exe 和 ffmpeg.exe 的 Shotcut 安装目录。源码只编译当前用到的 Fluent 控件，不依赖上游的无边框子模块。
