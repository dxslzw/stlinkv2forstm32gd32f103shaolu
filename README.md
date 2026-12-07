# 长春笨鸟 ST-Link 一键烧录工具

面向 **STM32F103 及 F1 兼容国产主控**（GD32F103 / AT32F403A / MM32F103 / APM32F103）
主板的 Windows 一键烧录工具，用 **ST-Link V2** 下载器，
通过 OpenOCD 命令行完成「检测连接 → 擦除 → 写入 → 校验 → 复位运行」。
界面为深色科技风，单文件主程序，Qt Widgets 手写 UI，无 .ui 文件、无第三方依赖。

- 版本代号：**一键烧录软件 开源版**
- 主程序名：`STLinkFlasher.exe`
- 品牌站点：www.xbbcar.com
- 仅支持 ST-Link（V2 / V2-1）；主控芯片在界面上选择，内置 STM32F103、GD32F103、AT32F403A、MM32F103、APM32F103 五项，均走 `stm32f1x` 目标配置

## 一、功能

| 功能 | 说明 |
| --- | --- |
| 检测连接 | 通过 OpenOCD 读芯片 ID / Flash 容量，确认下载器与主板通信正常 |
| 开始烧录 | 解锁 → 擦除 → 写入 → 校验 → 复位运行，全程日志与进度条 |
| 固件选择 | 自动列出 `firmware\` 下的 `.bin` / `.hex`，也可浏览任意本地文件 |
| 主控芯片选择 | 下拉选择 STM32F103 / GD32F103 / AT32F403A / MM32F103 / APM32F103，按型号加载对应 OpenOCD 目标配置，日志会回显当前型号 |
| 读保护解锁 | 烧录前执行 `stm32f1x unlock 0`，芯片被 RDP 保护时自动解锁（会整片擦除，不可恢复） |
| 联网提示图 | 顶部 16:1 横幅，取 `http://www.xbbcar.com/ruanjian.gif`，失败自动降级为文字 |
| 底部滚动字幕 | 读取 `firmware\tip\` 下各文件的标题，用竖线连接后自右向左循环滚动 |
| 程序图标 | `app.ico`，同时作为 exe 图标与窗口/任务栏图标（`resources.qrc` 内嵌） |

## 二、目录结构

```
一键烧录软件开源\
├─ 程序_64位\              ← 可直接运行的 64 位成品（Qt6 + OpenOCD + 固件，双击即用）
├─ 程序_32位\              ← 可直接运行的 32 位成品（Qt5.15.2，兼容老系统）
├─ src\
│   ├─ main.cpp            # 全部界面与业务逻辑（单文件，544 行）
│   ├─ STLinkFlasher.pro   # qmake 工程文件
│   ├─ resources.qrc       # 内嵌图标资源
│   └─ app.ico             # 程序图标（鸟开卡丁车）
├─ firmware\               # 源码工程用的固件目录（.bin/.hex 需自行放入）
│   └─ README.txt
├─ README.md
├─ LICENSE                 # GPL-3.0 协议全文（分发时必须随包保留）
├─ 版本说明.txt
├─ 许可证说明.txt
└─ .gitignore
```

**成品与源码的关系**：`程序_64位\` / `程序_32位\` 里各有独立的
`firmware\`（内置 6 个固件）与 `test\`（OpenOCD 及配置），
运行时只读自己目录下的这些文件，**不依赖根目录的 `firmware\`**。
根目录的 `firmware\` 仅供源码工程使用，开源仓库里不存放固件二进制。

两个成品目录都是由 `src\` 编译后部署而来的完整包，结构为：

```
程序_64位\
├─ STLinkFlasher.exe        主程序（513,024 字节）
├─ Qt6*.dll / lib*.dll      运行库（必须与 exe 同目录）
├─ platforms\ 等插件目录     qwindows.dll 缺失会无法启动
├─ test\                    OpenOCD（openocd.exe + interface/target 配置）
├─ firmware\                内置固件；firmware\tip\ 为滚动字幕文案
├─ 使用说明.txt、主板接口定义图.png
```

程序运行时用 `QCoreApplication::applicationDirPath()` 定位 `firmware\`、
`firmware\tip\`、`test\openocd.exe`，**所有路径都相对 exe 所在目录**，
整个文件夹可以整体拷贝分发，不需要安装、不写注册表。

## 三、开发依赖环境与工具

### 3.1 环境总览（本机实测版本，照抄可用）

| 组件 | 本机实测版本 | 本机安装路径 | 作用 | 必需性 |
| --- | --- | --- | --- | --- |
| 操作系统 | Windows 10/11 x64 | — | 编译与运行宿主 | 必需 |
| Qt 6 | **6.11.2**（mingw_64） | `C:\Qt\6.11.2\mingw_64` | 主框架，64 位版构建 | 二选一 |
| Qt 5 | **5.15.2**（mingw81_32） | `C:\Qt5\5.15.2\mingw81_32` | 32 位版构建（Qt6 官方无 32 位 Windows 版） | 二选一 |
| 编译器（64 位） | **MinGW 13.1.0**（x86_64-posix-seh-rev1） | `C:\Qt\Tools\mingw1310_64` | 编译 64 位程序 | 随 Qt6 |
| 编译器（32 位） | **MinGW 8.1.0**（i686-posix-dwarf-rev0） | `C:\Qt5\Tools\mingw810_32` | 编译 32 位程序 | 随 Qt5 |
| qmake | **3.1** | 随 Qt 的 `bin\qmake.exe` | 由 .pro 生成 Makefile | 必需 |
| make | **mingw32-make** | 随 MinGW 的 `bin\` | 执行构建 | 必需 |
| windeployqt | **6.11.2** | 随 Qt 的 `bin\` | 收集运行库、生成可分发包 | 发布时必需 |
| OpenOCD | **0.12.0+dev-02228-ge5888bda3-dirty**（2025-10-09，GPLv2） | `test\openocd.exe` | 实际烧录引擎 | **运行期**必需，编译期不需要 |
| Git | 2.56.1.windows.1 | `C:\Program Files\Git` | 版本管理、推 GitHub | 可选 |

程序本身只链接 Qt 的 **Core / Gui / Widgets / Network** 四个模块
（`STLinkFlasher.pro` 里 `QT += core widgets network`）；`Qt6Svg.dll` 是图像插件
（`imageformats\qsvg.dll`）的依赖，由 windeployqt 自动带上，不需要在 .pro 里声明。

### 3.2 从零安装（Qt 官方在线安装器）

1. 打开 <https://www.qt.io/download-open-source>，下载 **Qt Online Installer**，
   注册并登录一个免费 Qt 账号（开源版免费，无需商业授权）。
2. 安装器里勾选组件（**只勾这些，别全选**）：

   | 安装器里的位置 | 勾选项 |
   | --- | --- |
   | Qt → Qt 6.11.2 | **MinGW 13.1.0 64-bit**（会连带勾上同版本 MinGW 工具链） |
   | Qt → Qt 5.15.2（在 Archive / 旧版本页签里） | **MinGW 8.1.0 32-bit**（只在需要 32 位版时勾） |
   | Developer and Designer Tools | MinGW 13.1.0 64-bit、MinGW 8.1.0 32-bit（若上一步没自动带上） |

3. 安装路径**用纯英文**（本机即 `C:\Qt` 与 `C:\Qt5`）。装到中文路径会导致
   qmake 生成 Makefile 时路径丢字符，直接构建失败（见 3.7）。
4. 不需要勾的：MSVC 相关、Android、iOS、WebAssembly、Qt Sources、Qt Creator（除非你想用 IDE）。

> 只用 Qt 6 也能做全部开发，只是产不出 32 位版；要出 32 位版就必须再装一套
> Qt 5.15.2 + MinGW 8.1.0 32 位，且两者不能混用。

### 3.3 环境自检（装完先跑这 4 条）

```powershell
# 1) Qt6 版本，期望：Using Qt version 6.11.2 in C:/Qt/6.11.2/mingw_64/lib
C:\Qt\6.11.2\mingw_64\bin\qmake.exe -v

