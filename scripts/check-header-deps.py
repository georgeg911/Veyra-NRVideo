"""部署前的头文件依赖自检（2026-12-01 加，血泪教训）。

背景
----
中文 Windows 上 MSVC 的 `/showIncludes` 前缀是 GBK 字节
（`注意: 包含文件:` 的 0xd7 0xa2 ...），而 CMake 把这个前缀按 UTF-8 写进
`CMakeFiles/rules.ninja`。Ninja 按 UTF-8 读配置、按字节比编译器输出，两边
永远对不上，于是**每个 obj 都被记成 `#deps 0`**——改任何头文件都不再触发重编。

后果不是报错，而是**新旧 obj 混编**：
  * 2026-11-30  播放中再开文件必崩（0xC0000005 @ 0x19B350）
  * 2026-12-01  所有文件都打不开（界面「视频初始化失败」）
两次都因为改了 `FramePacket.h` / `VideoPresenter.h` 的结构体布局，一部分 obj
按旧布局编译，另一部分按新布局，CPU 与 GPU 侧对同一个缓冲大小认知不一致。

修法
----
1. 构建时 `set VSLANG=1033`，强制 MSVC 输出英文前缀
   （`Note: including file:`，纯 ASCII，与 CMake 内置默认值一致）。
2. 删掉已经污染的 `.ninja_deps` 让它重新收集。
3. 本脚本在部署前跑两条检查，任何一条不过就拒绝部署。

退出码：0 = 通过，1 = 有问题
"""

import os
import subprocess
import sys

# Build directory: first CLI argument, else $VEYRA_BUILD, else ../build.
# Nothing here may hard-code a developer's own checkout - the point of this
# script is that any contributor on a Chinese Windows can run it.
def resolve_build_dir():
    if len(sys.argv) > 1 and sys.argv[1].strip():
        return os.path.abspath(sys.argv[1])
    env = os.environ.get("VEYRA_BUILD", "").strip()
    if env:
        return os.path.abspath(env)
    here = os.path.dirname(os.path.abspath(__file__))
    return os.path.abspath(os.path.join(here, "..", "..", "build"))

BUILD = resolve_build_dir()

def resolve_ninja():
    """Locate ninja: PATH first, then next to the CMake that generated the build.

    On a normal vcvars64 shell plain "ninja" is on PATH. Contributors who run this
    from a plain cmd (or an IDE) do not have it, and reporting "ninja not found" for
    something that ships with CMake is just noise.
    """
    from shutil import which
    found = which("ninja")
    if found:
        return found
    # CMake bundles ninja under its own install tree.
    cache = os.path.join(BUILD, "CMakeCache.txt")
    if os.path.isfile(cache):
        try:
            with open(cache, "r", encoding="utf-8", errors="replace") as handle:
                for line in handle:
                    if line.startswith("CMAKE_MAKE_PROGRAM:"):
                        candidate = line.split("=", 1)[1].strip()
                        if os.path.isfile(candidate):
                            return candidate
        except OSError:
            pass
    return "ninja"

NINJA = resolve_ninja()

# 这些 obj 本来就没有头文件依赖，零依赖不算失败。
# qrc_*.cpp 是 Qt 由 .qrc 生成的资源注册代码，只 include 标准头；
# .rc.res 和 autogen 同理。
IGNORE_SUBSTRINGS = (".rc.res", "autogen", "rcc_", "/rcc/", "qrc_")

# 只对真正会进主程序的 target 要求依赖记录。
# 工具/探针/fixture 即使依赖没记录，改它们也不影响发布包，把它们算进来
# 只会让这个检查天天误报，最后没人看。
REQUIRED_TARGETS = (
    "veyra_engine.dir",
    "veyra_gfx.dir",
    "veyra_pipeline.dir",
    "veyra_sources.dir",
    "veyra_media.dir",
    "veyra_base.dir",
    "veyra_qml_bridge.dir",
    "veyra_ui.dir",
    "veyra_qml_ui.dir",
)


