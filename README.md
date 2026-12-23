# CSS XY Speed (`v0.2.5`)

用于 **Counter-Strike: Source x64** 的客户端水平速度显示工具，面向日常游玩、身法练习与录屏剪辑场景，并在高延迟服务器下提供本地与观战两种路径的稳定速度显示。

自己游玩时读取本地角色物理速度；观战时切到第一人称或第三人称跟随一名玩家，HUD 根据客户端收到的连续位置与服务器模拟时间估算其水平速度。自由视角、无目标或快照超过 0.5 秒未更新时自动隐藏。

## v0.2.5 修复内容

- **修复开启 RTSS 等第三方叠加层时，在 `-vulkan`（DXVK）模式下注入导致游戏闪退的问题**：在 Vulkan/DXVK 路径下改为优先扫描内存中 `dxvk_d3d9.dll` 的 C++ RTTI 虚表（`N4dxvk12D3D9DeviceExE`）直接获取 `Reset` / `EndScene` / `ResetEx` 地址，彻底不再于运行中的游戏进程内额外创建临时 Vulkan 设备与交换链，避免与 `RTSSHooks64` + `SteamOverlayVulkanLayer64` 在 `vkGetSwapchainImagesKHR` 上冲突闪退（仅在无 RTTI 环境下安全回退旧探针），同时加快注入就绪速度。

## v0.2.4 适配更新

- **适配 CS:S x64 build `11345315`**：经二进制接口、虚表槽位与 `CCSPlayer` 网络变量实测核验后，将支持版本白名单更新为 `11345315`（同时保留对旧版 `11003710` 的兼容），并在遇到未来未知构建号时于 `xy-speed.log` 中直接输出实际检测到的版本号以便排查。

## v0.2.3 修复内容

- **修复开启后画面变暗、需切换分辨率才恢复的问题**：方法探测优先使用 `D3DDEVTYPE_NULLREF`（无硬件交换链创建，避免干扰运行中游戏的显示与伽马状态），在 ImGui DX9 后端显式隔离并完整保存/恢复 sRGB 写入与纹理采样、ColorWrite、MSAA、视口/裁剪与顶点声明/FVF 状态，并过滤非后备缓冲区的离屏 `EndScene` 调用。
- **修复开启后游戏内无法按下 `X` 键的问题**：为窗口过程子类化增加互斥锁与叠加层链防递归保护，修复 `closePending` 竞态可能误重开快速拖动模式的问题，确保正常游玩及退出交互模式后所有键盘、鼠标、`WM_INPUT` 与 `X` 键（`0x58` / 扫描码 `0x2D`）消息完整转发至游戏窗口。

## v0.2.2 新增特性

- **黑红战术遥测风 UI 视觉升级**：重制设置面板（`Insert`）与 `F8` 快速拖动框——深曜石黑与碳黑分层表面、顶边绯红激光饰条与微光渐变、顶部实时速度遥测状态卡片（带发光状态点与模式徽章）、右上角黑红分段式 `中文 / EN` 胶囊切换、带特征色条的外观预设按钮、分区红竖标与固定底部操作栏，以及带四角战术刻度的黑红 `F8` 拖动定位框。

## v0.2.1 升级特性

- **中英双语界面与实时切换（默认中文）**：设置面板（`Insert`）与 `F8` 拖动提示全面支持中文与英文，默认使用中文，点击设置窗口右上角 **`中文` / `EN`** 按钮即时切换并自动保存至 `xy-speed.ini`（`Language=zh` / `en`）。界面字体在运行时自动合并 Windows 系统自带中文字体（微软雅黑等），不随包分发外部字体文件，也不影响主速度数字字体的轻量化渲染。

## v0.2.0 升级特性

