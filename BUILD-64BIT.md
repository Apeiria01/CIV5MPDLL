# 从源码构建 64 位补丁 MPDLL（开发者速查）

1. **克隆（源码完整版分支）**
   ```
   git clone -b x64-build-src https://github.com/YANYVDU/CIV5MPDLL
   cd CIV5MPDLL
   ```
   这个分支自带 `64bit/` 工具链源码、`exe-tables/` 地址表和 `deps/vp64build-rel.tar.gz`
   （闭源库桩 + x64 的 lua/数据库/本地化库 + smoke host，94 MB，首次构建时自动解压）。

   **路径要求：克隆必须放在纯 ASCII 路径下**（例如 `D:\Git\CIV5\CIV5MPDLL`）。CMake 在非 ASCII 工作目录下会崩溃（0xC0000409，中文 `新建文件夹` 这类路径必现）；build_vp64.cmd 会先检查并直接报错提醒。

2. **工具链（一次性）**
   - VS2022（含 C++、CMake、Ninja，默认 Community 路径；Professional/Enterprise 也会自动找）
   - LLVM clang-cl 19（`D:\Tools\LLVM\bin` 或 `C:\Program Files\LLVM\bin`；也可用 `VP64_LLVM_BIN` 指定）
   - 无需 VS2008：VC9 / 6.0A 头与库已 vendored 到 `third_party\vc9-runtime`（`-fms-compatibility-version=15.00` 报告 _MSC_VER 1500）；
     联机清单（manifest）用 Windows SDK 10/11 的 mt.exe（`SP64_MT` 可指定）
   - 如果SDK 10的位置不在C盘，设置以下环境变量，以SDK 10.0.22621.0在`D:\Windows Kits`为例
     setx SP64_MT "D:\Windows Kits\10\bin\10.0.22621.0\x86\mt.exe"
     setx SP64_RC "D:\Windows Kits\10\bin\10.0.22621.0\x86\rc.exe"
     setx SP64_FXC "D:\Windows Kits\10\bin\10.0.22621.0\x64\fxc.exe"
   - Python 3.11+

3. **一条命令构建全部 64 位件（约 4 分钟）**
   ```
   build_sp64.cmd
   ```
   依次构建 server.exe、32 位代理、shell_composite、x64 游戏 DLL，最后组装插件目录并派生 purity.tsv、
   写 shell_composite.sha256。首次运行会先把 `deps/vp64build-rel.tar.gz` 解压到 `BuildTemp\`。

4. **产物**
   - `BuildOutput\VS2022_Releasex64\CvGameCore_Expansion2.dll`：x64 游戏核心
   - `BuildTemp\vp64server\bin`、`BuildTemp\vp64proxy\bin`、`BuildTemp\vp64shell\bin`
   - `BuildTemp\vp64-kit`：按发布布局拼好的插件目录（可直接给 bundle-kit / release 用）

5. **打包与发布（可选）**
   ```
   bundle-kit.cmd -Source BuildTemp\vp64-kit -OutDir release-kit
   release.cmd -Pack -PluginSource <解压后的 kit 目录>
   ```
   只改 32 位：`release.cmd -SkipX64 -PluginSource <kit>`
   （不自己编 64 位时，仍可用 Releases 里的 `MPDLL-vp64-plugin-*.zip` 当插件来源。）

   **单指令打包** 运行pack.cmd，会自动将对应版本的MPDLL模组打包并复制到Mods目录下

6. **产物位置**
   `%USERPROFILE%\Documents\My Games\Sid Meier's Civilization 5\MODS\(1) CIV5MPDLL (v 68)`

7. **验证**
   游戏 → 单机 → 模组 → 勾选 `(1) CIV5MPDLL` → 重载
   - 32 位：`DLL\vp64helper.exe off`（默认）→ `Logs\VP64\vpproxy.log` 出现 `mode=off: ... loaded at`
   - 64 位：`DLL\vp64helper.exe on` → `Logs\VP64\run\<最新>\vpproxy.log` 出现 `mode=on`
   - 切模式前**必须完全退出游戏**，别手改 `vpproxy.ini`

**注意**：`VP64\CvGameCore_Expansion2_x64.dll` 和 `VP64\purity.tsv` 必须成对（build_vp64 会按本次构建的 DLL
重新派生 purity.tsv）；存档与 2026-11-30 前的旧版不通用，32↔64 互通。