def fail(msg):
    print(f"[FAIL] {msg}")
    return 1


def ok(msg):
    print(f"[ OK ] {msg}")
    return 0


def check_deps_database():
    """deps 数据库里不应再有零依赖的 C++ obj。"""
    try:
        out = subprocess.run(
            [NINJA, "-C", BUILD, "-t", "deps"],
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            env={**os.environ, "VSLANG": "1033"},
        )
    except FileNotFoundError:
        return fail(f"ninja not found (looked for {NINJA!r}; run from a vcvars64 shell or pass the build dir)")
    if out.returncode != 0:
        return fail(f"ninja -t deps 失败: {out.stderr.strip()[:200]}")

    zero = []
    for block in out.stdout.split("\n\n"):
        if "#deps 0," not in block:
            continue
        head = block.split(":")[0].strip()
        if not head.endswith(".obj"):
            continue
        if any(s in head for s in IGNORE_SUBSTRINGS):
            continue
        # 只看会进发布包的那些 target。
        if not any(t in head for t in REQUIRED_TARGETS):
            continue
        zero.append(head)

    if zero:
        print(f"[FAIL] {len(zero)} 个主程序 obj 依赖记录为 0 —— Ninja 的 "
              f"/showIncludes 解析失效，改头文件不会触发重编")
        for z in zero[:8]:
            print(f"        {z}")
        print("       修法：set VSLANG=1033 后删掉 .ninja_deps 再全量重建")
        return 1
    return ok("主程序的头文件依赖跟踪正常")


def check_stale_objects():
    """问 Ninja 自己：现在有没有该做而没做的工作。

    比"拿最新头文件的 mtime 去比所有 obj"可靠得多 —— 后者会把 probe 残留的
    obj、以及本来就早于某个头文件的历史 obj 全部算成问题。Ninja 的 dry run
    用同一套依赖图和 mtime 规则，它说没事就是没事。
    """
    try:
        out = subprocess.run(
            [NINJA, "-C", BUILD, "-n"],
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            env={**os.environ, "VSLANG": "1033"},
        )
    except FileNotFoundError:
        return fail(f"ninja not found (looked for {NINJA!r}; run from a vcvars64 shell or pass the build dir)")
    if out.returncode != 0:
        return fail(f"ninja -n 失败: {out.stderr.strip()[:300]}")

    # "no work to do." 表示构建树与源一致。
    text = out.stdout.strip()
    if "no work to do" in text:
        return ok("构建树与源码一致（ninja 无待办工作）")

    # Re-running CMake / 生成阶段不是陈旧 obj，先让调用方跑一次构建即可。
    lines = [l for l in text.splitlines() if l.startswith("[")]

    # 这些是每次构建都会跑的辅助步骤（子项目、复制、QML 同步），
    # 它们永远出现在待办里，不能当成陈旧 obj。
    NOISE = (
        "Re-running CMake",
        "Generating",
        "Restat",
        "Performing build step",
        "Performing install step",
        "Completed '",
        "copy_if_different",
        "Copying QML",
        "Automatic MOC",
        "Automatic RCC",
        "Automatic UIC",
    )
    real = [l for l in lines if not any(n in l for n in NOISE)]
    if not real:
        return ok("只有辅助步骤待做（不是陈旧 obj）")

    print(f"[FAIL] ninja 认为还有 {len(real)} 步编译/链接待做"
          f"（存在陈旧 obj 或未构建的改动）")
    for l in real[:8]:
        print(f"        {l}")
    print("       修法：先跑一次完整构建，再重新自检")
    return 1


def main():
    rc = check_deps_database()
    if rc:
        return rc
    rc = check_stale_objects()
    if rc:
        return rc
    print("[ OK ] 可以部署")
    return 0


if __name__ == "__main__":
    sys.exit(main())
