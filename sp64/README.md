> 64 位补丁参考仓库：https://github.com/artemigkh/Community-Patch-DLL

# sp64/ — SP 的 64 位补丁源码

这是 SP 版 64 位补丁的源码树，从 `x64-build-src` 分支的 `64bit/`（VP64 工具链）分离出来，
去掉 VP 专属的文档、研究与发布流程，后续在这里继续去 VP 化。

## 结构

| 目录 | 内容 |
|---|---|
| `server/` | 64 位 server.exe（运行 x64 DLL、渲染世界） |
| `proxy/` | 32 位代理 `CvGameCore_Expansion2.dll` 与 `sp64helper.exe` |
| `shell/` | 复合器 `shell_composite.dll` |
| `ipc/` | 32/64 位共用的 IPC 与 CMake 核心 |
| `render/` | 服务端渲染（地形、单位、FOW、特效） |
| `models/` | 接口模型生成 |
| `options/` | 设置文件加载器（`SP64Options.ini`，待改名去 VP） |
| `exebuild/` | EXE 地址表与符号模式 |
| `tools/` | 构建工具：`x64-dll`（闭源库桩与 x64 DLL 构建）、`exebuild`、`d10`、`harness`、`export` |
| `deps/` | 锁文件（`dll.lock` 等，阶段 2 换成 SP 自己的） |
| `interfaces/` | server/proxy 的接口模型源：VP 头文件 + 导入库（无 .cpp），从 VP fork 精简而来 |

## 当前阶段（模型源：sp64/interfaces）

- 本目录是 `64bit/` 的复制，没有带过来的是 `research/`、`docs/`、`.github/`、`CONTRIBUTING*`；`tools/release/` 因 `settings.py`、`descriptor.py` 被构建引用而暂时保留。
- server/proxy 的接口模型与编译头来自 `sp64/interfaces`（从 VP fork 剥掉 .cpp 实现后只留 323 个头 + 10 个导入库）；`vp64/` 已删除，构建不再引用它。
- 根目录入口是 `build_sp64.cmd`；`build_x64.cmd` 优先使用本目录的 `tools/x64-dll`。
- 旧的 `64bit/` 保留到运行时验证通过。

## 阶段 2 头适配（2026-12-04）

从 VP64 fork 收回、现在放在本仓库源码里的四处（都是 x64 接口需要，不改 32 位行为）：

1. `CvGameCoreDLLUtil/include/CvDllInterfaces.h`：`ICvUnknown::Destroy` 由 protected 改 public；`ICvRandom::GetSeed` 返回 `unsigned long long`。
2. `CvGameCoreDLL_Expansion2/CvDllRandom.h/.cpp`：`GetSeed` 同步为 `unsigned long long`。
3. `CvGameCoreDLL_Expansion2/CvGlobals.h`：`(std::min)` 防 windef 的 `min` 宏。
4. `sp64/server/src/srv_common.h`：在 `CvGameCoreDLLUtil.h` 前 include `FireWorks/FFreeListArrayBase.h` 与 `FFastList.h`。

构建已通过（server、proxy、shell、x64 DLL、kit）。**purity 白名单从 169 降到 51**：`derive_purity` 的审计基线仍按 VP 源码文本，需要给 MPDLL 源码重做一次 `--make-baseline`。

## 2026-12-04 回归（根源码模型源）

用本仓库根目录的 DLL 头生成接口模型后，proxy/server 在加载模组（`INSERT INTO Defines` 之后）时 server 侧出现约 19k 个坏句柄，proxy 的 boot 线程随即栈溢出 `0xC00000FD`，游戏以 `0xC0000005` 退出。回退到 `vp64/dll-src` 后恢复正常（改名版 proxy/helper/ini 已验证可玩）。

补充排查（2026-12-04）：用 `extract_model.py` 对根目录源码重新提取接口模型成功——75 个接口、1615 个虚函数、vtable 槽位与 VP 模型一致，只有 `AddMessage` 的参数写法差异。因此**模型层不是根因**。头文件对比：`CvEnums.h` 只有 2 个同名常量值不同（`AI_HOMELAND_MOVE_NONE`、`NO_GREAT_WORK_ARTIFACT_CLASS`）；`CvEnumSerialization.h` 的差异是空格格式；`CvWeightedVector.h` 是模板实现差异。接口语义一致，根因暂未定位（可能在 server 与 x64 DLL 共用的模板头/编译宏），因此当前保留 VP 源模型作为可用配置。

headless 运行时验证（2026-12-04）：`server/run_server.py` 加载 `t1.Civ5Save` 跑 3 回合，exit 0；turn 2/3 用时 0.598 / 0.113 s；59 个 unserved 方法全部在 `unserved-allowlist.txt` 内。