# 2) 编译器版本，期望：g++.exe (x86_64-posix-seh-rev1, ...) 13.1.0
C:\Qt\Tools\mingw1310_64\bin\g++.exe --version

# 3) make 是否可用（能打印版本即正常）
C:\Qt\Tools\mingw1310_64\bin\mingw32-make.exe -v

# 4) 烧录引擎版本，期望：Open On-Chip Debugger 0.12.0+dev-02228-ge5888bda3-dirty
.\程序_64位\test\openocd.exe --version
```

32 位环境把路径换成 `C:\Qt5\5.15.2\mingw81_32\bin\qmake.exe`、
`C:\Qt5\Tools\mingw810_32\bin\g++.exe`，期望版本分别是 5.15.2 与 8.1.0。

### 3.4 编译（64 位，实测通过）

源码在本目录的中文路径下，**先把 `src` 复制到纯英文路径**再构建（原因见 3.7）：

```powershell
# 1) 准备英文构建目录
New-Item -ItemType Directory C:\build\src -Force | Out-Null
Copy-Item ".\src\*" C:\build\src -Force
New-Item -ItemType Directory C:\build\out -Force | Out-Null

# 2) 让 qmake / g++ / make 进入 PATH
$env:PATH = "C:\Qt\6.11.2\mingw_64\bin;C:\Qt\Tools\mingw1310_64\bin;" + $env:PATH

