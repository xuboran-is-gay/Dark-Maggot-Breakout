# 暗蛆突围 · DARK MAGGOT BREAKOUT

一条被丢进封锁区的蛆，靠舔包、倒卖和一点点运气，从下水道一路蠕动到蛆王的巢穴。

《暗蛆突围》是一款 **C++17 + SDL2** 编写的单机俯视角实时撤离射击游戏。玩法骨架参考《暗区突围》：带装备进入封锁区，搜刮容器和尸体，在倒计时结束前抵达撤离点；撤离成功才能把战利品带回仓库，死亡则会把装备和本次收获一起留在封锁区。角色、地图、武器、音效和 UI 全部是程序化生成或本地绘制的，没有联网依赖，也没有外部素材包。

![主界面](docs/screens/hub.png)

## 快速开始

环境要求：Linux、C++17 编译器、SDL2 运行库。仓库已经带了 SDL2 头文件，因此不需要安装 `SDL2-devel`。Windows 版已用 MinGW-w64 交叉编译，解压后直接运行 `maggot.exe`。

```bash
# 编译
make -j4

# 启动
./build/maggot
```

如果运行时提示找不到 `libSDL2-2.0.so.0`：

```bash
# Fedora
sudo dnf install sdl2-compat
# 或者安装传统的 SDL2 运行库
sudo dnf install SDL2
```

游戏默认读取可执行文件旁边的 `save.dat`（本仓库中即 `build/save.dat`）。删除该文件，或在“设置 → 危险区域 → 清空存档”中重置进度。`--no-save` 可以跳过读写存档。

当前存档格式为 v8：旧版存档会自动迁移；如果旧存档在早期 v5 迁移中损坏，会自动恢复旧武器、护甲和背包的拥有权，配装终端里的装备可以直接点击切换。v8 新增了自动更新检查的时间戳和“跳过这个版本”的记录。

## 操作

| 操作 | 按键 |
| --- | --- |
| 移动 | `WASD` / 方向键 |
| 瞄准 / 连发 | 鼠标 / 长按左键（可在设置中关闭连发） |
| 近战 | 弹药耗尽自动切蛆牙短刀，左键挥砍；有备弹时按 `R` 切回枪械 |
| 手动切刀 / 收刀 | `V`（有枪有弹时也可以主动切刀） |
| 换弹 | `R` |
| 冲刺 | `Shift`（消耗体力） |
| 搜索容器 / 尸体 | 靠近后按住 `E`（约 0.95 秒，需低速） |
| 撤离 | 站在撤离点内按住 `E`（3 秒） |
| 吃药（绷带） | `1` |
| 吃药（止痛针） | `2` |
| 战术手电 | `F` |
| 战术地图 | `Tab`（暂停世界） |
| 暂停 / 返回 | `Esc` |

`WASD` 和方向键都可以移动；`E` 是按住交互，不是点按。按 `1` 吃绷带、按 `2` 打止痛针，生命值已满时不会消耗。设置中可以调整音量、静音、屏幕震动、全屏，以及“长按连发”开关。

游戏不需要输入文字，启动时会主动关闭 SDL 文本输入，避免中文/日文输入法把 `WASD`、`E`、`R` 当成拼音候选吃掉。如果 WASD 突然无响应但鼠标还能瞄准，先点击一下游戏窗口恢复键盘焦点；游戏会在重新获得焦点时保留/恢复移动键。仍无效时先把系统输入法切到英文模式，再运行 `./build/maggot --keydebug`，正常按键应打印类似 `KEYDOWN sc=26 sym=0x77 name=W` 的事件。冲刺、换弹和打包都会影响移动速度。背包越满，移动越慢；超过容量 88% 会额外减速。

## 核心循环

1. **蛆巢**：查看配装、金币、等级、仓库估值和任务进度。
2. **潜入准备**：选择封锁区，确认武器、头盔、护甲、胸挂、背包、弹药和医疗品。首次进入会先跳到**配装终端**配装；之后在潜入准备点右上角“更换配装”可随时打开。配装终端里武器/头盔/护甲/胸挂/背包五列独立选择，点击已拥有装备立即更换，右侧有随装备实时变化的蛆形预览和属性面板。准备界面也会显示当前配装。打开“跑刀模式”后本次只带蛆牙短刀，不带枪、甲、包、弹药和药品，有效战备按 0 计算，家中装备死亡也不会丢。
3. **封锁区**：搜刮、战斗、听枪声、辨别撤离点方向，在 6–7 分钟内活着出去。
4. **行动结算**：成功撤离 → 战利品进入仓库并结算经验；死亡 → 失去随身装备和本次战利品；放弃 → 保留装备，丢掉战利品。
5. **黑市 / 仓库 / 任务**：卖垃圾、升级装备、领取任务奖励，然后再次下潜。