## 构建

```cmd
build_sp64.cmd
```

产物在 `BuildTemp\vp64-kit`（阶段 2 改名）。

## 待办

1. 给 MPDLL 源码重做 purity 基线，恢复 169 条审计（当前 51/169）。
2. VP64 命名清理：第 1、2 批、`Vp64Opt`→`Sp64Opt`、`SP64Options.ini` 已完成；剩余按 `RENAME-PLAN.md` 做（`VP64\` 部署目录、`VP64Shell_<pid>` 共享内存、`SP64_*` 宏及文档文本）。
3. 删旧 `64bit/`，更新文档。
4. 拆分 `tools/release` 中构建必需的部分与 VP 发布流程。

## 读档验证（2026-12-04）

用 `sp64/server/run_server.py` 读 `帕卡尔_0013 BC-3090.Civ5Save`（复制到 ASCII 路径），DB 用游戏编译的 `cache\Civ5DebugDatabase.db`：exit 0，phase load ok，result passed（turn 13，27 个 unserved 全在 allowlist）。

## 真实游戏验收（2026-12-04）

把当前 kit 部署到 MODS 后进游戏：读档并跑了一回合，正常（用户确认）。

## 3a 部署目录改名（2026-12-04）

- 插件部署目录 `VP64\` → `SP64\`：proxy/helper 的默认目录、`x64_dir`、报告/通知/诊断目录都改用 SP64；旧部署目录不存在时双向回退（先 `SP64`、再 `VP64`）。
- `build_sp64.cmd` 的 kit 布局、`release.ps1` 的部署 ini/打包清单、`bundle-release-kit.ps1`、`pack.cmd` 同步为 `SP64\`。
- 旧的 `DLL\VP64\` 已移到 `_review_tmp\vp64-dir-migrated-20261204`，避免被旧配置选中旧二进制。
- 实测：部署后读档跑一回合正常。

## 3b 共享内存改名（2026-12-04）

- proxy 的共享内存前缀 `Local\VP64Shell_` / `Local\VP64ShellWorld_` → `Local\SP64Shell_` / `Local\SP64ShellWorld_`；复合器经 `SP64SHELL_SECTION` 跟随。
- 部署后进游戏读档跑过回合、正常退出（sp64proxy.log 的 orderly shutdown，无异常）。

## purity 重审计（2026-12-04）

- `derive_purity.py --make-baseline` 新增 `--audit-src`（审计一个 git 检出，而不是 fork 的 commit）。基线按本仓库源码重建：**167/169**（自动可达 77，其余 90 条按本仓库实现人工补齐）。
- 其余 92 条需要在 MPDLL 源码里人工重新定位/复核，清单在 `purity-todo.txt`。
- `build_sp64.cmd` 的 derive 改用完整源码树（`sp64/interfaces` 只有头文件，会让 derive 保留 0 条）。

## 第 4 批内部命名（2026-12-04）

- `VPSHELL_*` 环境变量/开关 → `SP64SHELL_*`；`vpproxy.log` → `sp64proxy.log`；默认窗口标题前缀 `[SP64]`。

- 手动审计：90 条按 MPDLL 源码里的实现（CvDll* 包装 / Lua 绑定 / DLL getter）重新定位并确认纯，刷新了基线；只剩 2 条 `City.IsFranchised`、`Game.GetCorporationFounder` 保留 dropped（MPDLL 没有 corporation 实现）。

## 去掉 VS2008/VS2013 安装要求（2026-12-04）

- 32 位 DLL、proxy、helper 编译不再调用 `vsvars32.bat`：VC9 头/库与 6.0A SDK 头/库已 vendored 到 `third_party/vc9-runtime`（当时 157 头 + 20 库，~28.6 MB；2026-12-05 已补全，见下文「全量去除 VS2008」）。
- 删除 VS2010/2012/2013 工程、`MPDLLCompile.props`（唯一 VS2013 引用）与旧 `build_vp_clang.py`；x64 工程仍用 VS2022（v143）。
- 32 位构建需要：LLVM 19 + Python + 本仓库；不再需要安装 VS2008 或 VS2013。

## 诊断/报错工具汉化（2026-12-04）

- sp64helper 的弹窗（标题、说明、按钮、各类失败/提示）、`status` 输出、`usage`，以及诊断报告的标题与说明段改为中文；
- proxy 与 server 的错误报告首行改为中文；技术值、路径、键名与报告正文保持原样。
- 构建通过，`sp64helper status` 已验证中文输出。


## VP64 0.1b6 → 0.1b6h1 合入（2026-12-05）

上游 `artemigkh/Community-Patch-DLL` 从本仓库钉的 0.1b6（`de35a9a9`）到 0.1b6h1（`dacbb5167`）之间有 4 个提交、65 个文件。按功能合入，命名、段布局与集成点都换成本仓库的：

| 合入内容 | 本仓库落点 | 要点 |
|---|---|---|
| 引擎 Lua 调用保留全部返回值（上游 `5e8146626`、`dd3f37f27`） | `proxy/src/proxy_luamultret.h`、`proxy_lua.cpp` 的 ServeLuaCall；测试 `proxy/tests/luamultret` | 引擎的 `CallFunction` 对 `LUA_MULTRET` 按 `-1 - nRet` 摘错误处理器，等于丢掉最后一个返回值：地图脚本 `GetMapInitData` 的表到不了 DLL，Huge 图按世界尺寸自己的网格生成 |
| 世界建造者地图相对路径（上游 ticket 5100） | `server/src/remote/srv_remote_wbpath.cpp`、`srv_remote_lua.cpp` 的 WbServe；测试 `server/tests/wbpath` | 服务器的工作目录是 run 目录，相对 `.Civ5Map` 名找不到文件：1×1 空图，`Init2` 崩。绝对路径与 UNC 不变 |
| EXE 模态框时间不计入安装等待（上游 ticket 5109） | `shell_shared.h` 的新块（`SP64SHELL_EXEBOX_OFFSET` 384，在 376 B 头与 512 的 mode 块之间）、`shell/common/vp_exe_box.h`、`proxy/src/proxy_exe_box.*`、`proxy_rt.cpp`、`server/src/render/srv_exe_box.h`、`srv_fow_scene.cpp` 的雾钟 | 缺美术的模组弹「Texture Load Error」会卡住 EXE 主线程，雾的安装等待按墙钟超时结束游戏。代理只读地监视 EXE 主线程的 `#32770` 窗口并发布到共享段，服务器雾钟先扣掉这段时间再套 0429 的 stall 上限 |
| 冻结守卫（上游 ticket 0997） | `shell/composite/lk_hung.h`、`shell_composite.cpp` | 系统睡眠/Modern Standby 的整机冻结不再被锁步等待误判成服务器挂死（此前唤醒后当场以 `LKX_HUNG_HB` 结束）；只取冻结规则，未带上游 0922 的 busy 规则（本仓库 shell 早于该提交） |

