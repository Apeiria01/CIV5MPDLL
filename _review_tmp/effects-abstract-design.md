# 特效规范化（EffectSpec）设计草案

日期：2026-12-03
状态：草案，待确认问题（见第 8 节）

## 1. 目标

把现在硬编码的特效（halo）和两个新需求统一成“数据驱动 + 通用渲染器”：

1. **晋升光效**：拥有指定晋升的单位，在大地图上模型周围持续播放环形光效（无需选中）；
   带 alpha 的 DDS 圆环资产 + JSON，环从脚底出现、扩张、在腰部收缩、到头顶消失，循环。
2. **光环范围**：拥有光环晋升（aura）的单位被选中时，显示其所有光环范围（多层不同颜色），
   受该光环影响的友军单位脚下显示同层同色的小圆环；纯 JSON（7 层颜色 + 高度），实心圆环、无贴图。
3. 现有 halo 改为同一种 spec 的第一个实现（type = halo/ring）。

## 2. 总体架构

```
DB 表（id / type / file / promotion）        ← 纯数据，DLL 侧 CvEffectInfo 读取
        │
        ▼
JSON 文件（每个 effect 一个文件）             ← EffectRegistry 解析、校验、缓存（x64 server 侧）
        │
        ▼
DLL 事件：单位获得/失去晋升、选中单位、光环成员变化  ← 只发“事实”，不发渲染指令
        │  （复用 render-events / SrvFeed，ticket 4932）
        ▼
x64 server：EffectManager（实例生命周期、位置解析、可见性/预算）
        │
        ▼
D3D11 渲染：EffectRenderer（按 type 分派：ring_wave / ground_aura / halo）
```

原则：

- **纯视觉**：不读写游戏状态，不影响 MP 同步；32 位模式（mode=off）静默 no-op。
- **DLL 只发事实**：效果参数、生命周期、颜色、高度全部来自 JSON；DLL 不感知渲染。
- **失败静默**：JSON 解析失败、贴图缺失、预算超限都只跳过并记日志，不影响游戏。
- **可热重载**（可选第二阶段）：改 JSON 后重发 `reload` 事件即可预览，不必重编。

## 3. 数据结构

### 3.1 DB 表（DLL 侧）

```sql
CREATE TABLE EffectPromotions (
  EffectID TEXT NOT NULL,
  Type TEXT NOT NULL,                -- ring_wave | ground_aura | halo
  File TEXT NOT NULL,                -- JSON 路径（相对 mod 目录）
  Trigger TEXT NOT NULL DEFAULT 'promotion',
  Promotion TEXT NOT NULL,           -- 绑定的晋升
  Layer INTEGER NOT NULL DEFAULT 0,  -- ground_aura 用：第几层
  Enabled INTEGER NOT NULL DEFAULT 1
);
```

DLL 新增 `CvEffectInfo`（Info 类）读取，和现有 Info 类同一套路；`CvPlayer`/`CvUnit::processPromotion`
处发“单位晋升变化”事件，带上 unit id 与当前绑定的 effect id 列表。

### 3.2 EffectSpec（JSON）

```json
{
  "schema": 1,
  "id": "promo_ring_violet",
  "type": "ring_wave",
  "attach": "unit",
  "visible": { "selectionRequired": false, "fog": "unit-visible", "enemy": true },
  "assets": { "texture": "Art/Effects/ring_violet.dds" },
  "params": {
    "color": [0.55, 0.2, 1.0, 0.9],
    "width": 0.35,
    "segments": 96,
    "loopMs": 2400,
    "cycle": [
      { "t": 0.0, "height": 0.0, "scale": 0.6, "alpha": 0.0 },
      { "t": 0.25, "height": 0.45, "scale": 1.6, "alpha": 1.0 },
      { "t": 0.7, "height": 1.0, "scale": 0.5, "alpha": 0.6 },
      { "t": 1.0, "height": 1.2, "scale": 0.2, "alpha": 0.0 }
    ]
  }
}
```

- `cycle`：关键帧（t 归一化 0–1），由渲染器插值；`height` 相对单位脚底（单位：模型高度比例，
  `1.0` = 模型高；也可选 world 单位，见问题 7）。