死亡会把手上的武器、头盔/护甲/胸挂、背包、弹药和医疗品重置为初始套装（锈钉手枪 / 无头盔 / 赤裸软体 / 无胸挂 / 破洞塑料袋 / 9mm ×18 / 绷带 ×1），并失去这三件随身携带的防护装备；已经解锁在家的同款不会重复扣费。仓库、金币和未携带的配装不会被清空。

## 封锁区

| 区域 | 风险 | 规模 | 敌人 | 容器 | 时限 | 入场战备 | 解锁条件 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 臭水沟 | 低 | 46×34 | 4 | 9 | 07:00 | **0** | 初始解锁 |
| 腐烂超市 | 中 | 60×44 | 7 | 13 | 07:00 | **800** | 累计撤离 1 次 |
| 尸油工厂 | 高 / BOSS | 72×56 | 10 | 17 | 06:00 | **2,200** | 累计撤离 3 次 |

地图由 BSP 房间 + 走廊程序化生成，每次进入的布局、容器、敌人和撤离点都会变化。地图中有 2 个随机撤离点，绿色信号烟和屏幕边缘的菱形标记会指示方向。未探索区域在战术地图上保持黑色。

## 战备值

战备值是进入封锁区的最低装备估值，类似“带多少钱的装备才准进这张图”。它由当前携带的武器、头盔、护甲、胸挂、背包、四类备弹和医疗品折算而成：

- 武器、护甲、背包按黑市价格计算；
- 备弹按“当前发数 ÷ 每箱发数 × 每箱价格”折算；
- 绷带按 60 金币/个、止痛针按 420 金币/个计算；
- **不计入**仓库里的物品和金币。

初始套装约 **558** 点；一把唾沫冲锋枪 + 铁皮龟壳 + 军规尸袋约 **5,358** 点；满配约 **6,962** 点。臭水沟无门槛（0），腐烂超市要求 800，尸油工厂要求 2,200。战备不足时“开始潜入”会变灰，并显示还差多少。

![潜入准备](docs/screens/deploy.png)

![跑刀模式](docs/screens/deploy_knife.png)

![封锁区](docs/screens/raid.png)

![近战状态](docs/screens/knife.png)

## 战斗与搜刮

- 四种武器：锈钉手枪、唾沫冲锋枪、骨渣霰弹枪、腐酸步枪。不同伤害、射速、弹匣、扩散和枪声吸引范围。
- 枪里和背包都没有当前弹药时自动切成蛆牙短刀：左键近战挥砍，不消耗弹药；捡到同类弹药会切回枪械，也可以按 `R` 手动装弹。
- 按 `V` 可以随时手动切刀/收刀。手动切刀后不会因为捡到弹药而自动换枪，方便整局跑刀。
- 准备界面的“跑刀模式”会以空手、无甲、无背包、无药品进入，只能使用蛆牙短刀；这种模式只建议进臭水沟，死亡不会损失家中装备。
- 护甲有独立耐久，先吃伤害再按减伤比例保护生命；不同护甲等级差距明显。
- 敌人有视野、听觉、警戒、搜索、追击和近距离攻击。枪声会惊动附近敌人，手电会提高被发现概率，关闭手电则降低视野。所有敌对蛆始终显示，不受手电光锥、视野、雾区或墙体遮挡影响，不会再“凭空消失”；尸体仍会短暂停留后消失。
- 尸油工厂有蛆王：高血量、高护甲，生命低于 40% 会狂暴。
- 人机已经调低：敌人需要“抬枪”反应时间才开第一枪，射速更慢、子弹更散、贴脸也不会枪枪必中，近战伤害也下调；正面刚枪不再瞬间被秒，但警戒、听枪声和围上来的逻辑还在，别站桩。
- HUD 会持续显示“吃药 [1] 绷带×N [2] 止痛针×N”；满血时不会消耗药品。
- 容器分木箱、医疗箱、弹药箱；尸体也会掉落弹药、医疗品和贵重品。
- 战利品有重量，受背包容量限制；贵重品和垃圾都可以回仓库卖给黑市。
- 爆头/暴击、伤害数字、弹道曳光、弹壳、血迹、泥浆拖痕和屏幕震动提供即时反馈。

