# HUI for GFX100RF

为 FUJIFILM GFX100RF 1.14 设计的拍照取景界面和触控菜单，交互参考 Hasselblad User Interface。短按 Q 进入控制屏，点数值调节曝光，向左滑进入主菜单。界面默认英文，可跟随机身切换为简体中文。

**v0.1.0-beta.2 预发布版**　[下载生成包](https://github.com/ZijiaZhang/HUI-GFX100RF/releases/tag/v0.1.0-beta.2) · [生成与试用说明](Usage.md) · [版本说明](release/beta.2.md) · [权利与来源](NOTICE.md)

生成包提供 HUI 界面资源、源码和本机构建脚本。用户自行准备原厂 DAT，电脑离线生成并校验 SD 文件。项目与富士、哈苏无隶属关系。实验版本尚未完成真机验证，使用前请备份数据。

## 开发环境

Windows x64、Python 3.14 和 WSL Ubuntu 24.04。按[使用说明](Usage.md)准备基础工具。开发者还需要在 WSL 安装 `clang lld llvm-18`。以下命令均在仓库根目录的 PowerShell 中执行。

从 [Google Fonts 固定版本](https://github.com/google/fonts/blob/a85815a42757630ce188fdad368c2dfc444d4773/ofl/notosanssc/NotoSansSC%5Bwght%5D.ttf) 下载 Noto Sans SC，保存为 `.work/fonts/NotoSansSC.ttf`。渲染器校验版本，缺字或系统字体替换会使构建失败。

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe -X utf8 -B native/test_assets.py
wsl.exe -d Ubuntu-24.04 --exec bash native/test_host.sh
```

这两组测试无需固件或相机。[拨盘测量表](native/card/dial_ranges.csv)用于生成控制数据，[快门与 ISO 样本](native/card/iso_pairs.csv)用于测试。主机测试只覆盖模拟输入。

## 构建与复核

将本机的原厂 1.14 更新包放在 `firmware/GXUP0008.DAT`。使用未占用的导出目录。脚本使用 LLVM 18、Windows 版 PySide6 和固定版本的 FujiMod。

```powershell
wsl.exe -d Ubuntu-24.04 --exec bash native/prepare.sh
wsl.exe -d Ubuntu-24.04 --exec python3 -B native/card/build.py --live-preview --export-live .work/beta2/assets
.\.venv\Scripts\python.exe -X utf8 -B native/card/live/test_design.py
wsl.exe -d Ubuntu-24.04 --exec bash native/test_live.sh
```

构建在 `sd/` 下生成本机测试文件。导出前会比对[两份启动文件的摘要](native/card/live/profile.json)。只有与本版一致的构建才能导出。若要重新打包，请在干净、完整的 Git 检出目录中运行以下命令。

```powershell
.\.venv\Scripts\python.exe -B release/package.py .work/beta2/assets .work/beta2/HUI-GFX100RF-v0.1.0-beta.2-Windows-WSL-x64.zip
wsl.exe -d Ubuntu-24.04 --exec python3 -B release/test_package.py .work/beta2/HUI-GFX100RF-v0.1.0-beta.2-Windows-WSL-x64.zip firmware/GXUP0008.DAT
```

打包程序按[已审查的资源摘要](release/assets.json)和版本库中的源码清单取文件。它不会打包本机 DAT、启动文件、开发工具、字体原件或模拟器。请保留 [GPLv2](LICENSE) 及 [OFL 1.1](notices/NotoSansSC-OFL.txt) 声明。