- `blend`：`additive` / `alpha`，默认 additive。

### 3.3 三个 type 的参数

| type | 额外参数 | 说明 |
|---|---|---|
| `ring_wave`（效果 1） | `texture`、`width`、`segments`、`cycle`、`blend` | 水平或面向相机的环形；按 cycle 从脚到头顶 |
| `ground_aura`（效果 2） | `layers[ { color, height, radius } ]`、`selectedOnly` | 选中时显示；每层一个贴地 annulus，高度可叠 |
| `halo`（现有） | 现有 `HaloParams`（radius/height/spriteSize/width） | 由 `ring_wave` 泛化或单独保留，做兼容 |

## 4. 事件与生命周期

- **晋升光效（常驻）**：DLL 在 `processPromotion`（或每回合初/单位创建时）对拥有晋升的单位发
  `EffectAttach(unitId, effectId)` / `EffectDetach`；server 侧维护“单位 → 活动实例”，每帧从单位
  世界坐标 + 高度解析位置；单位死亡、晋升移除、未可见时销毁/隐藏。
- **选中光环（临时）**：复用 proxy 的 selected-unit 记录（已有 `kKindSelectedUnit`），DLL 在选中变化时
  发 `AuraMembers` 事件（选中单位 id + 7 层颜色/高度/半径 + 受影响的友军列表）；server 只在选中期间
  绘制，取消选中即清除。成员列表由 DLL 用游戏内光环判定函数计算，保证与玩法一致。
- **可见性**：只画游戏本来就会画出来的单位（可见性来自 DLL 事件），迷雾/未探索不画。
- **32 位**：没有 server，事件通道无消费者，DLL 只做最小判断（无渲染依赖），不产生任何效果。

## 5. 渲染实现

- 复用 `64bit/server/src/extras/`（SceneExtras 生命周期、开关、失败静默）与 `render/src/effects/`。
- `ring_wave`：程序化 annulus 网格（u 内→外，v 角度）；贴图只在需要时采样；blend 可配；
  深度测试默认“不写深度”，按 `visible.depth` 决定是否被地形/单位遮挡。
- `ground_aura`：贴地 annulus（无贴图，纯色 + 可选透明度），按 `layers[].height` 抬高避免 z-fighting；
  绘制顺序：低层 → 高层；每层颜色从 JSON。
- 友军小环：同 `ground_aura` 的简化环（固定宽度/半径，颜色 = 所属层），数量受预算控制。
- 性能：同屏实例上限、距离裁剪、低配开关（`VP64Options.ini` 的 `[Extras]` 下新增 id）。
- 位置/朝向：单位世界坐标 + 单位 scale；高度用 `height` 字段 × 单位模型高度估算（是否需要读
  ArtDefine 见问题 7）。

## 6. 改动文件（预估）

- DLL：`CvEffectInfo`（新 Info 类）、`CvGameCoreDLL_Expansion2` 的 Unit/Player 事件、Lua 可选绑定。
- 64bit/server：`srv_extras.*` 扩展为 EffectManager；新 `srv_effect_registry.*`（JSON 解析）；
  `srv_extra_sp_halo.*` 改为 `ring_wave` 实现之一。
- 64bit/render：`effects/effect_routes.*` 加事件路由；新 `effects/ring_wave.*`、`effects/ground_aura.*`。
- proxy：selected-unit 记录已有，补 `AuraMembers` 记录 kind。
- 数据：`(1) CIV5MPDLL/DB/*.sql` 新表；`Art/Effects/*.dds`、`Art/Effects/*.json`；modinfo 登记。

## 7. 分阶段

1. **M1**（验证链路）：`EffectSpec` 结构 + `ring_wave` 渲染器 + halo 改造成第一个 spec；
   DLL 事件 → server → 渲染，跑通一条链（先用现有 halo 参数）。
2. **M2**（效果 1）：DDS 贴图、cycle 关键帧、晋升绑定、可见性/循环；调参。
3. **M3**（效果 2）：ground_aura 多层、选中触发、友军小环、AuraMembers 事件。
4. **M4**：JSON 热重载、DB 表接入、开关/预算、MP 回归、文档。