## 仓库、黑市与任务

- **蛆巢仓库**：顶部“当前配装”会显示武器、护甲、背包和补给；下方按稀有度显示物品，可卖 1 个、整组、所有垃圾或全部。仓库重量单独计算，不影响下潜负重。
- **黑市交易**：武器、护甲、背包、弹药、医疗品。第一次购买会永久解锁该装备并立即装备；之后在配装终端或黑市里可以免费切换，不需要重复购买。死亡只失去当前携带的那一套。
- **任务委托**：5 条长期任务，覆盖撤离、击杀、带出价值、工厂撤离和击杀蛆王；奖励金币、武器、护甲，进度永久累计。
- **等级**：经验来自撤离、击杀、战利品价值和 BOSS；等级只影响展示和长期目标，不直接改数值。

![黑市](docs/screens/shop.png)

![任务](docs/screens/missions.png)

## 操控、设备与自适应界面

游戏会在启动时自动检测设备：**手机 / 平板**默认使用触屏布局，**电脑**默认使用键鼠。可在设置页手动切换（自动 / 键鼠 / 触屏），选择会写入存档。

- **触屏布局**（`settings_touch`、`raid_touch` 截图）：
  - 左下虚拟摇杆移动（推到边缘自动冲刺）；**按住右下摇杆即“瞄准 + 自动开火”**，摇杆推到哪个方向就往哪打，松手停火。
  - 琥珀色大圆是纯“开火”键（轻点打一发，按住连发，不负责瞄准），周围一圈圆形动作键：刀 / 换 / 包 / 绷 / 针 / 光；右下角「II」是暂停。
  - 靠近容器/尸体时屏幕中下方弹出“搜索”键，靠近撤离点时换成“撤离”键，**按住**才开始读条（和按住 `E` 一样）。
  - 摇杆和动作键**只在进入行动后出现**；主界面（基地/部署/仓库/商店等）不显示任何触屏 HUD，触屏点击在菜单里等效于鼠标点击，可正常点按界面按钮。
  - HUD（生命、武器、背包）默认贴着屏幕底部，所有触屏控件都在 HUD 上方的空档里，不会互相遮挡。
  - 触屏输入会先换算到 1280×800 的逻辑坐标，再判断按键；横屏全屏下也不会点偏。
  - 电脑上想预览手机 HUD：`./build/maggot --shot raid --touch`。
- **自适应窗口**：窗口或屏幕尺寸变化时会自动按当前“界面缩放”重新适配（设置页可调 0.4×–3.0×）；竖屏手机、平板、桌面窗口都能正常铺满。
- **新手教程**：首次启动会根据设备显示对应的按键/触屏教程；设置页“重新观看新手教程”可随时重看。
- 配装终端的“跑刀模式”开关会直接决定本次潜入是否只带刀；准备界面和配装界面都保留了该开关。

## 更新检查与自动下载

游戏启动后会自动向 GitHub 官方 Releases API 查询最新版本（`https://api.github.com/repos/xuboran-is-gay/Dark-Maggot-Breakout/releases/latest`），**不需要自建更新服务器，也没有用任何镜像**。查询结果会按版本号与当前版本 `kGameVersion`（`src/updater.h`）比较：

- **已是最新**：设置页“更新”一栏显示“已是最新版本 vX.Y.Z”。
- **有新版本**：启动后弹一次提示“发现新版本 vX.Y.Z，去设置里更新”（同一版本被“跳过”后不再提示）；设置页提供“下载更新”和“跳过这个版本”。下载进度实时显示，完成后在本地用 GitHub 资源自带的 `sha256` 摘要校验完整性，校验通过才允许安装。
- **安装**：桌面端（Linux / Windows）会由一个小脚本等游戏退出后覆盖安装目录并自动重启；Android 端下载 APK 后调起系统安装程序（需要在系统弹窗里确认一次，无法静默安装）。Android 通过 `UpdateHelper.java` 走 `HttpURLConnection` 下载，C++ 侧通过 JNI 调用。
- **冷却与场景**：正常游戏每 6 小时最多自动检查一次（记在存档里）；截图模式（`--shot`）和 `--no-save` 模式不会发起检查，设置页里的“检查更新”按钮仍可手动触发。
- **平台资源**：Linux 取 `linux-x86_64.zip`，Windows 取 `windows-x86_64.zip`，Android 取 `.apk`；Release 里没有当前平台资源时会给出明确提示而不是乱下载。
- **网络依赖**：桌面端调用系统里的 `curl` 和 `unzip`（Windows 用 PowerShell 的 `Expand-Archive`）；Android 端不需要额外工具。GitHub 匿名 API 限额是每小时 60 次/IP，超出后会提示“可能触发了访问频率限制”。
- 更新逻辑在 `src/updater.*`，设置页的“更新”区由 `Game::drawUpdateSection()` 绘制，存档字段与跳过版本的逻辑在 `profile.*` 和 `game.*`。

