# sp64 去 VP64 命名方案

目标：把 `sp64/` 里残留的 `VP64`/`vp64` 命名换成 SP 自己的名字，同时不破坏现有用户配置与部署。
分四批做，每批都要跑 `build_sp64.cmd` + headless 验证；涉及部署目录/共享内存的批次还要真实进一局。

## 已完成（2026-12-04）

| 旧 | 新 | 状态 |
|---|---|---|
| `vp64_options.h/.cpp` | `sp64_options.h/.cpp` | ✅（82 处引用） |
| `vp64helper.cpp/.exe` | `sp64helper.cpp/.exe` | ✅（server 回退旧名） |
| `vpproxy.ini` | `sp64proxy.ini` | ✅（代理/helper 回退旧名） |
| `Vp64Opt` | `Sp64Opt` | ✅（420 行 / 70 文件） |
| `VP64_*` 宏/环境变量 | `SP64_*` | ✅（83 文件，含根源码 `VP64RenderEvents.h`） |
| `VP64Options.ini` | `SP64Options.ini` | ✅（回退旧文件与旧 `VP64_OPTIONS`） |

## 剩余

### 第 3 批剩余：运行时目录 / 共享内存（高风险，必须成套）

- 部署目录 `VP64\` → `SP64\`：代理里有硬编码假设，改目录名必须重编 **proxy + composite + server**（复合器按 `VP64Shell_<pid>` 共享内存名找段）；
- 共享内存 `VP64Shell_<pid>` → `SP64Shell_<pid>`：proxy、server、composite 三处同时改，否则互相找不到；
- 验证：构建 + 部署 + 真实进游戏（读档、开档、领袖画面、拖动镜头）+ 检查 `Logs\SP64\`。

### 第 4 批剩余：文档与用户可见文本

- `VP64\` 路径、`VP64Shell_`、`Logs\SP64\` 的文本/日志前缀、帮助文本、弹窗文案、部署文档。

## 兼容底线

1. 用户已有的 `VP64Options.ini`、`vpproxy.ini`、`Logs\SP64\` 不能直接失效：先读新名，再回退旧名。
2. `VP64\` 目录名改动必须三件套一起重编，不能只换一边。
3. 每批独立提交，任何一批失败都能单独回滚。
