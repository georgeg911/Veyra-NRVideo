# 个人定制版 Veyra

本分支是 [Veyra](https://github.com/Likely7/Veyra-NRVideo) 的个人定制版，基于官方
**2.2.2** 发布构建。与作者无隶属关系，也**不是 PR 候选**——其中若干功能是上游刻意
不做的（最典型的是 B 站页面播放）。

存在的意义主要是让这些工作在磁盘损坏后还能重建。这里的东西不打算合并回上游。

> This branch is a personal customization of Veyra, built on top of the official
> **2.2.2** release. Not affiliated with the author and not a pull request candidate:
> several features here are things upstream deliberately does not do (Bilibili page
> playback in particular). It exists mainly so the work survives a disk failure.

---

## 想找什么

| 你想知道 | 看这里 |
|---|---|
| **改了什么、怎么验收** | 本文档（定制功能清单 + 验收命令）|
| **怎么构建出来** | [BUILD-PERSONAL.md](BUILD-PERSONAL.md) |
| **工作规则**（作者写的）| [AGENTS.md](AGENTS.md) |

---

## 当前基线

| 项 | 值 |
|---|---|
| 基线 tag | **`custom-2.2.2`** → `9430cdfb` |
| 当前 HEAD | `6197d8c3` |
| 分支 | `local/2.2.2-merge` |
| 上游基线 | `v2.2.2`（`36fba0e2`）|
| 相对上游提交数 | 84 |
| 部署目录 | `D:\Program\Veyra-2.2.2-NVIDIA-win64-portable` |
| 部署 exe | `9c47d52e7916` |
| 着色器产物 | 102 个 `.dxil` |

**下次合并上游时，用这个 tag 做功能级对照：**

```bash
git diff custom-2.2.2 <新版本> -- 'include/*' 'src/*' 'qml/*'
```

---

> **这份清单是合并上游时的验收基线。**
> 判据：**作者版本里没有、我的分支里有 = 定制功能**。
> 只查 `git author` 会误判——作者合并我的 PR 时用他自己的 agent 名义提交
> （例如 `850c90aa` 的说明写着 `Source: georgeg911/Veyra-NRVideo`）。

## 一、定制功能（作者 v2.2.2 没有）

### 内容源与站点

| # | 功能 | 载体 | 说明 |
|---|---|---|---|
| 1 | **B 站页面地址解析** | `BilibiliResolver.h/.cpp`, `BilibiliHttp.cpp`, `BiliJson.h/.cpp` | 粘贴 B 站视频页 URL 直接播放，自动解析出 CDN 地址。播放器内和浏览器扩展两个入口都支持 |
| 2 | **多P / 合集全部分集进播放列表** | `BilibiliExtras.h/.cpp`, `PlaylistModel.cpp` | 全部分集带站内真实标题加入列表，正在播的那条高亮，可连播 |
| 3 | **音频镜像轮换** | `BilibiliResolver.cpp` | 某个 CDN 边缘挂掉时改用 playurl 返回的下一个镜像，而不是反复重开已失效地址 |

### 弹幕

| # | 功能 | 载体 | 说明 |
|---|---|---|---|
| 4 | **B 站弹幕** | `DanmakuOverlay.h/.cpp`, `DanmakuWindow.h/.cpp` | Qt-free 弹幕引擎 + 分层窗口；可调字号/透明度/速度/显示区域。字号按画面高度定标 |

### 画质

| # | 功能 | 载体 | 说明 |
|---|---|---|---|
| 5 | **杜比视界 CM4 扩展** | `DoviCm4.h`, `DoviCm4Trim.h`, `DoviEnhancedCurve.h`, `VideoPresenter.cpp`, `PresentBlit.hlsl` | CB1 逐像素高光扩展、IPT 色度门控、trim 加权。**`dims` 常量扩槽到 20 个**，让杜比扩展与作者的自适应超宽共存 |
| 6 | **自动选择倍率** | `DisplayFgBudget.h`, `EffectChain.h/.cpp`, `EnhancementSettings.h`, `FrameGeneration.cpp`, `PresetLibrary.cpp`, `ProPage.qml`, `NodePage.qml` | 按源帧率 × 倍率打满输出上限取最小够用档，源帧率超上限时关补帧。**源自我的 PR #136，作者合并进过主线，2.2.2 的 `e3894c21` 又删掉了** |

### 输入色彩

| # | 功能 | 载体 | 说明 |
|---|---|---|---|
| 7 | **HLG 自动识别（无声明时）** | `FileColorOverride.h`, `FramePacket.h`, `ColorMetadata.h`, `MediaFileSource.cpp`, `ProDisplayPanel.qml` | 无声明 + BT.2020 + 10bit → 按 HLG 处理。默认关闭。**已提 PR #423** |

### 字幕与文字

| # | 功能 | 载体 | 说明 |
|---|---|---|---|
| 8 | **字幕配色预设** | `SettingsPage.qml`, `SubtitleSettingsDialog.qml` | 五套配色 + 自定义字色/底色，手动改就显示「自定义」 |
| 9 | **双语字幕排版** | `SubtitleOverlay.cpp`, `BilibiliExtras.cpp` | 中文放大 8%、英文缩到 78%，两行各自居中；靠显式标记区分，不靠「有没有换行」 |
| 10 | **字幕/弹幕字号按画面高度定标** | `SubtitleOverlay.cpp`, `DanmakuOverlay.cpp` | 以「1080 高画面上 24px」定标，按实际画面高度缩放，与窗口大小、桌面分辨率都无关 |

### 播放健壮性

| # | 功能 | 载体 | 说明 |
|---|---|---|---|
| 11 | **损坏文件容错** | `FFmpegDemuxer.cpp`, `MediaFileSource.cpp` | 三档：严格 / 自动重试 / 始终宽松。坏包跳过、空洞跨过、末尾回绕查找 |
| 12 | **音频断线自愈** | 音频重连逻辑 | 上游断网 0.2 秒就关音轨导致重连没机会跑；已改为保持打开，恢复后 5-6 秒自动接上 |
| 13 | **网络源空洞跳段隔离** | `EngineController.cpp` | 空洞跳段只对本地文件生效，不影响网络源；关闭自动跳段只保留丢包跳过 |

### 其他

| # | 功能 | 载体 | 说明 |
|---|---|---|---|
| 14 | **屏幕裁剪预览不被误关** | `Main.qml` | 打开新源时不关闭裁剪框 |
| 15 | **`/play` 请求体上限** | `PlaybackServer.cpp` | 64 KB → 256 KB，支持更大的分集列表，另加条数上限兜底 |

---

## 二、作者的功能（不要误列进定制）

以下功能**作者 v2.2.2 里已有**，合并时必须保留，但不算定制：

| 功能 | 来源 |
|---|---|
| HUD 自动锁定（`hudLock`）| 作者从 PushFPS 移植（`fffc7059`）|
| 帧节奏修复（`pacingRepair`）| 同上 |
| 自适应倍率（`fgAdaptive`）| 同上 |
| 双语字幕（`subtitleSecondLanguage`）| 作者实现 |
| 损坏文件容错（`tolerant`）| 作者实现 |
| 浏览器扩展（`PlaybackServer`）| 作者有基础，我做了增强 |

---

## 三、上游重组过位置的功能（不算丢失）

| 原位置（2.2.1）| 2.2.2 位置 | 结论 |
|---|---|---|
| `ProPage.qml` 的 `list-hud-lock` | `HudProtectControl.qml` 组件 | ✅ 还在，且新增「剔除所有效果」「准心/HUD 保护」 |
| `ProPage.qml` 的 `list-effect-exclusion` | 同上 | ✅ 还在 |

---

## 四、合并时真正丢失过的（已修）

| 功能 | 丢失原因 | 状态 |
|---|---|---|
| 自动选择倍率 | 上游 `e3894c21` 删除（提交标题是 HUD/字幕改动，与倍率无关），只留 `reservedMultiplierFlag` 占位 | ✅ 已恢复 `e366068a` |

---

## 五、验收方法

合并上游后，用**「作者版本没有、本地有」**这条判据逐项核对：

```bash
# 通用检查：作者 tag 里有吗？本地有吗？
check() {
  local sym="$1" name="$2"
  local a=$(git grep -l "$sym" <作者tag> -- include/ src/ qml/ 2>/dev/null | wc -l)
  local c=$(git grep -l "$sym" HEAD -- include/ src/ qml/ 2>/dev/null | wc -l)
  if [ "$a" -eq 0 ] && [ "$c" -eq 0 ]; then echo "⚠ 丢失: $name ($sym)"
  elif [ "$a" -eq 0 ]; then echo "✔ 定制在位: $name"
  fi
}

check BilibiliResolver        "B站解析"
check BilibiliExtras          "多P/合集"
check audioMirror             "音频镜像"
check DanmakuOverlay          "B站弹幕"
check DoviCm4                 "杜比CM4"
check DoviEnhancedCurve       "杜比增强曲线"
check fgAutoMultiplier        "自动选择倍率"
check iptvHlgCompatibility    "HLG自动识别"
check subtitlePreset          "字幕配色"
```

或者更严格——直接看定制分支相对作者 tag 的新增文件：

```bash
git diff --diff-filter=A --name-only <作者tag> HEAD -- 'include/*' 'src/*' 'qml/*' 'apps/*'
```

**2.2.2 时这个列表是 16 个文件（全部是后端），QML 侧没有新增文件、只有修改：**

```
include/veyra/media/BiliJson.h
include/veyra/media/BilibiliExtras.h
include/veyra/media/BilibiliResolver.h
include/veyra/media/DanmakuOverlay.h
include/veyra/media/DanmakuWindow.h
include/veyra/pipeline/DoviCm4.h
include/veyra/pipeline/DoviCm4Trim.h
include/veyra/pipeline/DoviEnhancedCurve.h
include/veyra/source/FileColorOverride.h
src/media/BiliJson.cpp
src/media/BilibiliExtras.cpp
src/media/BilibiliHttp.cpp
src/media/BilibiliHttp.h
src/media/BilibiliResolver.cpp
src/media/DanmakuOverlay.cpp
src/media/DanmakuWindow.cpp
```

外加两个定制测试：

```
tests/unit/DoviCm4TrimTests.cpp
tests/unit/DoviEnhancedCurveTests.cpp
```

**这个列表里的每个文件都必须还在。文件消失 = 定制功能被删。**

任何一项缺失，**先停下来问用户**，不要跟着上游删。

---

## 六、归属判定方法（重要）

**不能只看 `git author`。** 作者合并我的 PR 时，会用他自己的 agent 名义提交：

```
850c90aa  Veyra Goal Agent   ← author 是作者
feat: adopt PR #136 sources with compatible Bilibili and Dolby Vision integration
Source: georgeg911/Veyra-NRVideo db5a4e53...   ← 但源码是我的
```

PR #136 的作者是 `georgeg911`。所以 `850c90aa` 引入的 B 站解析、弹幕、
**自动选择倍率**都是我的功能，尽管 git author 显示是作者。

靠谱的三条判据，任一条成立即为定制：

1. 提交说明里有 `Source: georgeg911/...`
2. 关联 PR 的作者是 `georgeg911`
3. 该符号在作者 tag 里查不到

反过来，作者从第三方移植的功能会带文档说明：

```
fffc7059  Port HUD lock, pacing repair, adaptive frame generation and NVENC tuning
docs/PUSHFPS_PORTS_2026-11-19.md  ← 来源是 PushFPS，作者移植的
```

---

## 不属于上游范围

- **B 站支持**：作者不做页面播放，所以只留在本地。
- **所有个人内容**：部署脚本、这台机器的构建配置、工作笔记都**刻意没有提交**到这个分支。

### 内容源与站点

| # | 功能 | 载体 | 说明 |
|---|---|---|---|
| 1 | **B 站页面地址解析** | `BilibiliResolver.h/.cpp`, `BilibiliHttp.cpp`, `BiliJson.h/.cpp` | 粘贴 B 站视频页 URL 直接播放，自动解析出 CDN 地址 |
| 2 | **多P / 合集全部分集进播放列表** | `BilibiliExtras.h/.cpp`, `PlaylistModel.cpp` | 一次打开整个合集，标明正在播放的分集，可连播 |
| 3 | **音频镜像轮换** | `BilibiliResolver.cpp` | CDN 边缘掉线时自动切换备用音频地址 |

### 弹幕

| # | 功能 | 载体 | 说明 |
|---|---|---|---|
| 4 | **B 站弹幕** | `DanmakuOverlay.h/.cpp`, `DanmakuWindow.h/.cpp` | Qt-free 弹幕引擎 + 分层窗口；可调缩放/透明度/速度/显示区域 |

### 画质

| # | 功能 | 载体 | 说明 |
|---|---|---|---|
| 5 | **杜比视界 CM4 扩展** | `DoviCm4.h`, `DoviCm4Trim.h`, `DoviEnhancedCurve.h`, `VideoPresenter.cpp`, `PresentBlit.hlsl` | CB1 的高光扩展算法、IPT 色度门控、trim 保留权重。**`dims` 常量扩槽到 20 个**，让杜比扩展与作者的自适应超宽共存 |
| 6 | **自动选择倍率** | `DisplayFgBudget.h`, `EffectChain.h/.cpp`, `EnhancementSettings.h`, `FrameGeneration.cpp`, `PresetLibrary.cpp`, `ProPage.qml`, `NodePage.qml` | 按源帧率 × 倍率打满输出上限取最小够用档，源帧率超上限时关补帧。**源自我的 PR #136，作者曾合并进主线，2.2.2 的 `e3894c21` 又删掉了** |

### 输入色彩

| # | 功能 | 载体 | 说明 |
|---|---|---|---|
| 7 | **HLG 自动识别（无声明时）** | `FileColorOverride.h`, `FramePacket.h`, `ColorMetadata.h`, `MediaFileSource.cpp`, `ProDisplayPanel.qml` | 无声明 + BT.2020 + 10bit → 按 HLG 处理。默认关闭。**已提 PR #423** |

### 字幕

| # | 功能 | 载体 | 说明 |
|---|---|---|---|
| 8 | **字幕配色预设** | `SettingsPage.qml`, `SubtitleSettingsDialog.qml` | 五套配色 + 自定义字色/底色，手动改就显示「自定义」 |

---