## 8. 待确认问题（回答“按默认”即可）

1. 效果 1 的圆环朝向：水平圆环从脚往上升（默认），还是面向相机的竖直环？是否锥形？
2. 效果 1 可见性：所有玩家都看到（默认，联机一致）、仅盟友、还是仅自己？迷雾中隐藏？
3. 效果 1 循环：默认总时长 2.4 s、无缝循环；是否需要“随机相位”（避免同步闪烁）？
4. 效果 1 贴图：加色 blend（默认）还是普通 alpha？环宽/内径比例？DDS 尺寸？
5. 效果 1 晋升：具体晋升 ID 是什么？是“拥有即常驻”，还是有触发条件/冷却？
6. 效果 2 半径来源：来自晋升 DB 数值（默认），还是 JSON 写死？7 层是否对应 7 个晋升？
7. 效果 2 高度单位：JSON 里是“世界单位”（默认按模型高度比例）还是绝对高度？层高如何排序？
8. 效果 2 显示范围：只显示选中单位自己的光环（默认），还是盟友的也显示？多选如何叠加？
9. 友军小环：同处多层时画多个环（默认）还是只画最高层？小环需要随单位移动吗？
10. 效果 2 深度：光环贴地、受地形遮挡（默认），还是需要穿山可见（X 光式）？
11. 两个效果是否都只在 64 位生效（默认，32 位静默），还是 32 位要回退到原版特效？
12. 资产目录/命名：默认 `Art/Effects/<effectId>.json` + `<effectId>.dds`，effect id 前缀 `SP_`？
13. 性能预算：默认同屏最多 64 个 ring 实例、7×64 个光环小环；低配加开关？

## 9. 已确认（2026-12-03）

- 效果 1：水平圆环从脚往上升（问题 1 默认）。
- 效果 1 可见性：和单位模型一致——有视野就能看到（问题 2；只有单位本身可见时才画）。
- 效果 1 循环：3 s，无随机相位（问题 3）。
- 效果 1 颜色：写在 JSON 的 `params.color`（`[r, g, b, a]`）；DDS 用白色/灰度 + alpha 边缘，
  由 JSON 染色，同一张环可以复用于不同颜色。`params.blend` 仍可配（默认 additive）。
## 10. 补充确认（2026-12-03）

效果 1：
- 贴图：256×256 DDS，外径 240 / 内径 200（单位像素，渲染时由 JSON 缩放）；DDS 可带颜色，
  与 JSON 的 `color` 相乘（推荐 DDS 用白色/灰度 + alpha，同一张可染色复用）。
- 晋升：势如破竹、玄甲军的独特晋升；拥有即常驻显示（用于标识精英单位）。
- 3 s 循环、无随机相位、水平圆环从脚往上升、与单位模型同一可见性（有视野才画）。

效果 2：
- 最多 7 层光环，超过忽略；每层半径来自晋升的 DB 数值（默认）。
- 层高：7 层均分“脚底 → 模型腰部”，高度按模型高度比例。
- 只显示当前选中单位自己的光环（文明5 鼠标一次只能选一个单位；与 halo 一致）；
  后续可能改为“点按钮才显示”，先留开关接口。
- 同处多层时画多个小环；受光环加成的友军，小环画在该单位模型脚下。
- 贴地、受地形遮挡。

通用：
- 仅在 64 位生效；id 为自增数字，type 为文字标定（可加 SP_ 前缀）。
- 性能预算按默认（64 个光效实例、7×64 个光环小环，低配可关）。

## 11. 剩余待定（给出默认，除非反对）

1. 效果 2 的“层 ↔ 晋升”顺序：默认按光环半径从小到大 = 第 1 层（脚底）到第 7 层（腰）；
   若两个榜样范围相同，按晋升定义顺序。
2. 效果 2 小环尺寸：默认半径 = 该层光环半径的 6%，环宽 = 半径的 15%，高度与所在层一致。
3. 效果 1 的两个晋升：默认各自一个 effect（颜色可不同），贴图/参数可共用。
4. 效果 2 的“按钮才显示”：默认先做“选中即显示”，数据层预留 `visible.selectedOnly` 与后续按钮开关。