![触屏设置](docs/screens/settings_touch.png)

![触屏封锁区](docs/screens/raid_touch.png)

真机（Android 模拟器，横屏全屏）效果：

![Android 真机](docs/screens/android_device.png)

## 构建细节

```text
src/
  core.*        基础类型、颜色、向量、随机数、射线检测
  font.*        MGF2 位图字体加载与绘制
  ui.*          Input / UI 绘制 / 后处理（辉光、暗角、颗粒）
  audio.*       程序化音效与循环环境音
  data.*        武器、护甲、背包、物品、地图、任务、敌人数据
  map.*         BSP 地图生成、DDA 视线、A* 寻路、战争迷雾
  profile.*     存档、仓库、装备、任务、经济
  raid.*        单局状态、玩家、敌人 AI、射击、搜刮、撤离
  raid_render.* 封锁区渲染、光照、HUD、战术地图
  updater.*     GitHub Releases 检查、下载、SHA-256 校验、自替换安装
  game.*        SDL 生命周期、场景切换、存档、截图
  game_screens.* 蛆巢 / 准备 / 仓库 / 任务 / 黑市 / 设置 / 结算
  main.cpp      命令行入口
tools/gen_font.py  从 Noto Sans CJK 生成 MGF2 字体图集
third_party/SDL2/   vendored SDL2 头文件
assets/font.bin     生成好的中文字体图集（约 3 MB）
```

- 没有使用外部图片、音频或字体素材包；蛆、枪、地面、箱子、光照、噪点、音效全部由代码绘制/合成，唯一的运行时资源是 `assets/font.bin` 字体图集。
- 中文 UI 使用 `assets/font.bin`：8-bit alpha 图集 + 行程编码，加载时展开为 RGBA 纹理。修改 `src/` 中的中文文案后运行 `make font` 重新生成；需要 Python 3、Pillow 和系统里的 Noto Sans CJK。
- 存档格式是可读文本，原子写入 `save.dat.tmp` 后重命名。
- 无头截图：

```bash
./build/maggot --shot hub out.bmp
./build/maggot --map 2 --seed 42 --shot raid out.bmp
make shots   # 重新生成 docs/screens/*.png
```

## Windows 构建

仓库附带 `Makefile.mingw`。在 Fedora 上交叉编译需要 MinGW-w64 编译器与 SDL2 MinGW 开发包：

```bash
make -f Makefile.mingw
make -f Makefile.mingw bundle
make -f Makefile.mingw package   # 直接产出 builds/Dark-Maggot-Breakout-windows-x86_64.zip
```

默认使用本次构建的 `/home/noi/dsh/mingw64` 与 `/home/noi/dsh/sdl2-mingw`；可以用 `MINGW_BIN=`、`MINGW_SYSROOT=`、`SDL2_MINGW=` 覆盖。`bundle` 会把 `SDL2.dll`、`libwinpthread-1.dll` 和 `assets/font.bin` 复制到 `build-win/`；`package` 会在其基础上把整个发行目录打包到 `builds/Dark-Maggot-Breakout-windows-x86_64.zip`（这个文件名必须和更新器里的平台匹配逻辑一致，改名会导致自动更新找不到资源）。Windows 版运行 `maggot.exe` 时，当前目录应包含同目录的 `assets/font.bin`。

Linux 发行包用 `make package` 生成 `builds/Dark-Maggot-Breakout-linux-x86_64.zip`（内含 strip 过的 `maggot`、`assets/font.bin`、`run.sh`、`LICENSE` 和两份 README）。三个平台的产物统一落在仓库根目录的 `builds/`（该目录被 `.gitignore` 忽略，只做本地分发用）。

## Android 构建

安卓版与桌面版共用同一套 `src/` 代码：`detectDevice()` 用 `#if __ANDROID__` 自动进入触屏模式，其余逻辑完全一致。安卓构建源码放在 `app/`（Android Studio 工程）和 `android/`（镜像副本），这两个目录会被 `.gitignore` 忽略，不会上传仓库。

