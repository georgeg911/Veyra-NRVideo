# 个人定制功能清单（相对作者完整版）

> 这份清单是**合并上游时的验收基线**。每条都必须在上游新版本里存活，
> 任何一条缺失或退减，都要先问用户再动。

## 一、内容源与站点

| # | 功能 | 载体 | 说明 |
|---|---|---|---|
| 1 | **B 站页面地址解析** | `BilibiliResolver.h`, `BilibiliHttp.cpp`, `BilibiliExtras.cpp` | 粘贴 B 站视频页 URL 直接播放，不需要手动找 CDN 地址 |
| 2 | **多P / 合集全部分集进播放列表** | `BilibiliExtras.cpp`, `PlaylistWindow.qml` | 一次打开整个合集，标明正在播放的那一条，可连播 |
| 3 | **音频镜像轮换** | `BilibiliResolver.cpp` | CDN 边缘掉线时自动换备用音频地址 |
| 4 | **浏览器扩展对接** | `tools/chrome-extension/`, `PlaybackServer.cpp` | 网页上点按钮拉起播放器，带画质、Cookie、分集列表 |

## 二、字幕

| # | 功能 | 载体 | 说明 |
|---|---|---|---|
| 5 | **双语字幕** | `SubtitleOverlay.cpp`, `BilibiliExtras.cpp` | 中文放大、英文缩小，两行各自居中 |
| 6 | **字幕配色预设** | `SettingsPage.qml`, `SubtitleSettingsDialog.qml` | 五套配色 + 自定义字色/底色，手动改就显示「自定义」 |
| 7 | **字幕大小 7 档** | `SettingsPage.qml`, `SubtitleSettingsDialog.qml` | 作者原版 4 档，定制扩到 7 档（百分比制） |

## 三、弹幕

| # | 功能 | 载体 | 说明 |
|---|---|---|---|
| 8 | **B 站弹幕** | `DanmakuOverlay.cpp`, `DanmakuWindow.h` | 独立分层窗口，不依赖 Qt，可调缩放/透明度/速度/显示区域 |

## 四、画质与补帧

| # | 功能 | 载体 | 说明 |
|---|---|---|---|
| 9 | **自动选择倍率** | `DisplayFgBudget.h`, `FrameGeneration.cpp`, `ProPage.qml`, `NodePage.qml` | 按源帧率和输出上限自动选档；源帧率超上限时关补帧。只对 DLSS / VFG 开放 |
| 10 | **杜比视界 CM4 扩展** | `DoviCm4.h`, `DoviEnhancedCurve.h`, `VideoPresenter.cpp`, `PresentBlit.hlsl` | CB1 的高光扩展、IPT 色度门控、trim 保留权重；`dims` 扩槽到 20 个常量 |
| 11 | **HUD 自动锁定** | `hudLock`（bridge）, `HudProtectControl.qml` | 找出静止有边缘的像素，生成帧直接复用真实帧，减少拖影 |

## 五、播放健壮性

| # | 功能 | 载体 | 说明 |
|---|---|---|---|
| 12 | **损坏文件容错** | `FFmpegDemuxer.cpp`, `MediaFileSource.cpp` | 三档容错：跳过坏包、跳过空洞区、读到末尾回绕查找 |
| 13 | **音频断线自愈** | 音频重连逻辑 | 断网后不永久放弃，重连成功自动 seek 对齐 |
| 14 | **网络源空洞跳段隔离** | `EngineController.cpp` | 空洞跳段只对本地文件生效，不影响网络源；关闭自动跳段只保留丢包跳过 |

## 六、输入色彩

| # | 功能 | 载体 | 说明 |
|---|---|---|---|
| 15 | **HLG 自动识别（无声明时）** | `FileColorOverride.h`, `MediaFileSource.cpp`, `ProDisplayPanel.qml` | 无声明 + BT.2020 + 10bit → 按 HLG 处理。默认关闭。**已提 PR #423** |

## 七、其他

| # | 功能 | 载体 | 说明 |
|---|---|---|---|
| 16 | **屏幕裁剪预览不被误关** | `Main.qml` | 打开新源时不关闭裁剪框 |
| 17 | **崩溃时打印返回地址列表** | 崩溃处理 | 便于定位问题 |
| 18 | **构建修复：report-only `/showIncludes`** | `CMakeLists.txt` | 中文 Windows + CMake 3.31.6 + Ninja 必须这样，否则 `rules.ninja` 不生成 |

---

## 上游重组过的功能（不算丢失）

以下两项在 2.2.2 里换了位置，功能仍在：

| 原位置（2.2.1 定制）| 2.2.2 位置 | 结论 |
|---|---|---|
| `ProPage.qml` 的 `list-hud-lock` | `HudProtectControl.qml` 组件 | ✅ 还在，且新增「剔除所有效果」「准心/HUD 保护」 |
| `ProPage.qml` 的 `list-effect-exclusion` | 同上 | ✅ 还在 |

---

## 合并时真正丢失过的（已修）

| 功能 | 丢失原因 | 状态 |
|---|---|---|
| 自动选择倍率 | 上游 `e3894c21` 删除，只留 `reservedMultiplierFlag` 占位 | ✅ 已从 2.2.1 恢复（`e366068a`）|

---

## 验收方法

合并上游后，逐条检查上表的「载体」列：

```bash
# 后端：确认文件与符号仍在
grep -rl "BilibiliResolver" include/ src/ | wc -l      # 应 ≥ 4
grep -c "fgAutoMultiplier" include/veyra/ui/QmlPlayerBridge.h   # 应 ≥ 2

# 界面：确认 QML 入口仍在
grep -rl "自动选择倍率" qml/Veyra/ | wc -l              # 应 = 2
grep -rl "HUD 自动锁定" qml/Veyra/ | wc -l              # 应 ≥ 1
```

**任何一条数量下降，先停下来问用户，不要自作主张跟随上游删除。**