- **游戏内可视化设置面板（`Insert`）**：支持在游戏内实时调节颜色、样式、实时程度与布局，变更经 350 ms 防抖后（或关闭设置面板／卸载时）自动写入 `xy-speed.ini`。打开面板期间可直接用左键拖动速度文字。
- **便捷调色与 5 套预设**：提供 `Classic Legacy`、`Accel / Decel`、`Speed Tiers`、`Minimal Recording`、`High-Contrast Broadcast` 一键预设，支持 `Solid`（纯色）、`Delta`（按加减速阈值着色）与 `Threshold`（4 档速度阈值，支持离散或平滑 RGB 渐变）三种模式。
- **视觉细节增强**：支持整体透明度、阴影（偏移／透明度／颜色）、8 向字体描边（粗细／透明度／颜色）以及圆角背景胶囊条（颜色／透明度／边距／圆角）。
- **本地与观战实时程度调节**：支持独立调节本地显示平滑（`LocalSmoothingMs`）、观战采样窗口（`SpectatorWindowMs`，默认 `120 ms`，`0` 为逐包即时）与观战后置平滑（`SpectatorSmoothingMs`），数值越小越跟手、越大越稳抗抖，内置 `原版原始 / 跟手 / 顺滑 / 录屏电影感` 一键手感预设。
- **实用信息与预览**：支持峰值速度副标签（`ShowPeak` / `PeakHoldSeconds`）、紧凑加减速三角指示（`TrendIndicator`）、可选隐藏 `" u/s"` 单位（`ShowUnit`）、左／中／右水平对齐（`Alignment`）及快捷定位按钮，并在设置面板内提供不影响真实速度与峰值历史的瞬时速度预览（`Enable Preview Speed` / `Auto-Sweep Speed`）。
- **向后兼容**：仅包含 `X`、`Y`、`FontSize`、`Decimals` 四项的旧版 `xy-speed.ini` 可无报错直接加载，未配置的新增项严格沿用 0.1.10 原版默认手感与外观；`F8` 快速拖动仅写回 `X`/`Y`，不会覆盖手改设置。

## 下载与使用

从仓库 **Releases** 下载完整 ZIP 并解压（或使用打包脚本生成的 `artifacts/CSSXYSpeed-v0.2.5/`）。先启动 64 位 CS:S 并进入地图，再运行 `启动速度显示.cmd` 或 `Start-XYSpeed.cmd`。

升级时请先切回游戏按 `F11` 卸载旧版，或退出游戏后再替换文件。保留原有 `xy-speed.ini` 即可继承旧配置。

### 快捷键（游戏在前台时有效）

| 按键 | 功能 |
| --- | --- |
| `Insert` | 打开／关闭游戏内可视化设置界面（可直接在画面上左键拖动速度文字） |
| `F8` | 进入／结束快速拖动调整位置；松开左键自动仅保存 `X`/`Y` |
| `Esc` | 关闭设置界面或位置调整并返回游戏 |
| `Shift+F8` | 显示／隐藏速度 HUD |
| `F9` | 重新读取 `xy-speed.ini`（设置界面打开时同时放弃未保存草稿并立即刷新） |
| `F11` | 卸载 DLL |

位置调整与设置界面会唤出游戏菜单释放鼠标；服务器仍继续运行，请先在安全位置站稳。切出游戏失焦时会自动结束编辑状态、恢复窗口消息并保留菜单。

## `xy-speed.ini` 配置说明（`[HUD]`）

> 💡 日常推荐直接在游戏内按 **`Insert`** 使用可视化面板实时调节并自动保存；以下表格供手动编辑 `xy-speed.ini` 时查阅（修改后按 **`F9`** 立即生效）。完整默认模板见 [`packaging/xy-speed.ini`](packaging/xy-speed.ini)。

### 基础布局与语言

| 配置项 | 默认值 | 说明 |
| --- | --- | --- |
| `Language` | `zh` | 界面语言：`zh` 中文（默认） / `en` 英文 |
| `X` / `Y` | `0.50` / `0.72` | 速度文字在屏幕上的相对位置（`0.0` ~ `1.0`） |
| `FontSize` | `32` | 速度文字字号（`12` ~ `96` px） |
| `Decimals` | `2` | 显示的小数位数（`0` / `1` / `2`） |
| `Alignment` | `0` | 水平对齐方式：`0` 居中、`1` 左对齐、`2` 右对齐 |
| `ShowUnit` | `1` | 是否在速度后显示 `u/s` 单位：`1` 显示、`0` 隐藏 |

### 配色与速度变色

