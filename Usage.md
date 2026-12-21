# HUI · GFX100RF 1.14 使用说明

**v0.1.0-beta.3 预发布版 · Windows x64 + WSL Ubuntu 24.04**

beta.3 已在 GFX100RF 1.14 真机上试用。仅适用于已安装原厂 **1.14** 的机身。测试可能造成数据丢失、相机无法启动或设备损坏。请先备份照片和机身设置，使用单独的空白测试卡，保持电量充足。

**已使用 beta.2**　将新版解压到新目录，保留旧版以便回退。原有 WSL 工具可用时，完成第 1 步后可直接从第 4 步继续。可以复用同一份原厂 DAT。请勿将旧版的 `SD` 目录复制到新版目录。

## 在电脑上生成

1. 从 [beta.3 发布页](https://github.com/ZijiaZhang/HUI-GFX100RF/releases/tag/v0.1.0-beta.3) 下载 `HUI-GFX100RF-v0.1.0-beta.3-Windows-WSL-x64.zip` 和 `SHA256SUMS.txt`。在下载目录打开 PowerShell，运行以下命令。确认两行摘要一致后，将 ZIP 完整解压到电脑本地的新目录。GitHub 自动生成的源码 ZIP 不含预构建的界面资源。

   ```powershell
   (Get-FileHash -Algorithm SHA256 -LiteralPath '.\HUI-GFX100RF-v0.1.0-beta.3-Windows-WSL-x64.zip').Hash.ToLowerInvariant()
   Get-Content -LiteralPath '.\SHA256SUMS.txt'
   ```

2. 用 `wsl.exe -l -v` 确认已安装 `Ubuntu-24.04`。在 Ubuntu 终端准备构建依赖。需要 [rustup](https://rustup.rs/) 管理的 Rust 工具链。

   ```bash
   sudo apt-get update
   sudo apt-get install git build-essential pkg-config libssl-dev python3
   rustup toolchain install nightly-2026-10-10 --profile minimal
   ```

3. 首次使用先双击 **PrepareTool.cmd**。此步需要联网获取固定版本的 [FujiMod](https://github.com/Junsudo/fujimod/tree/cfface2d47b948cad05e9f64db0ab5b200c8167a) 源码和依赖并在 WSL 本地编译。工具放在 WSL 的 `~/hui-gfx100rf-b2`。准备工具无需提供相机文件。
4. 自行准备 [GFX100RF 原厂 1.14](https://www.fujifilm-x.com/global/support/download/firmware/cameras/gfx100rf/) 的 `GXUP0008.DAT`，放到 **MakeCard.cmd** 旁边。仅接受 SHA-256 为 `414a5ddec3c858c24e0193f0a1c0e7720b95dc6f7d47422b60030c06a165db84` 的文件。
5. 双击 **MakeCard.cmd**。这一步可离线运行，DAT 留在电脑上。成功后会显示 `Verified both files` 并在当前目录生成 `SD` 文件夹。已有文件一致时只校验。目录里有其他文件或摘要不符时会停止，请重新解压到空目录。程序不会自动写入存储卡或机身。

## 写卡与启动

使用 beta.3 发布包时，核对两份输出与下表一致。使用开发测试包时，请改用随包的 [profile.json](native/card/live/profile.json) 核对摘要。把 `SD` 目录中的两个文件一起复制到 FAT32 测试卡根目录。更新旧卡前先备份旧文件，再同时替换两份文件。不要混用不同版本，也不要把 DAT 或整个 `SD` 目录复制到卡上。

| 文件 | 字节 | SHA-256（beta.3） |
| --- | ---: | --- |
| `ffboot.bin` | 115953664 | `c85424203cd2a42068f78a1d74dc6efc476d076f92329b9d5abd3dd1ca76e4cd` |
| `marble_init.bin` | 174592 | `eaf9ec1e664353cf23f36ffa5b6da323256a4b6143f0444c40163dac156e8e75` |

1. 安全弹出测试卡。相机关机时将卡插入 **卡槽 1**，切到照片模式。无需进入固件升级界面。
2. 同时按住**后指令拨盘**和 **AEL/AFL** 开机，进入取景后松开。按键组合参考[原有实机记录](https://github.com/openfugaku/openfugaku-tools/pull/623)。
3. 短按 **Q**，看到大号光圈和快门数值即已进入 HUI 控制屏。点右下角 **MENU** 或向左滑进入主菜单。

## 对焦与选择

**beta.3 已知问题**　真机上把快门速度切到 AUTO 时，可能会返回取景。短按 Q 可重新打开控制屏并核对快门设置。

**开发版复测**　进入快门速度调节页，在 AUTO 和 1/60 秒之间来回切换。两次切换后应停留在快门速度页，固定 ISO 档位应保持不变。点左上角返回，应回到进入时的控制屏或曝光菜单。

| 操作 | 结果 |
| --- | --- |
| 点 Q 页顶部的 AF-S 或 AF-C 状态区 | 直接打开对焦区域选择页 |
| 点状态区右侧的对焦区域图标 | 打开快捷页。点上排图标或文字切换区域，点标题或右箭头进入独立选择页 |
| 点快捷页下方的脸眼或主体识别 | 点选后按机身确认值高亮。主体识别共 7 项，左右箭头可查看其余选项。返回后两项状态一起刷新 |
| 在胶片模拟或白平衡列表点选 | 橙色短线表示正在应用，灰底表示当前选择 |
| 在图像尺寸等滚轮中点高亮项 | 确认并返回。控制屏显示机身确认的值 |

如果对焦设置被拒绝或超时，界面会提示未应用。先检查当前拍摄模式与设置是否兼容。遇到写入错误或界面异常时，请停止测试，记录页面、操作步骤和机身提示。

## 退出与回退

待写卡结束，正常关机后取出测试卡，换回日常存储卡正常开机。要恢复旧版 HUI，请在电脑上将备份的两份启动文件一起放回测试卡根目录。取卡或回退不会撤销已保存的机身设置，请按备份恢复。

请在授权范围内使用，详见[权利与来源](NOTICE.md)。请勿转发原厂更新包或生成的启动文件。