# 3) 构建（shadow build，产物不进源码目录）
cd C:\build\out
qmake C:\build\src\STLinkFlasher.pro
mingw32-make -j8
# 产物：C:\build\out\release\STLinkFlasher.exe
```

老式 cmd 写法等价：

```bat
set PATH=C:\Qt\6.11.2\mingw_64\bin;C:\Qt\Tools\mingw1310_64\bin;%PATH%
cd /d C:\build\out
qmake C:\build\src\STLinkFlasher.pro
mingw32-make -j8
```

**实测记录**：上述步骤在 Qt 6.11.2 + MinGW 13.1.0（64 位）下编译通过，
产出 `STLinkFlasher.exe` **513,024 字节**（含主控芯片选择的版本；
未加芯片选择时的原始版本为 504,832 字节）。

### 3.5 编译（32 位）

同一份源码，换工具链即可（**必须全套 32 位**）：

```powershell
$env:PATH = "C:\Qt5\5.15.2\mingw81_32\bin;C:\Qt5\Tools\mingw810_32\bin;" + $env:PATH
cd C:\build\out32
qmake C:\build\src\STLinkFlasher.pro
mingw32-make -j8
# 产物：C:\build\out32\release\STLinkFlasher.exe（514,560 字节）
```

### 3.6 部署运行库（把 exe 变成可分发的绿色包）

```powershell
# 在英文路径下执行，否则老版本 windeployqt 会报无法找到 platform plugin
cd C:\build\deploy
Copy-Item C:\build\out\release\STLinkFlasher.exe .
C:\Qt\6.11.2\mingw_64\bin\windeployqt.exe --release STLinkFlasher.exe
```

windeployqt 会补齐 `Qt6Core/Gui/Widgets/Network/Svg.dll`、`platforms\qwindows.dll`、
`imageformats\`、`styles\`、`iconengines\`、`translations\` 等。
之后还要手工补两样（**windeployqt 不管这些**）：

- `test\`：整个 OpenOCD 目录（openocd.exe + interface\ + target\ + tcl\ + 同目录 DLL）
- `firmware\`：内置固件与 `firmware\tip\` 字幕文案

补齐后整个目录即为可分发的成品，与 `程序_64位\` 的结构一致。

### 3.7 常见环境错误对照

| 现象 | 原因 | 处理 |
| --- | --- | --- |
| `'qmake' 不是内部或外部命令` | 没把 Qt 的 bin 加进 PATH | 按 3.4 第 2 步设置 PATH，或用绝对路径调用 |
| `Cannot find file: ..\..\Users\...\???\...pro` | 源码在中文路径，qmake 回写 Makefile 时路径编码丢失 | 把 `src` 复制到纯英文路径构建（3.4 第 1 步） |
| `Unable to find the platform plugin` | windeployqt 在中文路径下运行 | 拷到英文路径再部署（3.6） |
| 双击报缺少 `Qt6Core.dll`（或 Qt5Core.dll） | 只拷了 exe，没带运行库 | 执行 windeployqt，并整目录分发 |
| 启动即退出、提示缺少平台插件 `windows` | `platforms\qwindows.dll` 缺失 | 确认 `platforms\` 目录随 exe 一起分发 |
| 点烧录弹「未找到OpenOCD程序！」 | `test\` 目录缺失或位置不对 | 按 3.8 的目录约定放到 exe 同级 test 目录 |
| 编译报大量链接错误 / 运行即崩 | 32 位 Qt 混了 64 位编译器，或 MinGW 版本与 Qt 不匹配 | 严格成套使用：Qt6↔MinGW13.1 64 位、Qt5.15.2↔MinGW8.1 32 位 |
| `mingw32-make: *** No targets specified` | 没先跑 qmake，或不在构建目录 | 先进构建目录再 `qmake <pro>`，然后 make |

### 3.8 OpenOCD 说明（运行期依赖，不参与编译）

- 版本：`Open On-Chip Debugger 0.12.0+dev-02228-ge5888bda3-dirty (2025-10-09)`，
  许可证 **GPLv2**——随包分发时请保留其许可证与版权声明。
- 本仓库 `程序_64位\test\`、`程序_32位\test\` 已各自带一份可直接使用，
  **只做源码开发时不必单独安装 OpenOCD**。
- 自行替换/升级时，保持目录结构不变即可：
  `test\openocd.exe`、`test\interface\stlink.cfg`、`test\target\stm32f1x.cfg`
  （旧版布局为 `test\tcl\interface\...`，程序两种都会找）。
- 程序查找顺序：`<exe>\test\openocd.exe` → `<exe>\test\tcl\openocd.exe`
  → `<exe>\..\test\openocd.exe` → `<exe>\STLinkFlasher\test\openocd.exe`。
  OpenOCD 的工作目录固定为其所在目录，以便加载同目录 DLL 与 tcl 脚本。

## 四、运行

```
STLinkFlasher.exe
├─ test\openocd.exe          ← OpenOCD 及其 tcl / DLL
├─ firmware\
│   ├─ 36v经典四档卡丁车.bin  ← 默认载入的固件（文件名可自定义）
│   └─ tip\                  ← 滚动字幕文案（文件名即文案，可为空文件）
└─ Qt 运行时 DLL、platforms\ 等
```

默认固件路径：`firmware\36v经典四档卡丁车.bin`；界面里显示完整路径，
下拉框列出 `firmware\` 下全部 `.bin` / `.hex`。

## 五、烧录流程（源码对应关系）

两个入口都是拼 OpenOCD 参数后交给 `runOpenOCD()` 执行，结果在 `processFinished()` 里判定。

1. `checkConnection()`：「检测连接」按钮
   ```bat
   openocd -f interface/stlink.cfg -f <所选型号的 target 配置> ^
           -c "transport select swd; init; exit"
   ```
   目标配置由界面下拉决定（`getTargetConfig()` → `chipProfiles()` 表），
   现内置五种型号均为 `target/stm32f1x.cfg`。
   退出码为 0 判成功；若日志里同时出现 `Info : STLINK`（或 `ST-LINK`）
   和 `unable to connect to the target`，则提示「已识别到下载器但连不上芯片」。

2. `startFlash()`：「开始烧录」按钮，**按所选型号的档案走**（`ChipProfile.f1Flow`）
   ```bat
   :: .bin
   -c "transport select swd; init; reset halt; stm32f1x unlock 0; ^
       flash erase_sector 0 0 last; program "<固件>" 0x08000000 verify; ^
       reset run; exit"
   :: .hex（program 不带地址，地址由 hex 自身给出）
   -c "transport select swd; init; reset halt; stm32f1x unlock 0; ^
       flash erase_sector 0 0 last; program "<固件>" verify; ^
       reset run; exit"
   ```
   即：解锁（解除读保护，会整片擦除）→ 全片擦除 → 写入并校验 → 复位运行。

3. 关键细节：OpenOCD 的 `-c` 参数按 **Tcl 语法**解析，反斜杠是转义符。
   源码里先 `fw.replace('\\', '/')` 把固件路径的分隔符换成正斜杠再拼命令，
   否则 Windows 路径里的 `\` 会被 Tcl 吃掉，导致找不到文件。

## 六、已知限制

- 只支持 ST-Link，不支持 DAP-Link / J-Link / 串口 ISP。
- 内置的五种主控同属 F1 兼容系列，统一使用 `stm32f1x` 目标配置与 `stm32f1x unlock 0` 解锁命令。
  非 ST 原厂芯片的 FLASH 控制器存在细微差异，若某型号擦除/写入报错，
  请改用厂商官方烧录工具，或按厂商提供的 OpenOCD 支持包替换 `test\target\` 下的配置。
- 如需支持 STM32F0/F3/F4/G4/H7/L4 等其它系列，在 `src\main.cpp` 的 `chipProfiles()`
  表里增行即可（给出型号名、target 配置、解锁命令），无需改动其它逻辑。
- 读保护解锁必然整片擦除，原固件不可恢复。
- 顶部横幅与 OpenOCD 均不联网也能用，但横幅需要联网才能显示图片。

## 七、许可证

本项目采用 **GNU 通用公共许可证第 3 版（GPL-3.0）**，协议全文见本目录的 `LICENSE` 文件
（取自 GNU 官方 `https://www.gnu.org/licenses/gpl-3.0.txt`，未作任何修改）。

```
Copyright (C) 2026 长春笨鸟 (dxslzw)  www.xbbcar.com

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <https://www.gnu.org/licenses/>.
```

这意味着：

- 你可以自由使用、修改、分发本软件，**包括商业用途**（例如随硬件出售）；
- 但**分发修改后的版本必须同样以 GPL-3.0 开源**，不能闭源；
- 分发时必须附带本协议全文与上述版权声明；
- 不提供任何担保，作者不对使用后果负责。

随包分发的 **OpenOCD 采用 GPL-2.0**，属于独立程序，遵循其自身协议；
Qt 运行时遵循 LGPL-3.0 / GPL-3.0 双许可。二者的协议全文与版权归属不属于本项目，
如需完整合规分发，请一并保留其各自的许可文件。

---

制作：长春笨鸟 | www.xbbcar.com

更多教程资料关注长春笨鸟抖音，周边物料采购可闲鱼找长春笨鸟同名店铺。