| 配置项 | 默认值 | 说明 |
| --- | --- | --- |
| `ColorMode` | `1` | 着色模式：`0` 纯色、`1` 按加减速变色、`2` 按速度阈值分档变色 |
| `TextAlpha` | `1.0` | 主文字整体不透明度（`0.05` ~ `1.0`） |
| `BaseColor` | `FFFFFF` | 基础色 / 平速稳态色 / 低于 1 档时的颜色（6 位十六进制 `RRGGBB`） |
| `AccelColor` / `DecelColor` | `FFFFFF` / `FF5050` | 加减速模式下的加速颜色 / 减速颜色 |
| `AccelThreshold` / `DecelThreshold` | `1.0` / `1.0` | 加减速触发阈值（`0` ~ `500 u/s`），单 tick 速度变化达到阈值才变色 |
| `Tier1Speed` / `Tier2Speed` / `Tier3Speed` | `250` / `450` / `800` | 速度分档模式下的 1 / 2 / 3 档速度起点（`u/s`） |
| `Tier1Color` / `Tier2Color` / `Tier3Color` | `5CE1E6` / `7CFF6B` / `FFB84D` | 对应 1 / 2 / 3 档的颜色（青 / 绿 / 橙） |
| `ThresholdBlend` | `0` | 分档过渡方式：`0` 达到档位直接跳色、`1` 档位间平滑渐变 |

### 阴影、描边与背景条

| 配置项 | 默认值 | 说明 |
| --- | --- | --- |
| `ShadowEnabled` | `1` | 是否开启文字投影阴影（`1` 开启、`0` 关闭） |
| `ShadowOffset` / `ShadowAlpha` / `ShadowColor` | `2.0` / `0.902` / `000000` | 阴影偏移像素（`0.5` ~ `6.0`）、不透明度与颜色 |
| `OutlineEnabled` | `0` | 是否开启 8 方向文字描边（`1` 开启、`0` 关闭） |
| `OutlineThickness` / `OutlineAlpha` / `OutlineColor` | `1.0` / `0.90` / `000000` | 描边粗细（`1.0` ~ `3.0` px）、不透明度与颜色 |
| `BgEnabled` | `0` | 是否开启文字后方的半透明圆角背景条（`1` 开启、`0` 关闭） |
| `BgColor` / `BgAlpha` | `0C121C` / `0.55` | 背景条颜色与不透明度（`0.0` ~ `1.0`） |
| `BgPaddingX` / `BgPaddingY` / `BgRounding` | `12` / `6` / `6` | 背景条水平内边距、垂直内边距与圆角半径（px） |

### 实时程度与平滑（本地 & 观战）

> 数值越小越**实时跟手**，数值越大数字跳动越**平稳顺滑**（适合录屏剪辑）。

| 配置项 | 默认值 | 范围 | 说明 |
| --- | --- | --- | --- |
| `LocalSmoothingMs` | `0.0` | `0` ~ `500 ms` | **本地游玩平滑度**：`0` 表示逐 tick 原始即时读数（零延迟，适合练身法/测速）；调大（如 `40` ~ `160 ms`）可柔化数字跳动 |
| `SpectatorWindowMs` | `120.0` | `0` ~ `500 ms` | **观战采样时间窗**：观战估算他人速度时统计位移的时间长度；`0` 为按每个网络包即时刷新，默认 `120 ms` 兼顾准确与抗高延迟抖动，高 ping 服可适当调大（如 `150` ~ `250 ms`） |
| `SpectatorSmoothingMs` | `0.0` | `0` ~ `500 ms` | **观战后置平滑度**：对观战算出的速度再做一层平滑滤波；`0` 关闭，调大可让观战录屏数字过渡更丝滑 |

### 实用扩展

| 配置项 | 默认值 | 说明 |
| --- | --- | --- |
| `ShowPeak` | `0` | 是否在主速度下方显示峰值速度副标签 `PEAK`（`1` 开启、`0` 关闭） |
| `PeakHoldSeconds` | `3.0` | 峰值保持秒数（`0` ~ `30` 秒；设为 `0` 表示常驻直到手动重置或切目标/死亡） |
| `TrendIndicator` | `0` | 是否在速度右侧显示加减速小三角指示（`1` 开启、`0` 关闭） |

