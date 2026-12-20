# HUI for GFX100RF · 权利与来源

## 自有代码

Copyright © ZijiaZhang and contributors.

本仓库作者有权许可的原创代码和构建脚本按 [GNU General Public License version 2 only](LICENSE) 提供，SPDX 标识为 `GPL-2.0-only`。本许可仅涵盖作者有权许可的部分。项目按现状提供，在适用法律允许的范围内不作担保。生成包随附本版 HUI 源码和构建脚本。

## 外部材料

| 项目 | 来源与范围 |
| --- | --- |
| HUI Display | 用 [Noto Sans SC](https://github.com/google/fonts/tree/a85815a42757630ce188fdad368c2dfc444d4773/ofl/notosanssc) 生成的位图字形与轮廓。派生字形依 [SIL OFL 1.1](notices/NotoSansSC-OFL.txt) 提供，保留原版权声明。 |
| FujiMod | 使用独立的 [FujiMod 工具源码](https://github.com/Junsudo/fujimod/tree/cfface2d47b948cad05e9f64db0ab5b200c8167a) 和 [上游许可](https://github.com/Junsudo/fujimod/blob/cfface2d47b948cad05e9f64db0ab5b200c8167a/LICENSE)。准备脚本在用户机器上构建命令行工具。生成包不附带该工具、其依赖或上游固件修改。 |
| 富士机身适配 | 仅针对 GFX100RF 1.14。适配源码含版本专用的接口位置、校验值、原始指令比对值和设置表。用户自行取得并在本地处理原厂更新文件。仓库及生成包均不提供原厂固件或最终启动文件。 |

[富士下载协议](https://www.fujifilm-x.com/global/support/download/firmware/cameras/gfx100rf/)第 3 条列有逆向工程等限制。项目许可证不授予富士软件、商标或其他第三方材料的权利。使用或分发适配源码、相关数据与生成包前，请核对适用的许可条件。请勿上传原厂更新包、生成的启动文件或包含它们的日志及归档。

HUI 是独立实验项目，界面交互受 Hasselblad User Interface 启发。FUJIFILM、GFX100RF、Hasselblad 等名称归各自权利人所有。本项目与上述厂商无隶属关系，未获其背书。
