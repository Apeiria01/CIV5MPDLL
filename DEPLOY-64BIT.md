# CIV5MPDLL 64 位补丁 · 部署清单

> 版本 v68（2026-12-01）。适用：文明五 Steam 版（含 BNW），单机 / 联机均可。
> 安装包 = 模组文件夹 `(1) CIV5MPDLL (v 68)`（含 `DLL\` 与 `DLL\VP64\`）。

---

## 0. 前提

- 文明五已装好、能正常进游戏（Steam 支持 1.0.3.279）。
- 你拿到了完整的模组文件夹，里面 **必须有** 这些：

```
(1) CIV5MPDLL (v 68)\
  (1) CIV5MPDLL.modinfo
  ART\  DB\  LUA\  MAPS\  UI\
  DLL\
    CvGameCore_Expansion2.dll             ← 代理（不是游戏 DLL，约 2.6 MB）
    shell_composite.dll / .ini / .sha256 ← 合成器 + 校验清单
    vp64helper.exe                       ← 开关工具
    vpproxy.ini                          ← 配置（别手改）
    CvGameCore_Expansion2_x86.openfires.dll   ← 32 位游戏核心（约 9.3 MB）
    VP64\
      server.exe                          ← 64 位服务端（约 11 MB）
      CvGameCore_Expansion2_x64.dll       ← 64 位游戏核心（约 9.7 MB）
      CvGameDatabase_x64.dll / CvLocalization_x64.dll / lua51_x64.dll
      purity.tsv                          ← 必须和上面的 x64 DLL 成对
```

缺任何一个都跑不起来（代理会拒绝启动并写错误报告）。

---

## 1. 安装

1. 完全退出文明五（右键任务栏图标确认进程没了）。
2. 把 `(1) CIV5MPDLL (v 68)` 整个文件夹放到：
   ```
   文档\My Games\Sid Meier's Civilization 5\MODS\
   ```
   如果同名旧文件夹已存在，**先删掉旧的再放**（不要直接覆盖混用）。
3. **清一次缓存**（换过数据库/DLL 必须清）：删除
   `...\Sid Meier's Civilization 5\cache\` 和 `ModUserData\` **里面的全部内容**，保留这两个文件夹本身。

---

## 2. 启用模组

1. 启动游戏 → 「单机游戏」→「模组」。
2. 勾选 `(1) CIV5MPDLL`（以及要一起用的其它模组），点 **下一步/确定**。
3. 游戏会提示需要重新加载 → 让它重载。
4. 之后从这个「模组」入口进单机/多人，才会加载本模组。

---

## 3. 切换 32 位 / 64 位（唯一正确的方式）

在 `...\MODS\(1) CIV5MPDLL (v 68)\DLL\` 里打开命令行：

```cmd
vp64helper.exe on      :: 开启 64 位补丁
vp64helper.exe off     :: 关回 32 位（原版效果）
```

- **必须先完全退出游戏**，回到桌面再切；在游戏里切无效甚至崩。
- 它只改两个文件：`config.ini`（6 个图形项）和 `VP64Options.ini`（ServerRenderer）。
- **不要手改 `vpproxy.ini`**：手改会漏掉上面那两个文件，导致 64 位模式缺项或直接退出。
- 切换后 `vpproxy.ini` 里 `mode=off`（32 位）/ `mode=on`（64 位），可以拿来确认。

---

## 4. 启动与验证「真的生效了」

启动游戏（Steam 里选 DX11 或 DX9 都行），进到主菜单/读档后看日志：

- **32 位模式**：`文档\My Games\Sid Meier's Civilization 5\Logs\VP64\vpproxy.log`
  应出现类似一行：
  ```
  boot: mode=off: the original 32-bit DLL ...CvGameCore_Expansion2_x86.openfires.dll loaded at ...; its DllGetGameContext returned ...
  ```
- **64 位模式**：`Logs\VP64\run\` 里**最新那个文件夹**的 `vpproxy.log`
  应出现：
  ```
  boot: ini ...: mode=on
  boot: done in ... ms; DllGetGameContext returns the context wrapper ...
  ```
  并且读档时能看到 `SaveBody: stream ...: save ...`、`StreamRead: ... wants 262144` 这类行。

只要看到对应那几行，就说明补丁在工作。

---

## 5. 存档注意（很重要）

- 这一版的存档格式是**开源 FireWorks 桩**，和 **2026-11-30 之前的旧版存档不通用**：
  拿旧档直接读会在读档时闪退（`CvUnit::read` 一带）。
- 想玩旧档：先把 `vpproxy.ini` 里的 `fallback_dll` 换回旧版 DLL（如果你手里有 `CvGameCore_Expansion2_x86.clang.dll`），
  或者用旧版模组把档另存转换——总之**别用本版直接读旧档**。
- 32 位 ↔ 64 位之间**可以互读**（这就是这个补丁的意义）：32 位存的档，切 64 位能读；反过来也行。
- 判定标准不是「没崩」：读完存档要能进世界，回合、城市、单位、AI 都正常。

---

## 6. 出问题了看这里

| 现象 | 去哪看 |
|---|---|
| 进游戏就退出、弹错误窗 | `Documents\...\Sid Meier's Civilization 5\VP64\reports\<时间>\report.txt`（代理写的，含 `stage`/`code`） |
| 游戏闪退（无弹窗） | 游戏目录 `crashlogs\CvMiniDump_*.dmp` |
| 64 位模式没生效 | `Logs\VP64\run\<最新>\vpproxy.log` |
| 模组列表里看不到 | 确认文件夹在 `MODS\` 下、`.modinfo` 存在、路径没有中文用户名问题 |

发问题求助时，把 **`VP64\reports\<时间>` 整个文件夹** + `Logs\VP64` 下对应日志一起发，基本一眼能定位。

---

## 7. 常见坑速查

1. **在游戏运行时切换** → 无效/崩。必须完全退出。
2. **手改 `vpproxy.ini`** → 漏 `config.ini`/`VP64Options.ini` 的键。只用 `vp64helper.exe`。
3. **覆盖安装**（把新 DLL 拷进旧文件夹）→ 旧文件残留。整目录替换。
4. **`VP64\purity.tsv` 和 `VP64\CvGameCore_Expansion2_x64.dll` 被换成一个新一个旧** → 不会崩，但 64 位会少一些加速；要换就两个一起换。
5. **首次运行没清缓存** → 数据库/本地化缓存不一致，可能报错或技能/单位缺失。
6. **32 位模式下 64 位的 `server.exe` 不该在跑**：正常时任务管理器里没有它会话；有的话说明 `mode` 没切干净，重新 `off` 一次。

---

## 附：给「发布者」的一句话

自己从源码出包：`git clone -b V11dev-x64 https://github.com/YANYVDU/CIV5MPDLL` →
解压 Release 里的 `MPDLL-vp64-plugin-*.zip`（64 位运行时）→
`release.cmd -Pack -PluginSource <解压目录>`。
kit 里 `x64 DLL + purity.tsv` 已配好，不编 64 位就加 `-SkipX64`。