支持 Windows x64、CS:S build **11345315**（兼容 **11003710**）、D3D9 与游戏自带的 Vulkan／DXVK 渲染路径。不支持 CS2 或 32 位 CS:S，不保证适配其他客户端修改或第三方渲染包装层，也不承诺 VAC 安全性。

## 构建、测试与打包

需要 Visual Studio 2022 的 C++ 桌面开发工具、Windows SDK、CMake 3.24 或更新版本。

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCSSXY_ALLOW_NATIVE_DEVICE_LOST_SKIP=ON -DCSSXY_DXVK_RUNTIME="E:/SteamLibrary/steamapps/common/Counter-Strike Source/bin/x64/dxvk_d3d9.dll"
cmake --build build --config Release --parallel 2
ctest --test-dir build -C Release --output-on-failure
powershell -NoProfile -ExecutionPolicy Bypass -File tools/Package.ps1
```

打包脚本 `tools/Package.ps1` 会先清理 `package/` 与对应版本的 `artifacts/CSSXYSpeed-v<version>/` 目录（不影响既有旧版本目录），仅复制发布白名单文件（`CSSXYSpeed.dll`、`xy_speed_loader.exe`、`Start-XYSpeed.ps1`、`Start-XYSpeed.cmd`、`启动速度显示.cmd`、`xy-speed.ini`、`使用说明.txt`、`LICENSE.txt`、`licenses/ImGui-LICENSE.txt`、`licenses/MinHook-LICENSE.txt`），同时生成 `artifacts/CSSXYSpeed-v<version>-win64.zip` 与 `artifacts/SHA256SUMS.txt`；严格排除 `.pdb`、`.log`、`.obj`、`build/` 与用户配置。

## 实现与验证范围

水平速度为 `sqrt(vx² + vy²)`，单位为游戏单位／秒，忽略垂直速度。客户端输入回调仅以只读方式读取角色状态；绘制使用当前运行时提供的 D3D9 COM 接口。在 Vulkan 模式下，仅探测游戏已加载的 `dxvk_d3d9.dll`；在普通模式下使用系统 `d3d9.dll`，不替换游戏渲染器或安装额外 Vulkan 包。正常显示时不安装窗口消息子类、不修改移动输入；仅在 `Insert`／`F8` 交互期间临时安装 `WindowProc` 并将输入通过线程安全队列转发给 ImGui，退出、失焦、按 `Esc` 或 `F11` 卸载时立即还原。

自动化测试包含：
- `xy_speed_logic`：覆盖 `hud_config`、`hud_style`（色值解析/格式、3 种配色模式、4 档线性插值、5 套预设）与 `speed_processor`（本地/观战 EMA 平滑、不连续重置、峰值追踪）。
- `xy_speed_observer`：覆盖观战位置累积、可配置 `windowSeconds`（`0.0` / `0.06` / `0.12` / `0.30`）与异常/过期处理。
- `xy_speed_window`：覆盖隐藏窗口下的 `Insert`/`F8`/`Shift+F8`/`F9`/`F11` 热键、线程安全输入队列转发与拦截、失焦/Esc/卸载恢复、旧版 4 键与全字段 INI 兼容及设置 UI 帧构建。
- `xy_speed_render_d3d9` / `xy_speed_render_dxvk` / `xy_speed_render_dxvk_ex`：真实设备像素输出验证（含自定义配色/描边/背景条、设置窗口打开下经历 `Reset`/`ResetEx` 及完整资源释放）；当指定 `-DCSSXY_ALLOW_NATIVE_DEVICE_LOST_SKIP=ON` 且所有适配器原生 HAL 设备创建均因虚拟/不可用显示会话失败时，`xy_speed_render_d3d9` 会明确标记为跳过（exit 77），`xy_speed_render_dxvk` 与 `xy_speed_render_dxvk_ex` 保持强制验证。

## 依赖与许可证

项目代码使用 MIT 许可证。仅包含所需的 Dear ImGui 1.91.9b（MIT）和 MinHook 1.3.4（BSD）源码，原始许可证保留在 `third_party` 目录。字体在运行时读取 Windows 系统文件，不随本项目分发。
