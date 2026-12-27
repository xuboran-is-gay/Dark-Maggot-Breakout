# Dark-Maggot-Breakout
made by deepseek harness  
if you aren't a Chinese,you can Use Chat GPT, Claude,Gemini,Google Translate, or any other method you like to translate the following content into English or the language you use, because my English is not good.  
中国人能飞~ 中国人能飞~ 中国人能飞~  
由于我根本不会用sdl2和cpp17,所以此项目完全由DeepSeek Harness制作。  
感谢梁文锋，他在最近给所有DeepSeek API用户赠送了一些余额（具体数值好像不太一样，反正我是6人民币），这也让这个游戏得以诞生。我使用Linux（Fedora44），所以这里主要提供Linux版；这次也交叉编译了一份Windows版，压缩包在 `builds/` 里。这个游戏的中文名叫作***暗蛆突围***（注意是蛆，而非魔方工作室制作的暗区突围），灵感来自魔方工作室制作的暗区突围。如果有人愿意帮我编译其他操作系统或架构的可执行文件，那我十分感谢。  
如果你在 Windows 上玩，可以直接下载 `builds/Dark-Maggot-Breakout-windows-x86_64.zip`，解压后运行 `maggot.exe`。也可以自行用 MSYS2/MinGW 编译源码。改完代码想重新发布安装包时，Linux 用 `make package`，Windows 用 `make -f Makefile.mingw package`，Android 用 `./package_android.sh assembleDebug`，三个发行包都会统一放到 `builds/`。
至于源代码如何编译？https://cn.bing.com(或者www.bing.com)可以给你许多帮助，不过你都用GitHub了，对你来说应该不是什么难事，实在不行打开chat.deepseek.com然后注册登录提问一气呵成。  
**(release v0.2发布时修改)** 这次我加入了Windows版的.exe文件，有人帮我测试吗？  
**(release v0.2.1发布时修改)** 忘了告诉你们，我用户名里的xuboran是我一个朋友名字的拼音，我还要写啥来着？算了不写了  
**(2026/11/29更新)** 呃，我的DeepSeek API余额不太够了，有人赞助吗？有的话算了我寻思这仓库多少天了0观看应该没人赞助我  
**(2026/12/12更新)** 正在加紧制作.apk文件，并修复一些奇怪的bug，请各位不要催。另外，我将把MIT许可证更改为GNU General Public License v3，以后要注意不能拿去闭源了  
**(2026/12/17更新)** 游戏内置了自动更新：启动时自动查询 GitHub Releases，检查到新版本会在设置页提示，可以一键下载、校验并自动安装重启（Android 会调起系统安装确认）。不需要额外的更新服务器，所有人都走 GitHub 官方。  

## 操作方式

**电脑（键鼠）**：`WASD` 移动，鼠标瞄准，左键开火（按住连发），`R` 换弹，`V` 切刀，`1` / `2` 用绷带 / 止痛针，`E` 搜索 / 撤离（按住），`TAB` 战术地图，`F` 手电，`Shift` 冲刺，`ESC` 暂停。

**手机（触屏）**：左下摇杆移动；**按住右下摇杆 = 瞄准并自动开火**（松开即停）；琥珀色大圆「开火」只负责开火，轻点打一发、按住连发；周围一圈是「刀 / 换 / 包 / 绷 / 针 / 光」，右下角「II」是暂停。靠近容器或撤离点时中间会弹出「搜索 / 撤离」，**按住**才读条；HUD 默认贴着屏幕底部，控件都在 HUD 上方。

想在电脑上预览手机 HUD 可以加 `--touch`：`./build/maggot --shot raid --touch`。
