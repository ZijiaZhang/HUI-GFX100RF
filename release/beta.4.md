# HUI for GFX100RF · v0.1.0-beta.4

**修复快门速度切换 AUTO 时退回取景的问题。** 已在 GFX100RF 1.14 真机上确认，从固定快门速度切到 AUTO，或从 AUTO 切回固定速度，都能留在调节页继续操作。

从 Q 控制屏点快门数值，或从曝光菜单进入快门速度页。左右滑动刻度选择速度，点左上角箭头返回原页面。

## 安装与更新

本版仅适用于已安装原厂 **1.14** 的 GFX100RF。请先备份照片和机身设置，使用单独的 FAT32 测试卡。

1. 下载附件 `HUI-GFX100RF-v0.1.0-beta.4-Windows-WSL-x64.zip` 和 `SHA256SUMS.txt`，核对摘要后解压到新目录。
2. 按[使用说明](https://github.com/ZijiaZhang/HUI-GFX100RF/blob/v0.1.0-beta.4/Usage.md)在 Windows x64 和 WSL Ubuntu 24.04 上生成启动文件。请自行准备原厂 `GXUP0008.DAT`。从 beta.2 或 beta.3 更新时，可复用原有工具和 DAT。
3. 备份并成对替换卡根目录的 `ffboot.bin` 和 `marble_init.bin`，无需升级机身。若卡上两份文件的摘要均与[本版清单](https://github.com/ZijiaZhang/HUI-GFX100RF/blob/v0.1.0-beta.4/native/card/live/profile.json)一致，可直接使用。

## 其他验证

XP5 模拟器分别在固定光圈和自动光圈下验证了 AUTO 与 1/60 秒之间的切换，固定 ISO 保持不变。主机测试覆盖了从控制屏和曝光菜单进入、切换期间返回、实体拨盘接管及超时取消。

本版为预发布版。各拍摄模式的写卡和重启保存尚未逐项验证。详见[权利与来源](https://github.com/ZijiaZhang/HUI-GFX100RF/blob/v0.1.0-beta.4/NOTICE.md)。