未合入及原因：

- `4e7e9face` 的 x64 DLL 源与 `64bit/` 文件夹增量：本仓库 x64 DLL 源在 `Vp64` 分叉模型下自有版本，编译修复/存档宽度等要按本仓库源逐条核对，未整块合入。
- `CvLuaPlayer.cpp` 的市民玩家索引保护：本仓库已有 2026-12-01 的同类改动（`39c71344`）。
- 组合器的模型迷雾等待（5109 的另一个消费者）与单位滤镜的 thaw：属 `fow_models.cpp`/`unit_filter.cpp` 的旧版环境结构，需先与上游 0922 的 shell 同步。
- `deps/dll.lock`、`model/*.json`、`tools/release/*`：本仓库的 pin、生成物与发布流程不同；构建里 `derive_purity` 已按本仓库源码重推（167 条）。

验证（2026-12-05）：

- `build_sp64.cmd` 全链路通过（server、proxy、shell、x64 DLL、kit）。
- `python -I sp64/proxy/tests/luamultret/test_luamultret.py --scratch DIR`：5/5 通过（MSVC x86 / VS 2022 + 源码 Lua 5.1.4，不依赖 VS2008；ASan 用 `--asan` 另跑，本机 ASan 初始化即失败，与本次改动无关）。
- `python -I sp64/server/tests/wbpath/run_wbpath_test.py --out DIR`：34/34 通过。
- 模态框与冻结守卫没有单元测试：需要带 EXE 的实机场景（`shell/tests/test_lockstep.py` 与进游戏弹框），留待实机验收。

## 全量去除 VS2008（2026-12-05）