```text
app/jni/SDL/   完整 SDL2 2.30.8 源码（android 版游戏库依赖它）
app/jni/src/   游戏源码副本 + android_main.cpp（导出 SDL_main）
app/jni/CMakeLists.txt、app/jni/src/CMakeLists.txt
```

- 安卓入口是 `app/jni/src/android_main.cpp`：导出 `extern "C" SDL_main`，由 SDLActivity 通过 JNI 调用；启动时关闭了 `SDL_HINT_TOUCH_MOUSE_EVENTS`，让游戏自己的触屏层接管点击。
- 字体 `assets/font.bin` 会复制到 `app/src/main/assets/` 与 `android/src/main/assets/`。安卓端游戏在 `Game::init()` 里用 `SDL_RWFromFile("font.bin","rb")` 读取（**不带** `assets/` 前缀，Android 的 AssetManager 会自动到 `assets/` 目录找），再经 `Font::loadMem()` 解析——因为字体在 APK 内部没有真实文件路径，不能用 `fileExists()/ifstream`。桌面端仍走 `assets/font.bin` 文件路径。
- 游戏库由 NDK/CMake 编译为 `libmaggot.so`（链接 `SDL2-static`、`android`、`log`）。
- **重要：** SDL 的 Java 壳 `app/src/main/java/org/libsdl/app/SDLActivity.java` 里 `getLibraries()` 默认返回 `{"SDL2","main"}`，会去找 `libmain.so` 而报 `libmain.so not found`。必须把 `"main"` 改成 `"maggot"`（指向 `libmaggot.so`）。本机 `app/` 与 `android/` 镜像均已改好；`app/`、`android/` 不进 git，换机重下时记得补这一处。
- 自动更新在 Android 上用到几个手写的 Java 类（在 `app/src/main/java/com/maggot/breakout/`）：`UpdateHelper.java`（`HttpURLConnection` 查询 / 断点下载 / 校验 / 调起安装）、`UpdateFileProvider.java`（把下载的 APK 暴露给系统安装器，自己实现了 `ContentProvider.openFile`，因为本机 Gradle 缓存里没有 androidx 的 FileProvider）和 `UpdateInitProvider.java`（启动时把 `Context` 交给 `UpdateHelper`）。Manifest 里这两个 provider 的 `android:name` 必须写**全限定名** `com.maggot.breakout.UpdateFileProvider` / `com.maggot.breakout.UpdateInitProvider`，写成 `.UpdateFileProvider` 会按 `namespace = org.libsdl.app` 解析成不存在的类。还需要 `INTERNET` 和 `REQUEST_INSTALL_PACKAGES` 两个权限、`res/xml/file_paths.xml`，以及把 `app/jni/src/CMakeLists.txt` 的源文件列表加上 `updater.cpp`。
- 打包 APK 一键脚本：`./package_android.sh [assembleDebug|assembleRelease]`，产物在 `app/build/outputs/apk/<variant>/`，脚本同时会把 APK 复制到 `builds/maggot-breakout-debug.apk`（与桌面发行包放在一起）。脚本封装了本机已验证可行的两处配置：
  - **JDK17**：Gradle 8.1.1 / AGP 8.1.1 无法在默认的 Java 25 上运行（会报 `Unsupported class file major version 69`），脚本把 `JAVA_HOME` 指向便携 JDK17（`/home/noi/dsh/jdk17/jdk-17.0.13+11`）。
  - **可写 Gradle 缓存**：`~/.gradle` 在本机是只读的，脚本把 `GRADLE_USER_HOME` 指到 `/home/noi/dsh/gradle-home`。
  - `build.gradle` 里 `buildscript` 之外补了 `allprojects { repositories { google(); mavenCentral() } }`，否则 AGP 运行时依赖（如 `aapt2`）会报 “no repositories are defined”。
- 需要 SDK：platform 37 或 36、build-tools 36.0.0、NDK 30.0.16248370、CMake 4.1.2。仓库不生成 APK，由你自己打包。

## 已知范围

这是一个完整的单机小游戏，不是《暗区突围》的 1:1 复刻：没有联机、玩家交易行、武器改装、复杂弹道穿甲和长期赛季。当前版本把“带装备进图 → 搜刮 → 战斗 → 撤离/死亡 → 仓库经济”的闭环做完整，并加入了蛆主题的武器、敌人、地图和任务。

## 许可与致谢

- 代码：本项目。
- SDL2：zlib License，见 `third_party/SDL2/LICENSE.txt`。
- 字体：Noto Sans CJK SC，SIL Open Font License；`assets/font.bin` 是由它生成的位图图集。
