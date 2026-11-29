# Building the personal customization

**English** · [中文](#中文)

This document describes how this branch (`local/2.2.2-merge`, baseline tag
`custom-2.2.2`) was built. It is written for
reproducibility — if the original machine is gone, this is what you need to rebuild it.

> This is a **personal fork**, not an upstream branch. See
> [CUSTOM-FEATURES.md](CUSTOM-FEATURES.md) for what it changes and the merge-acceptance
> checklist.

---

## 1. Prerequisites

Versions this branch was built and tested against. Other versions will probably work, but
these are known-good.

| Component | Version | Notes |
|---|---|---|
| Windows | 10 / 11 x64 | |
| Visual Studio | 2022 Community | MSVC v143 toolset |
| CMake | 3.25+ | |
| Ninja | bundled with VS | |
| Qt | **6.8.3** msvc2022_64 | QML UI depends on it |
| FFmpeg | **n9.0.1** lgpl-shared | prebuilt shared libraries |
| libdovi | in-tree at `deps/libdovi` | Dolby Vision RPU parsing |

### Vendor SDKs (not in this repository)

These live under `third_party_local/`, which `.gitignore` excludes. The build needs them
only for the features listed; drop the corresponding `-DVEYRA_*_ROOT` flag to build without.

| SDK | Feature it enables |
|---|---|
| DLSS SDK 310.7 | DLSS / Ray Reconstruction |
| nv-codec-headers 13.0 | NVENC export |
| XeSS 3.0.2 | Intel frame generation |
| AMF SDK 1.5.3 | AMD encoder |
| FidelityFX SDK (1.x and 2.3.0) | FSR |
| Optical Flow SDK 5.0.7 | NVIDIA VFG (frame interpolation) |
| `nvngx_dlssnr.dll` | DLSS NR (`VEYRA_ENABLE_EXPERIMENTAL_DLSSNR`) |

---

## 2. Configure

Run from an **ASCII-only path**. Non-ASCII characters in the source or build path break the
MSVC toolchain in ways that are painful to diagnose.

```bat
call "<VS>\VC\Auxiliary\Build\vcvars64.bat"
cmake -S <src> -B <build> -G Ninja ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_PREFIX_PATH="D:\Program Files\Qt\6.8.3\msvc2022_64" ^
  # 本机实际路径；换机器时改成自己的 FFmpeg 共享库根目录
  -DVEYRA_FFMPEG_ROOT=D:\Program\Veyra\deps\ffmpeg\ffmpeg-n9.0.1-11-ge47273f4d9-win64-lgpl-shared-9.0 ^
  -DVEYRA_LIBDOVI_ROOT=<src>/deps/libdovi ^
  -DVEYRA_ENABLE_LIBDOVI=ON ^
  -DVEYRA_BUILD_QML_UI=ON ^
  -DVEYRA_ENABLE_SIGNED_UPDATE=OFF ^
  -DVEYRA_ENABLE_EXPERIMENTAL_DLSSNR=ON ^
  -DVEYRA_ENABLE_D3D12_DEBUG=ON ^
  -DVEYRA_ENABLE_DEINTERLACE=ON ^
  -DVEYRA_DLSS_SDK_ROOT=<src>/third_party_local/nvidia/DLSS-SDK-310.7 ^
  -DVEYRA_NVENC_HEADERS_ROOT=<src>/third_party_local/nvidia/nv-codec-headers-13.0 ^
  -DVEYRA_XESS_ROOT=<src>/third_party_local/intel/xess-3.0.2 ^
  -DVEYRA_AMF_SDK_ROOT=<src>/third_party_local/amd/AMF-SDK-1.5.3 ^
  -DVEYRA_FIDELITYFX_ROOT=<src>/third_party_local/amd/FidelityFX-SDK/sdk ^
  -DVEYRA_FIDELITYFX2_ROOT=<src>/third_party_local/amd/FidelityFX-SDK-2.3.0/Kits/FidelityFX ^
  -DVEYRA_CUDA_DRIVER_INCLUDE_DIR=<src>/third_party_local/nvidia/Optical_Flow_SDK_5.0.7/NvOFFRUC/NvOFFRUCSample/cudart_header ^
  -DVEYRA_DISPLAY_VERSION=2.2.2
```

### Three flags you must not omit

| Flag | What breaks without it |
|---|---|
| `VEYRA_BUILD_QML_UI=ON` | **No `veyra_qml_ui.exe` is produced.** Default is OFF; the build succeeds and you have no player. |
| `VEYRA_ENABLE_EXPERIMENTAL_DLSSNR=ON` | The `veyra_ngx` target is not generated and **linking fails**. |
| `VEYRA_CUDA_DRIVER_INCLUDE_DIR=...` | **VFG is silently disabled.** The build succeeds with no warning, and NVIDIA VFG stays greyed out forever. |

The third one is the dangerous one: no error, no warning. Verify it took effect by checking
that `build.ninja` contains `VEYRA_HAVE_CUDA_DRIVER_HEADERS=1`.

---

## 3. Build

```bat
cmake --build <build> -j 16
```

**Do not pipe the build output.** Piping (`| tee`, `| more`) can deadlock the compiler
driver on Windows and leave you with a half-finished build that looks successful.

Redirect to a file instead, then read it:

```bat
cmake --build <build> -j 16 > build.log 2>&1
```

### After merging an upstream release: zero-missing acceptance

**Hard rule: a successful build and a clean startup do NOT mean the merge is done.
Run the three-level comparison below first. Only a zero-missing result may be
deployed.**

Background (2026-11-29, merging 2.2.2): 21 declarations in `CMakeLists.txt` were
silently overwritten by the merge - 12 shader definitions, 6 `add_dependencies`,
1 `add_test`, the FidelityFX 2.4.0 fallback, and `LauncherInstance.cpp`. The project
**compiled, started, and logged nothing wrong**, because
`veyra_add_compute_shader` creates a target **without `ALL`**: it is only built when
some `add_dependencies` pulls it in. Lose the definition and its dependency together
and you get a closed loop - nothing builds it, nothing complains, and only a user who
opens Smart SR, Subtitle Hold or the adaptive ultrawide path ever sees the failure.

**Level 1 - declarations (mandatory).** Compare `CMakeLists.txt` against the upstream
tag, per category; every category must report 0 missing: `add_executable`,
`add_library`, `add_test`, `target_sources`, `veyra_add_compute_shader`,
`veyra_add_compute_shader_variant`, `veyra_add_pixel_shader`,
`veyra_add_graphics_shader`, `add_dependencies`. Compare **whole line text**: upstream
splits `add_dependencies(veyra_pipeline ...)` across several blocks.

**Level 2 - files (mandatory).** Diff `git ls-tree -r <tag> --name-only` against the
working tree for `.cpp/.h/.hlsl/.hlsli`; the difference must be empty.

**Level 3 - artifacts (mandatory).** After a full build, enumerate every shader output
name the upstream tag declares and assert `build/shaders/<name>.dxil` exists for each.
A MISSING here almost always means a Level 1 `add_dependencies` was dropped: the target
exists but nothing asks for it.

All three green before deploying. Any gap means fix first, build later.

### Rebuilding after a header change

Changing a widely included header (`PlaylistModel.h`, `QmlPlayerBridge_p.h`,
`NetworkSettings.h`, `FramePacket.h`, `VideoPresenter.h`, `EngineController.h`,
`IFrameSource.h`) needs a **full rebuild**, not an incremental one. Incremental builds after
those changes produce a binary with mismatched object layouts, which crashes at startup
(typically `0xC0000005` at a low offset inside the executable).

Recycle the object files and build again:

```powershell
Get-ChildItem <build> -Recurse -Filter *.obj -File | ForEach-Object {
    [Microsoft.VisualBasic.FileIO.FileSystem]::DeleteFile(
        $_.FullName,
        [Microsoft.VisualBasic.FileIO.UIOption]::OnlyErrorDialogs,
        [Microsoft.VisualBasic.FileIO.RecycleOption]::SendToRecycleBin)
}
```

---

### The `/showIncludes` probe must stay `ENCODING NONE` + report-only

`CMakeLists.txt` probes the localized MSVC `/showIncludes` prefix. Two changes in upstream
history touch that block, and **both are needed at once**:

| Change | What it does | Must keep? |
|---|---|---|
| `ENCODING NONE` (upstream #305) | Ninja matches the prefix against the compiler's **raw bytes**. Decoding them through the console code page makes Ninja record zero header dependencies, so editing a header schedules no rebuild. | **Yes** |
| report-only (upstream #167) | Never assign `CMAKE_CL_SHOWINCLUDES_PREFIX`. CMake reads that variable while `project()` enables each language, so assigning it afterwards cannot affect the configure - and on CMake 3.31.6 with Ninja it also stops the generator from writing `CMakeFiles/rules.ninja`. | **Yes** |

Upstream #305 reintroduced the assignment while keeping `ENCODING NONE`, so after merging
2.2.2 an **empty build directory** configures "successfully" but produces no
`CMakeFiles/rules.ninja`, and every build fails with:

```
ninja: error: build.ninja:35: loading 'CMakeFiles\rules.ninja':
The system cannot find the file specified.
```

This only shows up on a localized Windows install (zh-CN here: `AUTO` decodes
`注意: 包含文件:` from GBK, changing the bytes) **and** only from an empty build tree - an
incremental configure never re-runs the generator, which is why it hides after the first
successful configure. Ready-made caches therefore do not protect you.

When merging a future upstream release, check that block still looks like this:

```cmake
    RESULT_VARIABLE VEYRA_INCLUDE_RESULT ENCODING NONE)
...
  # report-only: never set CMAKE_CL_SHOWINCLUDES_PREFIX here
  set(VEYRA_INCLUDE_PREFIX "${CMAKE_MATCH_2}")
  file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/cl-showincludes-prefix.txt" "${VEYRA_INCLUDE_PREFIX}\n")
  if(NOT CMAKE_CL_SHOWINCLUDES_PREFIX STREQUAL VEYRA_INCLUDE_PREFIX)
    message(STATUS "... pass -DCMAKE_CL_SHOWINCLUDES_PREFIX=<prefix> at configure time.")
  endif()
```

Verify with two cheap checks after configuring from an empty directory:

```bat
:: 1. the generator wrote the rules file (expect a few hundred KB)
dir <build>\CMakeFiles\rules.ninja

:: 2. touching a header schedules work (expect a non-zero count)
ninja -C <build> -n | find /c "Building CXX"
```

If `rules.ninja` is missing, the block lost the report-only form. If touching a header
schedules nothing, it lost `ENCODING NONE`.

---

## 4. Tests

```bat
ctest --test-dir <build> --output-on-failure
```

Ten suites. Two traps, both cost a full round of false verification (2026-11-22):

**Trap 1 — missing DLLs look like a pass.** The test binaries link FFmpeg
(`avformat-63.dll`, `avcodec-63.dll`, `avutil-61.dll`, `swresample-7.dll`), but those live
in the **deploy directory**, not in `<build>`. Without them the process dies with
`0xC0000135` before `wmain` runs. A `cmd` wrapper that decides by `if errorlevel 1` treats
that as **0** and prints `ok` — nine suites reported `ALL_PASSED` while not one of them
had actually executed. Put the deploy directory on `PATH` and read the real exit code:

```powershell
$env:PATH = "<deploy>;<build>;<Qt>\bin;$env:PATH"
$p = Start-Process -FilePath ".\$name.exe" -Wait -PassThru -NoNewWindow
if ($p.ExitCode -ne 0) { "FAIL $name" }
```

**Trap 2 — suites that need a fixture argument.** These exit with code 2 when the argument
is missing, by design (`if (argc != N) return 2;`):

| Suite | Needs |
|---|---|
| `veyra_playlist_tests` | a writable fixture directory |
| `veyra_subtitle_format_tests` | two PGS fixtures |
| `veyra_subtitle_loading_tests` | a media file with text subtitle tracks |
| `veyra_subtitle_text_tests` | one SRT / subtitle file |
| `veyra_bitmap_subtitle_tests` | one PGS/SUP file |

Exit code 2 from these means **skipped, not failed**. Treat it as skipped; do not count it
as a pass.

---

## 5. Deployment layout

The player is deployed as a portable directory:

```
Veyra-2.2.2-NVIDIA-win64-portable/
  veyra_qml_ui.exe            <- the customization
  veyra_qml_ui.exe.custom     <- byte-identical copy, used by the launcher
  veyra_qml_ui.exe.orig       <- author's original binary, never modified
  qml/Veyra/                  <- QML from this branch
  qml.custom/Veyra/           <- same files, used when the launcher switches
  runtime_local/user-data-2.0.0/   <- user data: playlist, login, preferences
```

Both QML copies and both executables must be updated together. Updating only one leaves the
launcher pointing at a stale binary, and the UI you see will not match the code you changed.

---

## 中文

本文档说明分支 `local/2.2.2-merge`（基线 tag `custom-2.2.2`）是怎么构建出来的，目的是**可复现**——如果原机器没了，
照这个能重新构建出来。

> 这是**个人定制分支**，不是上游分支。改了什么、合并上游时怎么验收，
> 见 [CUSTOM-FEATURES.md](CUSTOM-FEATURES.md)。

### 1. 环境要求

这些是本分支构建和测试时用的版本，其他版本大概率也能用，但这些是已验证的。

| 组件 | 版本 | 说明 |
|---|---|---|
| Windows | 10 / 11 x64 | |
| Visual Studio | 2022 Community | MSVC v143 工具集 |
| CMake | 3.25+ | |
| Ninja | VS 自带 | |
| Qt | **6.8.3** msvc2022_64 | QML 界面依赖它 |
| FFmpeg | **n9.0.1** lgpl-shared | 预编译共享库 |
| libdovi | 仓库内 `deps/libdovi` | 杜比视界 RPU 解析 |

**第三方 SDK 不在仓库里**，位于 `third_party_local/`（被 `.gitignore` 排除）。不装某个
SDK 就把对应的 `-DVEYRA_*_ROOT` 去掉。

### 2. 配置

**构建路径必须是纯 ASCII**，含中文的路径会让 MSVC 工具链出各种难查的问题。

三个**绝对不能漏**的开关：

| 参数 | 漏了的后果 |
|---|---|
| `VEYRA_BUILD_QML_UI=ON` | **不生成 `veyra_qml_ui.exe`**，构建成功但没有主程序 |
| `VEYRA_ENABLE_EXPERIMENTAL_DLSSNR=ON` | `veyra_ngx` 目标不生成，**链接直接失败** |
| `VEYRA_CUDA_DRIVER_INCLUDE_DIR=…` | **VFG 静默禁用**，不报错不警告，补帧选项永远灰的 |

第三个最阴险。验证方法：配置后检查 `build.ninja` 里有 `VEYRA_HAVE_CUDA_DRIVER_HEADERS=1`。

#### 死命令：定制功能一条都不能少

**用户要求合并/更新上游版本时，必须保证 [CUSTOM-FEATURES.md](CUSTOM-FEATURES.md) 里
列出的每一条定制功能完整保留。上游若删除或改动了某条定制功能，先询问用户，
不许自作主张跟随上游删掉。**

这是硬约束，不是建议：

1. **“上游删的”不是理由。** 合并的目标是保住定制功能，上游删了就要拦下来补回去。
   2026-11-29 合并 2.2.2 时，上游 `e3894c21` 把「自动选择倍率」整套删了（只留一个
   `reservedMultiplierFlag` 占位），我跟着丢了，还用“上游删的”当解释——这是错的。
   **那个功能原本来自用户的 PR #136，作者合并进过主线，2.2.2 又删掉了**，属于回归，
   不是“上游自己的取舍”。
2. **功能丢失不一定会报错。** 那条提交的标题是「Restore detected HUD from source
   pixels and customize live captions」，和倍率毫无关系。功能可以在一个毫不相关的
   提交里被删掉。
3. **判定归属不能只看 `git author`。** 作者合并用户 PR 时用他自己的 agent 名义提交，
   例如 `850c90aa` 的 author 是 `Veyra Goal Agent`，说明里却写着
   `Source: georgeg911/Veyra-NRVideo`。只看 author 会把用户的功能误判成作者的。
   正确判据见 [CUSTOM-FEATURES.md](CUSTOM-FEATURES.md) 第六节。
4. **必须做第 4 层验收**（见下），只做声明/文件/产物三层会漏掉纯功能性的删除。

#### 合并上游版本后：零缺失的强制验收

**死命令：每次合并上游新版本，编译和启动通过都不算完成。必须先做四层比对，
确认没有任何声明、文件、产物、功能缺失，才允许部署。**

背景（2026-11-29 合并 2.2.2）：`CMakeLists.txt` 有 21 处声明在合并中被整段覆盖
而不报错——12 个着色器定义、6 处 `add_dependencies`、1 个 `add_test`、
FidelityFX 2.4.0 回退逻辑、`LauncherInstance.cpp`。项目**编译通过、启动正常、
日志无异常**，因为 `veyra_add_compute_shader` 生成的 target 不带 `ALL`，
只能靠 `add_dependencies` 挂进构建。定义和依赖同时丢失就形成闭环：没人构建，
也没人报错，只有用户点开 Smart SR、字幕保持、自适应超宽时才失败。

**第 1 层 · 声明级（必做）**

逐类比对 `CMakeLists.txt` 与上游，每类缺失数必须为 **0**：

```python
import subprocess, re
up  = subprocess.run(["git","show","<upstream-tag>:CMakeLists.txt"],
                     capture_output=True, text=True, encoding="utf-8", errors="replace").stdout
cur = open("CMakeLists.txt", encoding="utf-8", errors="replace").read()
def L(t, pat): return set(l.strip() for l in t.split("\n") if re.search(pat, l))
for name, pat in {
  "add_executable":   r"add_executable\(",
  "add_library":      r"add_library\(",
  "add_test":         r"add_test\(",
  "target_sources":   r"target_sources\(",
  "shader_compute":   r"veyra_add_compute_shader\(",
  "shader_variant":   r"veyra_add_compute_shader_variant\(",
  "shader_pixel":     r"veyra_add_pixel_shader",
  "shader_graphics":  r"veyra_add_graphics_shader",
  "add_dependencies": r"add_dependencies\(",
}.items():
    missing = L(up, pat) - L(cur, pat)
    print(f"{name:18s} {'OK' if not missing else 'FAIL 缺 '+str(len(missing))}")
    for m in sorted(missing)[:5]: print("    -", m[:110])
```

注意 `add_dependencies(veyra_pipeline ...)` 在上游可能**分多个块出现**，
比对时必须按整行文本比，不能只看第一个匹配。

**第 2 层 · 文件级（必做）**

```bash
git ls-tree -r <upstream-tag> --name-only | grep -E "\.(cpp|h|hlsl|hlsli)$" | sort > /tmp/up.txt
find . -path ./build -prune -o -type f \( -name "*.cpp" -o -name "*.h" \
     -o -name "*.hlsl" -o -name "*.hlsli" \) -print | sed 's|^\./||' | sort > /tmp/my.txt
comm -23 /tmp/up.txt /tmp/my.txt    # 必须为空
```

**第 3 层 · 产物级（必做）**

全量构建后，枚举上游所有 `shader` 声明的输出名，逐个确认 `.dxil` 存在：

```bash
# 上游声明过的着色器输出名
git show <upstream-tag>:CMakeLists.txt \
  | grep -oE "veyra_add_(compute|pixel|graphics)_shader(_variant)?\([^)]*\)" \
  | sed -E 's/.*[ ]([A-Za-z0-9_]+)( VEYRA_[A-Z0-9_]+)?\)$/\1/' | sort -u > /tmp/sh.txt

# 逐个检查构建产物
while read s; do
  [ -f "build/shaders/$s.dxil" ] || echo "MISSING: $s.dxil"
done < /tmp/sh.txt
```

**如果第 3 层出现 MISSING，几乎一定是第 1 层的 `add_dependencies` 漏了**
——target 定义了但没人要求构建。

**第 4 层 · 功能级（必做，最容易漏）**

前三层只看得到「构建系统里登记了什么」，看不到「某个用户功能被上游悄悄删掉了」。
定制功能的删除通常是零信号的：编译过、启动正常、日志干净。

**最可靠的做法是和上一个基线 tag 对比。** 当前基线是 `custom-2.2.2`；合并新版本后：

```bash
# 定制新增的文件一个个都还在吗
git diff --diff-filter=A --name-only custom-2.2.2 HEAD -- 'include/*' 'src/*' 'qml/*' 'apps/*'
# 期望：输出为空，或每一项都能解释成「被上游重组进了别的文件」

# 定制符号还在吗
for sym in BilibiliResolver BilibiliExtras audioMirror DanmakuOverlay \
           DoviCm4 DoviEnhancedCurve fgAutoMultiplier iptvHlgCompatibility subtitlePreset; do
  n=$(git grep -l "$sym" HEAD -- include/ src/ qml/ 2>/dev/null | wc -l)
  [ "$n" -eq 0 ] && echo "⚠ 定制符号丢失: $sym"
done
```

逐条检查 [CUSTOM-FEATURES.md](CUSTOM-FEATURES.md) 的「载体」列，**后端符号和 QML 入口
都要在**：

```bash
# 后端符号还在吗
grep -rl "BilibiliResolver" include/ src/ | wc -l            # 应 ≥ 4
grep -c "fgAutoMultiplier" include/veyra/ui/QmlPlayerBridge.h # 应 ≥ 2
grep -rl "hudLock" include/ src/ | wc -l                     # 应 ≥ 2

# QML 入口还在吗
grep -rl "自动选择倍率" qml/Veyra/ | wc -l                    # 应 = 2（专业页 + 节点页）
grep -rl "HUD 自动锁定" qml/Veyra/ | wc -l                    # 应 ≥ 1
grep -rl "双语" qml/Veyra/ | wc -l                            # 应 ≥ 2
```

更稳的做法是和**上一个能用的定制分支**做符号级对比，而不是只看绝对数量：

```bash
# 合并前分支 vs 当前：Q_PROPERTY / 公开方法 / QML objectName 的差集
git show <旧定制分支>:include/veyra/ui/QmlPlayerBridge.h \
  | grep -oE "Q_PROPERTY\([A-Za-z]+ [a-zA-Z]+" | sort -u > /tmp/a.txt
grep -oE "Q_PROPERTY\([A-Za-z]+ [a-zA-Z]+" include/veyra/ui/QmlPlayerBridge.h | sort -u > /tmp/b.txt
comm -23 /tmp/a.txt /tmp/b.txt      # 必须为空，或每一项都能解释成「上游改名/重组」
```

**差集里出现任何一项，先判断它是「上游改名/重组」还是「真的没了」。**
判断不了就问用户，不要默认接受。

**四层全绿才能进入部署。** 任何一层有缺失，先补再谈编译。

### 3. 构建

```bat
cmake --build <build> -j 16
```

**绝对不要把构建输出接管道**（`| tee`、`| more`），Windows 上可能死锁编译器，留下一个
看起来成功实际半成品的结果。重定向到文件再读。

**改过广泛包含的头文件后必须全量重建**（回收 `.obj`），否则会得到目标文件布局不一致的
二进制，启动时崩在 `0xC0000005` 低偏移处。

#### `/showIncludes` 探测必须是 `ENCODING NONE` + report-only

`CMakeLists.txt` 里有一段探测中文 MSVC `/showIncludes` 前缀的代码。上游历史上有两次改动
碰过它，**两个都必须保留**：

| 改动 | 作用 | 必须保留 |
|---|---|---|
| `ENCODING NONE`（上游 #305）| Ninja 拿编译器的**原始字节**去匹配前缀。用 `AUTO` 会按控制台代码页解码，字节一变，Ninja 记到 0 个头文件依赖，改 `.h` 不触发重编 | **是** |
| report-only（上游 #167）| 不赋值 `CMAKE_CL_SHOWINCLUDES_PREFIX`。这个变量在 `project()` 启用各语言时就被读了，之后赋值对本次配置无效；而且在 CMake 3.31.6 + Ninja 下还会让生成器**不写 `CMakeFiles/rules.ninja`** | **是** |

上游 #305 保留 `ENCODING NONE` 的同时把赋值加了回来。合完 2.2.2 后，**空构建目录**配置
会「成功」，但 `CMakeFiles/rules.ninja` 不存在，构建报：

```
ninja: error: build.ninja:35: loading 'CMakeFiles\rules.ninja':
The system cannot find the file specified.
```

只在**中文 Windows** 下出现（`AUTO` 把 `注意: 包含文件:` 从 GBK 解码成 UTF-8，字节变了），
而且只在**空目录**下出现——增量配置不会重跑生成器，所以第一次配置成功后就被掩盖了。
**现成的缓存目录救不了你。**

每次合并上游后确认那段还是这个样子：

```cmake
    RESULT_VARIABLE VEYRA_INCLUDE_RESULT ENCODING NONE)
...
  # report-only：这里绝不 set CMAKE_CL_SHOWINCLUDES_PREFIX
  set(VEYRA_INCLUDE_PREFIX "${CMAKE_MATCH_2}")
  file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/cl-showincludes-prefix.txt" "${VEYRA_INCLUDE_PREFIX}\n")
  if(NOT CMAKE_CL_SHOWINCLUDES_PREFIX STREQUAL VEYRA_INCLUDE_PREFIX)
    message(STATUS "... pass -DCMAKE_CL_SHOWINCLUDES_PREFIX=<prefix> at configure time.")
  endif()
```

空目录配置完后，用两条廉价检查验证：

```bat
:: 1. 生成器写出了规则文件（应是几百 KB）
dir <build>\CMakeFiles\rules.ninja

:: 2. 触碰头文件会排活（应是正数）
ninja -C <build> -n | find /c "Building CXX"
```

`rules.ninja` 缺失 = 报告式写法丢了；触碰头文件没排活 = `ENCODING NONE` 丢了。

### 4. 测试

```bat
ctest --test-dir <build> --output-on-failure
```

十个套件。有两个坑，各花掉过一整轮假验证（2026-11-22）：

**坑一：缺 DLL 会被误判成通过。** 测试程序链接了 FFmpeg（`avformat-63.dll`、
`avcodec-63.dll`、`avutil-61.dll`、`swresample-7.dll`），但这几个 DLL 只在**部署目录**里，
`<build>` 里没有。缺了就在 `wmain` 之前以 `0xC0000135` 退出。用 `if errorlevel 1` 判定的
批处理会把高位退出码当成 **0**，于是 9 个套件整齐输出 `ok`、报告 `ALL_PASSED`，
而实际上一个都没跑。正确做法：把部署目录加进 `PATH`，并读真实退出码：

```powershell
$env:PATH = "<部署目录>;<build>;<Qt>\bin;$env:PATH"
$p = Start-Process -FilePath ".\$name.exe" -Wait -PassThru -NoNewWindow
if ($p.ExitCode -ne 0) { "FAIL $name" }
```

**坑二：需要参数的套件。** 以下套件缺参数时按设计返回退出码 2（`if (argc != N) return 2;`）：

| 套件 | 需要什么 |
|---|---|
| `veyra_playlist_tests` | 一个可写的 fixture 目录 |
| `veyra_subtitle_format_tests` | 两个 PGS 素材 |
| `veyra_subtitle_loading_tests` | 含文本字幕轨的媒体文件 |
| `veyra_subtitle_text_tests` | 一个 SRT / 字幕文件 |
| `veyra_bitmap_subtitle_tests` | 一个 PGS/SUP 素材 |

这些套件返回 2 是**跳过，不是失败**；但也不能算通过。

### 5. 部署结构

便携目录，两个 exe、两处 QML 必须同时更新。只更新一个会导致启动脚本指向旧二进制，
看到的界面和改过的代码对不上。