- 所有 x86 构建/测试不再调用 `vsvars32.bat`，也不再读机器上的 VS2008 路径：`toolchain.x86_env()` 只给 `third_party/vc9-runtime` 的 INCLUDE/LIB，构建入口（proxy、helper、32 位 DLL、ipc、测试、gen 工具）都用它；
- 每个 x86 clang-cl 调用都带 `/clang:-fms-compatibility-version=15.00`：clang-cl 报告 `_MSC_VER 1500` 并生成 VC9 代码（没有 `__Init_thread_*` 魔术静态、`___std_terminate`、sized delete——VC9 的 CRT 里没有这些），再配 `/D_USE_DECLSPECS_FOR_SAL=1` 走 vendored `sal.h` 的 `__declspec` 路径；
- vendored 树补全：VC9 include 由 100 个补到完整 219 个（含 `errno.h`、`codeanalysis/sourceannotations.h`），SDK 6.0A 按 x86 构建实际需要的头补齐（`cderr.h`、`commdlg.h`、`winsock.h` 等 20 个）；
- manifest 的 `mt.exe` 改用 Windows SDK 10/11（`toolchain.find_mt()`，`SP64_MT` 可指定；llvm-mt 不支持 `-outputresource`），不再是 SDK 6.0A 的；
- 研究/导出工具（`run_ab`、`save-width-census`、`cleanbuild`、exebuild 测试）同步改为 vendored 环境；
- 验证：`build_sp64` 全链路（server、proxy、shell、x64 DLL、kit）通过，proxy 的产品构建在纯 vendored 环境下链接成功（sha256 见构建日志）；
- 32 位闭源库版本也已在无 VS2008/VS2013 的环境下链接成功：`tools/build32_clang.py --src .`（`--linker` 默认 `auto`，闭源库用 VS2022 的 link.exe /LTCG；`comsuppw.lib` 已 vendored，`tools/x86/msvc2013_math_helpers.cpp` 提供闭源对象要的 `__ftol3`），产物 `BuildTemp\build32-final\CvGameCore_Expansion2.dll` 9,320,960 字节；
- 32 位测试/研究工具（proxy 测试、`run_ab`、`save-width-census`、exebuild 测试、`cleanbuild`）同步改为 vendored 环境；
- 已知限制：这些测试的 ASan 部分在本机初始化即失败（`interception_win.cpp:172`，与本次改动无关）；`--no-fireworks-lib` 的 open 替换路线（openfires）还需要补 FLua/PlayerVoteTypes 桩才能链接，属另一项工作。

## 反误报：sp64helper.exe 补元数据 + 可复现（2026-12-10）

`Downloads\360误报与分发方案.md` 的 P0 两项（方案 A、B）已落地在 `fast` 分支，方案 E 的发布侧记录一并补齐；方案 C（代码签名）与 D（去掉独立 exe）未做。

| 项 | 内容 |
|---|---|
| A 资源 | 新增 `proxy/helper/sp64helper.rc` + `.manifest` + `.ico`（项目图标，16/24/32/48/64/128/256，256 帧 PNG 编码）：VERSIONINFO（`CompanyName` Super Power、`OriginalName` sp64helper.exe、helper 独立版本 1.0.0.0）、`RT_MANIFEST` id 1（asInvoker + Win7~11 supportedOS）、`GROUP_ICON` id 1（Explorer 文件图标、任务栏与 helper 窗口图标，`LoadIconW(hInstance, 1)`，取不到回落 `IDI_APPLICATION`） |
| 构建 | `build_proxy.py` 5b 步用 `toolchain.find_rc()`（`SP64_RC` 可指定）编译 `.rc` 成 `.res` 并链入，链接后校验三种资源（`check_helper_resources`），结果进 `build-proxy.json` 的 `helper.resources` / `helper.file_version` |
| `.rc` 不 include | `rc.exe` 自身没有默认 include 目录，vendored 的 SDK 6.0A 头又要 `sal.h`，所以常量按名字写死、不进头文件：这一步只依赖一个工具，`.res` 在任一台机器上字节一致 |
| B 可复现 | 此前 5b 步自己起循环、用绝对 `/Fo` 编译两个 obj，构建目录名经 CodeView `S_OBJNAME` 进了 EXE，两次构建哈希必然不同；改为走 `compile_all`（`S_OBJNAME` 相对 `<out>/obj`，issue 0115 的既有机制）后，不同目录两次构建 `sp64helper.exe` 完全一致 |
| 验收 | `python -I sp64/proxy/tests/test_helper_build.py`：静态规则（.rc 不 include、.ico 尺寸与 32bpp、manifest asInvoker/supportedOS、构建接线）+ 两次构建哈希一致 + 三个导入 DLL；失败即失败 |
| 实测 | 655,872 字节（原 472,064，+184 KB 资源），sha256 `5d214ecaa61078544b337ba319bec9f73d91f1c54da227790c7dbe2867d19300`（两个不同输出目录一致），导入仍只有 `kernel32/user32/gdi32/shell32` |
| E 分发 | `release.ps1` 末尾打印 helper 的 sha256（原来只有 32/64 位 DLL）；玩家侧「把 `...\MODS\(1) CIV5MPDLL (v 69)\DLL\` 加进 360 信任区」、申诉模板、图标再生步骤写在 `proxy/helper/README.md` |

helper 版本号从此独立于模组版本：只有在 helper 本体真改动时才递增 `sp64helper.rc` 的 `FILEVERSION`，否则不重编、哈希与云信誉保持不变。

