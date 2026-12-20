# HUI · GFX100RF 1.14 使用说明

**v0.1.0-beta.2 · Windows x64 + WSL Ubuntu 24.04**

本版在 XP5 模拟器检查了启动、取景和中文 Q 控制屏。真机启动、拍摄写卡和重启保存仍待验证。测试可能造成数据丢失、相机无法启动或设备损坏。请先备份照片和机身设置，使用单独的空白测试卡，保持电量充足。

## 在电脑上生成

1. 从 [beta.2 发布页](https://github.com/ZijiaZhang/HUI-GFX100RF/releases/tag/v0.1.0-beta.2) 下载 `HUI-GFX100RF-v0.1.0-beta.2-Windows-WSL-x64.zip` 和 `SHA256SUMS.txt`。在 PowerShell 中用 `Get-FileHash .\HUI-GFX100RF-v0.1.0-beta.2-Windows-WSL-x64.zip` 核对摘要。完整解压到电脑本地的新目录。GitHub 自动生成的源码 ZIP 不含预构建的界面资源。
2. 用 `wsl.exe -l -v` 确认已安装 `Ubuntu-24.04`。在 Ubuntu 终端准备构建依赖。需要 [rustup](https://rustup.rs/) 管理的 Rust 工具链。

   ```bash
   sudo apt-get update
   sudo apt-get install git build-essential pkg-config libssl-dev python3
   rustup toolchain install nightly-2026-10-10 --profile minimal
   ```

3. 首次使用先双击 **PrepareTool.cmd**。此步需要联网获取固定版本的 [FujiMod](https://github.com/Junsudo/fujimod/tree/cfface2d47b948cad05e9f64db0ab5b200c8167a) 源码和依赖并在 WSL 本地编译。工具放在 WSL 的 `~/hui-gfx100rf-b2`。准备工具无需提供相机文件。
4. 自行准备 [GFX100RF 原厂 1.14](https://www.fujifilm-x.com/global/support/download/firmware/cameras/gfx100rf/) 的 `GXUP0008.DAT`，放到 **MakeCard.cmd** 旁边。仅接受 SHA-256 为 `414a5ddec3c858c24e0193f0a1c0e7720b95dc6f7d47422b60030c06a165db84` 的文件。
5. 双击 **MakeCard.cmd**。这一步可离线运行，DAT 留在电脑上。成功后会显示 `Verified both files` 并在当前目录生成 `SD` 文件夹。已有文件一致时只校验。目录里有其他文件或摘要不符时会停止，请重新解压到空目录。程序不会自动写入存储卡或机身。

## 核对与试用

仅在已安装 **1.14** 的 GFX100RF 上测试。核对两份输出与下表一致后，将它们一起复制到单独的 FAT32 测试卡根目录。不要混用旧版文件，卡上无需 DAT。无需进入固件升级界面。

| 文件 | 字节 | SHA-256 |
| --- | ---: | --- |
| `ffboot.bin` | 115953664 | `15dd11abb3be73bcc9624f048a7f0e0795d6c1b8b273d2126d94c6c8cda8bd03` |
| `marble_init.bin` | 174592 | `f3809dc01dc954a04ab79b8390ed2489a9c3fca673b8ec7f1bafb16f9bebc62c` |

1. 关机后将卡插入 **卡槽 1**，切到照片模式。按住后指令拨盘和 AEL/AFL 开机，进入取景后松开。按键组合参考[原有实机记录](https://github.com/openfugaku/openfugaku-tools/pull/623)。
2. 短按 Q 检查大号光圈和快门。点右下角 MENU 进入主菜单。检查中文和英文、自动光圈切换、白平衡、驱动模式与返回、长列表滑动。
3. 检查半按快门时的图标、水平仪两轴和对焦提示。用测试卡试拍，检查存储、重启保存和间隔拍摄。出现写入错误或界面异常时停止测试并记录操作步骤。
4. 待写卡结束，正常关机后取出测试卡，换回日常存储卡正常开机。取卡不会撤销已保存的机身设置，按备份恢复。

请在授权范围内使用，详见[权利与来源](NOTICE.md)。请勿转发原厂更新包或生成的启动文件。
