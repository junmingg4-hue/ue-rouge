# M5.5 流派设计 · ARCH_02 惊雷使

> 状态：**设计 v2.1 已接入（2026-12-23 19:40，选 2 号「惊雷使」可玩，22/22 自动化测试通过）**。实装记录与验收见文末「接入与验收」。设计规则遵循 [v1.2](M5.5-技能与成长规则-v1.2.md) 与 [共同创作手册](../共同创作-技能设计与接入手册.md)，格式对照 [回炉者](M5.5-示范流派-回炉者.md) 与 [疾风剑豪](ARCH_01.md)。
> 数值均为按当前占位（手枪 25、弹匣 12、换弹 1.3s、开火间隔 0.25s、玩家 100 血、敌人 50 血、接触伤害 8/秒）推算的试玩起点。
> **v2 修订（15:07）**：① 雷殛**去掉整层回档**，改为自身受罚（麻痹 + 自伤 + 过载清零 + 余悸）；② 本流派**不再用小刀**：小刀不叠电荷、不引爆，流派只靠手枪 + 三个雷电主动运转；原 `WS_KNIFE 引雷刀` 删除，武器改造只留手枪的 `WS_PISTOL 蓄雷弹`。
> **v2.1 修订（19:15，仅修口径，不改技能数量/定位）**：① 补齐歧义——弹射基数与衰减公式、多点雷击的「快照→结算」顺序、「雷击 vs 派生雷伤」边界、过载增伤按 20 点阶跃；② 过载直接存 `Run.RiskValue`（复用风险线 UI / 商店 / 警告），不另开平行字段；③ 补漏列：`ThunderShopVent=35`、`ThunderRodStormBonusPct`、`ThunderGroundRadius/Targets3`、`ThunderDrainRadius/Targets3`、`ThunderRingChainRangeUp`、`ThunderExtExtraBounce`；④ `WS_GUARD` 与 ARCH_01 回风 重名，静电回击改用 **`WS_THUNDER_GUARD`**；⑤ 按实际代码更正接入注意：`HandleRiskTick` 会给非 `RISK_03` 风险线**每秒涨风险并致命即死/回档**，必须为 `RISK_02` 开口子；商店降温 35 不能借用 `RiskMitigationAmount=25`。

## 一句话

**手枪给敌人挂「电荷」，再用落雷（引雷 / 雷环 / 万雷）把它引爆成「感电」，电弧在带电的敌人之间连锁，把一整片一起电成焦炭。** 专属资源「过载」长在玩家自己身上：越敢引雷，雷越猛，也越接近「雷殛」——70 起身上噼啪冒电弧，满 100 被自己的雷劈中：麻痹 2 秒、自伤 20、过载清零并进入 8 秒「余悸」（**不回档**，战斗继续）。

## 目标与边界

- **事实**：占用流派槽 `ARCH_02`（`DT_Archetype` 显示名接入时改为「惊雷使」）。带致命风险线 `RISK_02 雷殛`（新增 `DT_RiskLine` 行 + 商店缓解品 `SHOP_RISK_02` + 外援版 `WS_OVERLOAD_EXT`）。
- **不碰小刀**：流派内任何技能都不读写小刀命中；小刀仍可按通用规则近战（普通物理伤害、可吃通用/别派的小刀改造），但对本流派只是普通武器。
- **设计假设**：循环是「手枪叠电 → 落雷引爆 → 连锁 → 过载换增伤」。**电荷**是敌人身上的层数（不是玩家资源），**过载**才是玩家风险值，两者分开显示。
- **与 v1.2 的偏离**：v1.2 的致命风险默认「达致命阈值 → 风险失控 → 回档」；本流派按用户要求把致命代价改为**自身受罚**（不回档）。`GrantsLethalRisk` 仍为 True，风险线激活、双线互斥、商店缓解品与外援过滤照旧走公共系统；**但公共层的致命分支必须按风险线分流**（见「接入与验收」第 2 条）。
- **待核实**：连锁清屏强度、过载增长与泄放节奏、雷殛惩罚是否肉疼但不劝退、25 秒万雷 2 级全屏落雷是否过强。

## 战斗体验

| 阶段 | 玩家在做什么 | 观察点 |
| --- | --- | --- |
| 开局 | 拿「引雷」：手枪点射挂电荷，按 Q 对带电目标落雷引爆；对没电的目标 Q 只砸伤害并 +1 层 | 只有启动技能也能打：手枪叠 1 层 → Q 引爆；一次只串一个目标 |
| 第一对联动 | 手枪 3 发叠 3 层 → Q 引爆并弹射到旁边带电的敌人；或拿「雷环」一次引爆一圈 | 「枪挂电、雷引爆」稳定可重复；感电数字与电弧弹跳肉眼可见 |
| 成型 | 「蓄雷弹」「连锁导体」「散雷」叠起来，一发雷串一片；拿到「引雷入体」后雷伤随过载上升 | 一雷串多只、击杀散雷接力；HUD 过载逼近 70，需要安排换弹/击杀泄压 |
| 混搭 | 拿通用补生存，或带别派的小刀技能；别派技能照常挥刀 | 混搭技能不读写电荷与过载；本流派不因小刀命中产生任何收益或风险 |

## 专属机制：电荷与感电（不占风险）

### 电荷（敌人身上，0–3 层）

- **归属**：仅 ARCH_02 技能读写；通用技能不碰；**小刀命中不产生电荷**。
- **获取**：手枪命中 +1 层（每次命中只叠 1；`WS_PISTOL 蓄雷弹` 下 +2，或换弹后首发满 3）；`引雷` 命中**未带电**目标 +1 层；`雷环` 给范围内未带电敌人 +1 层；`万雷` 2 级给未带电敌人落小雷并 +1 层。每名敌人独立，**至多 3 层**。
- **持续**：6 秒，每叠一层刷新；过期或被引爆清空。
- **本身效果**：无直接增伤，只是「能被雷引爆」的引信。

### 雷击 与 派生雷伤（v2.1 明确边界）

| 类别 | 包含 | 命中带电敌人时 | 命中未带电敌人时 |
| --- | --- | --- | --- |
| **雷击**（触发源） | `引雷` 主雷、`雷环` 主放电、`万雷` 每道主雷、`散雷` 小雷、`静电回击` 放电 | **触发感电引爆** | 按技能文本：+1 层（引雷 / 雷环 / 万雷 2 级小雷 / 散雷 / 静电回击 3 级补救） |
| **派生雷伤** | 感电引爆「每层追加伤害」及「弹射」；`引雷` 2/3 级额外小雷；`雷环` 3 级雷球；被这些击杀后触发的 `散雷` 小雷另算一次雷击 | **不引爆、不再叠层**（`引雷` 2 级小雷自带的 +1 层仍生效） | 同左 |

- 派生雷伤一律 `Derived=true`：不计入手枪命中类计数与叠层，不派生新的雷击、引爆、弹射、散雷或静电引流击杀（只认触发源本身的直接击杀）。
- `散雷`、`静电回击` 自身是独立雷击：`散雷` 命中带电目标可以引爆（其产生的弹射属该次感电事件的派生雷伤）；`静电回击` 每次受击至多触发一次，每个被放电的带电敌人各算一次引爆。

### 感电引爆（基础规则）

- **触发源**：任何**雷击**命中带电敌人时触发。**手枪命中只叠层，不引爆**。
- **结算**：
  1. 消耗目标全部电荷（N 层），追加**手枪伤害 20% × N** 的雷伤（25 时每层 5）；本次引爆的**基数** B = 该追加伤害总和（3 层 B = 15）。
  2. 对范围内**至多 1 名其他带电敌人**弹射一次：第 1 段伤害 = B × **衰减率**（基础 0.50，`WS_CHAIN` 2 级 0.75）；弹射**不消耗**被弹射者的电荷。
- **弹射搜索范围**：默认 `ThunderChainRange=250`（以弹射源为圆心）；`雷环` 2 级把本技能的弹射范围升到 300；`引雷` 2 级额外小雷的 150 半径是**另一件事**（见技能表），不参与链式衰减。
- **连锁段**（`WS_CHAIN` 1 级）：从被弹射目标再向 250 内找 1 名「带电且本次感电事件未被弹射过」的敌人，伤害 = 上一段 × 衰减率（第 2 段起 = B × D²）。总段数上限 = 1 + 连锁 1 + 外援 1，**不成环**。
- **去重**：同一感电事件里每名敌人至多被弹射一次；弹射命中不触发二次引爆；每次触发源对同一目标至多一次引爆。
- **多点雷击的顺序（雷环 / 万雷）**：同一技能同时对多名敌人生效时，先 **快照** 所有被雷击命中的敌人命中前的电荷：带电者登记引爆并清空电荷，未带电者按文本 +1 层；**全部清空完成后** 再结算追加伤害与弹射，弹射目标只从此刻仍带电、且未被本次事件弹射过的敌人里选。因此被同一发雷环/万雷同时引爆的敌人**不会**互相弹射。

### 过载（玩家身上，风险值 0–100，仅 `WS_OVERLOAD 引雷入体` 持有后启用）

- **存储**：过载 = `FRougeRun::RiskValue`（`RISK_02` 激活时初始 0），不另设 `ThunderOverload`；`IsRiskWarning()`（≥70）、`IsRiskFatal()`（≥100）、商店缓解品、`RougeRisk` 调试与 HUD 警告全部复用现有风险线逻辑。
- **激活**：首次取得 `WS_OVERLOAD 引雷入体`（`GrantsLethalRisk=True`）即激活 `RISK_02 雷殛`，初始过载 0。未取得前，落雷与感电照常发生，但不产生过载，也吃不到过载增伤。
- **增长**（持有引雷入体时）：`引雷` 每道雷 +6；`雷环` +12；`万雷` 每道雷 +4（每次至多 +20）；每次「感电引爆」+4（弹射命中不另计）。`引雷` 2/3 级附带的小雷、`雷环` 3 级雷球、`散雷` 小雷**不另计过载**（散雷小雷引爆带电者时按引爆 +4 计）。
- **衰减**：脱战 4 秒后每秒 -10（随核心件提供的基础控温）。脱战 = 连续 4 秒未开火、未受击、未造成伤害。
- **增伤（阶跃）**：档位 = `floor(过载 / 20)`（0–5 档，满 100 为 5 档）；每档使所有**雷伤**（雷击与派生雷伤一视同仁）提高 +8%（1 级）/+12%（2 级）；即 100 时 +40% / +60%，70 时 3 档 +24% / +36%。余悸期间强制 0 档。
- **警戒（≥70）**：HUD 刻度变红、角色冒电弧粒子、音效变调、枪口带电；无惩罚，仅提醒。
- **致命（达 100）——雷殛（不整层回档）**：
  1. 立即对自身落雷：**麻痹 2 秒**（不能移动、开火、放技能；受击仍结算，可被打死），受到 **20 点自伤**（若因此生命归零，走常规玩家死亡流程：有重生次数则消耗重生并回到本层起点，否则本局失败——这是死亡流程，不是风险回档）；
  2. **过载清零**；
  3. 进入 **「余悸」8 秒**：期间不再累积过载，过载增伤失效（0 档），麻痹结束后可正常行动战斗；
  4. 玩家留在本层继续战斗，**不扣重生次数、不回档**。
- **处理顺序**（每次过载变动）：① 累计本次增量（含 2 级 `-15%` 增长削减）→ ② 应用泄放类效果（接地线/静电引流/商店品，按各自冷却）→ ③ 判定避雷针（见下）→ ④ 判定是否 ≥100 触发雷殛。余悸期间跳过 ①（增量为 0），②③④ 仍生效。

### 避雷针（`WS_ROD`）判定

- 触发条件：**一次过载变动结算完成后**（已完成泄放），值 **≥95** 且本层未用过避雷针且已持有 `WS_ROD`。
- 效果：一次性把过载压回 50 / 40 / 30，并 4 / 5 / 6 秒内过载不再增长（增长被吸收，不提前累积）；整层限一次。
- 重置：进入新一层、或回档至本层起点时恢复可用（对齐回炉者安全阀）。
- 3 级附加：触发后获得「下一次 `万雷` 不增加过载、雷伤 ×1.5」的一次性增益；未使用前一直保留，使用后清除。

## 已填技能表（12 行）

全部固定占 1 格、最高 3 级。「常 / 首 / 保」= 普通池 / 主导首位 / 专属保底资格。三个主动占满 Q/F/G（快捷栏只有 3 个键），控温与保命全部做成被动。

| ID / 名称 / 类别 | 1 级 | 2 级 | 3 级 | 前置 / 池与特别约束 |
| --- | --- | --- | --- | --- |
| `SKILL_02_00` 引雷 / 主动（启动，Q） | 冷却 6 秒。对 1200 内瞄准方向最近且无遮挡的敌人落雷：造成手枪伤害 60%（15）；已带电则触发感电引爆，未带电则 +1 层。无合法目标不消耗冷却 | 伤害 80%（20）；主雷落点 150 内另一名敌人（优先未带电，无则带电）受一道 50% 的**派生小雷**并 +1 层电荷（小雷不引爆） | 伤害 100%（25）；若主雷命中目标引爆前为 3 层，额外向 200 内所有其他带电敌人各弹射一道 50% 的**派生小雷**（不引爆、不叠层、不另计过载） | 默认启动。普通解锁否，持有时可升级且可在首位出现，保底否 |
| `SKILL_02_01` 雷环 / 主动（F） | 冷却 12 秒。自身 350 半径放电：范围内所有敌人受手枪伤害 80%（20）；带电者触发感电引爆（每层追加并各自弹射），未带电者 +1 层电荷 | 半径 450、基础伤害 100%（25）；本技能弹射范围 250→300 | 被雷环直接击杀的带电敌人爆成雷球：对 200 内其他敌人再放电 50% **派生雷伤**（不引爆、不叠层；每名死者对每名敌人至多一次，多名死者可叠加） | 常/首/保。前置 `SKILL_02_00` |
| `SKILL_02_02` 万雷 / 主动（G） | 冷却 25 秒。对场上所有带电敌人各落一道主雷：手枪伤害 90%（22），每道雷独立触发感电引爆（多点同发按快照顺序，见上） | 伤害 110%（28）；对场上所有未带电敌人也各落一道 40% 小雷并 +1 层电荷（小雷不引爆，因目标未带电） | 万雷每击杀一名带电敌人，返还 1.5 秒冷却（每次至多 6 秒） | 常/首/保。前置 `SKILL_02_00\|SKILL_02_01` |
| `WS_PISTOL` 蓄雷弹 / 被动（**手枪改造**） | 手枪命中电荷 +1（即命中 +2 层） | 命中前目标已有 3 层电荷时，本次手枪伤害 +20% | 换弹后首发命中直接把目标电荷叠至 3 层（随后恢复普通 +2） | 常/首，保否。关联手枪命中与换弹完成。单次命中只有一次叠层结果。**本流派唯一武器改造** |
| `WS_CHAIN` 连锁导体 / 被动 | 感电弹射可再链 1 段：从被弹射目标向 250 内找另一名带电且本次事件未被弹射过的敌人，伤害 = 上一段 × 衰减率 | 所有弹射衰减率 0.50→0.75（含连锁段，按上一段连续相乘） | 被弹射命中的敌人 +1 层电荷（不超过 3；引爆命中前已快照，不改变本次是否带电） | 常/首/保。前置 `SKILL_02_00`。每名敌人每次感电事件至多被弹射一次，总段数 = 1 + 连锁 1 + 外援 1，不成环 |
| `WS_SCATTER` 散雷 / 被动 | 亲手击杀带电敌人时，向 200 内最近 1 名敌人落一道小雷（手枪伤害 40%）并 +1 层电荷；小雷是独立雷击，命中带电者可引爆 | 伤害 60%、至多 2 名 | 被散雷击杀的敌人同样触发散雷（每次击杀事件至多再触发 1 次，不递归） | 常/首/保。前置 `SKILL_02_00`。只认手枪直击与技能直接击杀；派生击杀不触发 |
| `WS_THUNDER_GUARD` 静电回击 / 被动 | 受击时对 250 内所有带电敌人放电：每名受手枪伤害 30% 的雷击并触发感电引爆，冷却 4 秒 | 伤害 50%、冷却 3 秒 | 受击时若 300 内没有带电敌人，改为给最近敌人 +1 层电荷并使其停顿 0.3 秒（仍占本次受击冷却） | 常/首/保。无前置。每次受击至多触发一次 |
| `WS_OVERLOAD` 引雷入体 / 被动（**致命**） | **激活 `RISK_02 雷殛`**。按上文规则增长/衰减过载；过载每满 20 点使雷伤 +8%（阶跃，满 100 为 +40%）；脱战 4 秒后每秒 -10 | 每档 +12%（满 100 +60%）；所有过载增长 ×0.85 | 过载从警戒（≥70）泄放回安全区（<70）后，获得一次「下一次 `引雷` 不增加过载且雷伤 ×1.5」（保留到用掉；余悸期间不消耗） | 常/首/保。前置 `SKILL_02_00\|SKILL_02_01`。`ExclusiveGroup=THUNDER_OVERLOAD`，与外援互斥 |
| `WS_OVERLOAD_EXT` 余电瓶 / 被动（外援） | 已有**其他**致命风险线时可选。不读写过载：8 秒冷却就绪后，下一次雷击的雷伤 ×1.6；若该次雷击触发了感电引爆，则该次弹射额外多弹 1 个合法目标（同一衰减） | 冷却 6 秒 | 强化命中的弹射目标停顿 0.5 秒 | 常/首，保否。`IsExternalVersion=True`、`RequiredRiskArchetype=Other`、`ExclusiveGroup=THUNDER_OVERLOAD`。源流派仍为 ARCH_02，不随主导转换 |
| `WS_GROUND` 接地线 / 被动（控温） | 完整换弹泄放过载 15 点，内部冷却 6 秒；取消换弹不计 | 泄放 25 点 | 泄放时给 200 内至多 2 名可见敌人各 +1 层电荷 | 常/首/保。`RequiredRiskArchetype=ARCH_02` |
| `WS_DRAIN` 静电引流 / 被动（控温） | 击杀带电敌人泄放过载 5 点（内部冷却 1 秒） | 泄放 8 点 | 泄放 10 点，并给 200 内至多 1 名未带电敌人 +1 层电荷 | 常/首/保。`RequiredRiskArchetype=ARCH_02`。只认亲手击杀（手枪直击/技能直接击杀） |
| `WS_ROD` 避雷针 / 被动（保命） | 一次过载结算后 ≥95 时一次性引雷入地：降至 50 并 4 秒内过载不再增长；整层一次 | 降至 40、5 秒 | 降至 30、6 秒，且下一次 `万雷` 不增加过载、雷伤 ×1.5（保留到用掉） | 常/首/保。`RequiredRiskArchetype=ARCH_02`。属本流派风险控制件，不是通用无敌；新层/回档恢复可用 |

### 结算口径

- **叠层与引爆顺序**：手枪命中先判定增伤（按命中前层数），再叠层（上限 3）；本次手枪命中不引爆。雷击命中时读取命中前电荷 → 引爆并清空 → 未带电按文本 +1 层。同一次雷击对同一目标只判定一次。
- **多点同发**：同一事件里的多目标雷击（雷环、万雷）先整体快照（登记引爆/清空、未带电 +1），再统一结算追加伤害与弹射；弹射目标只从快照后仍带电者中选。
- **雷伤口径**：所有「手枪伤害 X%」按当时手枪伤害结算（基础 25 × 手枪武器改造 +10%/级 × 词条/通用加成 × (1+过载档位增伤) × 一次性强化（引雷入体 3 级 ×1.5 / 避雷针 3 级万雷 ×1.5 / 余电瓶 ×1.6））。剑豪剑意/太刀、回炉者热标记均不参与本流派结算，反之亦然。一次性强化同时生效时相乘。
- **雷殛**：不整层回档；自伤把生命打到 0 走常规死亡流程；「余悸」期间过载锁定 0 且 0 档增伤，结束后恢复累积。
- **冷却返还**：`万雷` 击杀返还每次至多 6 秒、不低于 0；返还在该次万雷全部结算完后生效。
- **避雷针与雷殛互斥**：持有 `WS_ROD` 且本层未用时，≥95 必先触发避雷针，不会同时触发雷殛；避雷针已用后才可能雷殛。

## 数值占位（计划新增 `DT_GreyboxTuning` 的 `Thunder*` 列）

| 组 | 列名与默认值 |
| --- | --- |
| 电荷与引爆 | `ThunderChargeMax=3`（整数），`ThunderChargeDuration=6`，`ThunderPistolCharge=1`（整数），`ThunderDetonatePerStackPct=0.20`，`ThunderChainRange=250`，`ThunderChainCount=1`（整数），`ThunderChainDecay=0.50` |
| 引雷 `SKILL_02_00` | `ThunderStrikeDamagePct=0.60`，`ThunderStrikeDamagePctUp=0.80`，`ThunderStrikeDamagePctMax=1.00`，`ThunderStrikeRange=1200`，`ThunderStrikeCooldown=6`，`ThunderStrikeSplashRadius=150`，`ThunderStrikeSplashPct=0.50`，`ThunderStrikeFullSplashRadius=200`，`ThunderStrikeFullSplashPct=0.50` |
| 雷环 `SKILL_02_01` | `ThunderRingRadius=350`，`ThunderRingRadiusUp=450`，`ThunderRingDamagePct=0.80`，`ThunderRingDamagePctUp=1.00`，`ThunderRingCooldown=12`，`ThunderRingOrbRadius=200`，`ThunderRingOrbPct=0.50`，`ThunderRingChainRangeUp=300` |
| 万雷 `SKILL_02_02` | `ThunderStormDamagePct=0.90`，`ThunderStormDamagePctUp=1.10`，`ThunderStormCooldown=25`，`ThunderStormWeakPct=0.40`，`ThunderStormKillRefund=1.5`，`ThunderStormRefundCap=6.0` |
| 蓄雷弹 / 连锁 / 散雷 / 回击 | `ThunderPistolExtraStack=1`（整数），`ThunderPistolMarkedBonusPct=0.20`，`ThunderPistolReloadFullStack=3`（整数）；`ThunderChainExtraLink=1`（整数），`ThunderChainDecayUp=0.75`；`ThunderScatterRadius=200`，`ThunderScatterPct1=0.40`，`ThunderScatterPct2=0.60`，`ThunderScatterTargets2=2`（整数）；`ThunderGuardRadius=250`，`ThunderGuardPct1=0.30`，`ThunderGuardPct2=0.50`，`ThunderGuardCooldown1=4.0`，`ThunderGuardCooldown2=3.0`，`ThunderGuardSlow=0.3` |
| 过载 / 雷殛（风险） | `ThunderOverloadPerStrike=6`，`ThunderOverloadPerRing=12`，`ThunderOverloadPerStormBolt=4`，`ThunderOverloadStormCap=20`，`ThunderOverloadPerDetonate=4`，`ThunderOverloadDecayDelay=4.0`，`ThunderOverloadDecayRate=10.0`，`ThunderOverloadBonusPer20Pct1=0.08`，`ThunderOverloadBonusPer20Pct2=0.12`，`ThunderOverloadGainCut=0.15`，`ThunderFatalSelfDamage=20`，`ThunderFatalParalyzeTime=2.0`，`ThunderFatalAftermath=8.0`，`ThunderFatalBonusMult=1.5` |
| 控温 / 保命 / 外援 / 商店 | `ThunderGroundVent1=15`，`ThunderGroundVent2=25`，`ThunderGroundVent3=25`，`ThunderGroundCooldown=6.0`，`ThunderGroundRadius=200`，`ThunderGroundTargets3=2`（整数）；`ThunderDrainVent1=5`，`ThunderDrainVent2=8`，`ThunderDrainVent3=10`，`ThunderDrainCooldown=1.0`，`ThunderDrainRadius=200`，`ThunderDrainTargets3=1`（整数）；`ThunderRodDrop1=50`，`ThunderRodDrop2=40`，`ThunderRodDrop3=30`，`ThunderRodPause1=4.0`，`ThunderRodPause2=5.0`，`ThunderRodPause3=6.0`，`ThunderRodTrigger=95.0`，`ThunderRodStormBonusPct=0.50`；`ThunderExtCooldown=8.0`，`ThunderExtCooldownUp=6.0`，`ThunderExtBonusPct=0.60`，`ThunderExtStun=0.5`，`ThunderExtExtraBounce=1`（整数）；`ThunderShopVent=35` |

风险线表与商店表（公共表，接入时统一加入）：

```csv
# DT_RiskLine.csv 追加
RISK_02,雷殛,ARCH_02,100.0,70.0,100.0,SHOP_RISK_02
# DT_ShopItem.csv 追加
SHOP_RISK_02,铜接地线,RiskMitigation,40,10,0,1.00,False
```

## 风险与商店

- 过载 0–100（存 `Run.RiskValue`），70 起警戒、100 判定雷殛（自身受罚 + 过载清零 + 余悸，**不回档**）。持有 `WS_OVERLOAD` 即带基础控温（脱战 4 秒后每秒 -10）；**不吃公共层 `RiskGainPerSecond=1.5/秒` 的自动增长**。
- 控温/保命三件：`WS_GROUND 接地线`（换弹泄压）、`WS_DRAIN 静电引流`（击杀泄压）、`WS_ROD 避雷针`（≥95 一次性拉回安全区+停涨，整层一次）。均在 `RequiredRiskArchetype=ARCH_02` 后入池且 `PityEligible=True`。
- 商店「铜接地线」：`RiskMitigation`、售价 40、每次涨价 10、不限购、权重 1.0，仅在 `RISK_02` 激活后按 `MitigationShopItemId` 稳定上架，**直接降 35 点过载（`ThunderShopVent`，不能用公共 `RiskMitigationAmount=25`）**。
- 外援：`WS_OVERLOAD_EXT 余电瓶` 仅在已有其他致命线时可入池，不读写过载，与本体同组 `THUNDER_OVERLOAD` 互斥。
- 连锁兜底：每名敌人每次感电事件只被弹射一次 + 总段数上限 + 派生不再派生。

## 接入与验收（已完成，2026-12-23）

1. **数据层**：替换 `Config/Skills/ARCH_02/DT_Skill.csv` 的 3 条占位为上述 12 行（全部 MaxLevel=3，`SKILL_02_00` 为唯一启动，`WS_OVERLOAD`/`WS_OVERLOAD_EXT` 设 `GrantsLethalRisk`/`IsExternalVersion`，`WS_OVERLOAD_EXT` 设 `RequiredRiskArchetype=Other`，`WS_CHAIN` 前置 `SKILL_02_00` 等）→ `python Tools/merge_skill_tables.py --write` → `Config/Data/DT_Skill.csv`（34 − 3 + 12 = **43 行**）；`DT_Archetype.csv` 的 `ARCH_02` 显示名改「惊雷使」；`DT_RiskLine.csv` 加 `RISK_02`（**2 行**）；`DT_ShopItem.csv` 加 `SHOP_RISK_02`（**9 行**）；`DT_GreyboxTuning.csv` 与 `RougeTypes.h` 加上述 `Thunder*` 列；`RougeConfigValidator.cpp` 同步；`validate_config.py` 通过（现规则只要求每非通用流派恰好 1 个启动）。
2. **公共层需要开口子（v2.1 按实际代码核实）**：
   - `RougeGameMode.cpp::HandleRiskTick`：现在对 `ActiveRiskLineId != RISK_03` 的风险线**每秒自动 `AddRisk(RiskGainPerSecond)`**，且 `IsRiskFatal()` 时直接 `HandlePlayerDeath(true)`（有重生次数会回档到本层起点、没有则本局失败）。`RISK_02` 必须跳过这两条通用分支：不自动涨过载，致命判定改调 `TriggerThunderFatal()`（麻痹/自伤/清零/余悸），**绝不**走 `HandlePlayerDeath(true)`；仅保留其 `IsRiskWarning()` 提示（文案可换成「过载接近致命」）。
   - `RougeCore.cpp` 两处写死 `RISK_03`（`ActivateRiskLine` 的初始风险值、商店购买时的 `ApplyRiskMitigation`）泛化为按风险线映射：初始值 `RISK_03`/`RISK_02` → 0，其余 → `RiskGainOnAcquire`；商店降温 `RISK_03` → `FoundryShopCooling`，`RISK_02` → `ThunderShopVent`，其余 → `RiskMitigationAmount`。
   - `RougeFoundry.cpp` 内对 `RISK_03` 的判断（`FoundryOnReload`、冷却阀、`TickFoundry` 停涨等）在 `RISK_02` 下自然不命中，无需改；`TickFoundry` 仍每帧运行，保持早退即可。`RougeSetRisk` 走 `AddRisk` 会按上限 clamp，可复用；另加 `RougeSetThunder <值>`。
   - 死亡流程：`HandlePlayerDeath(false)` 的常规重生/失败逻辑不变；`RunRestored` 时 `ResetThunderEncounter()` 清电荷、冷却、计时器、避雷针可用次数（与 `ResetWindEncounter` 同处调用）。
   - 测试：`RougeCoreTests.cpp` 中「技能表行数 34」→ 43、「商店表行数 8」→ 9、「风险线表只有一条占位线」→ 2；风险线互斥用例仍取 `RISK_03` 作「另一条线」不受影响；新增 `Rouge.M5.5.ThunderCaller`（选 2 号 → 手枪叠层 → 引雷引爆弹射 → 过载增长/泄放 → 雷殛不回档且麻痹/自伤/清零/余悸 → 小刀命中不改电荷与过载）。
   - `RougeRisk` 调试输出、`RougeHelp` 文本顺带补 `RougeThunder`、`RougeSetThunder`、`RougeCast` 说明。
3. **玩法层**：新建 `Source/Rouge/Private/RougeThunder.cpp`（参照 `RougeWind.cpp`：`IsThunderSkillId`/`HasThunderSkill`/`ResetThunderEncounter`/`TickThunder`/`ThunderOnPistolHit`/`ThunderOnReload`/`ThunderOnEnemyKilled`/`ThunderOnPlayerDamaged`/`CastThunderSkill(slot)`/`TriggerThunderFatal`）。状态放 `RougeGameMode.h`：`ThunderCharges`（敌人弱引用 → {层数, 剩余时间}）、`ThunderCooldowns[3]`、`ThunderGroundTimer`、`ThunderDrainTimer`、`ThunderCombatTime`、`ThunderParalyzeTime`、`ThunderAftermathTime`、`ThunderRodPause`、`ThunderRodStormBonus`、`ThunderRodUsed`、`ThunderOverloadBonusReady`、`ThunderExtTimer`。过载本身直接读写 `Run.RiskValue`。接入点：`Strike` 仅接管**手枪**命中（叠层/蓄雷弹/2 级命中前判定；不碰小刀分支）、`DamagePlayer`（静电回击/麻痹期间受击）、换弹完成（蓄雷弹 3 级/接地线）、击杀回调（散雷/静电引流/万雷返 CD）、`HandleRiskTick`（分流）、`ClearAllEnemies`/`RunRestored` 清状态、HUD 第 4 行「电荷 N 目标 ｜ 过载 xx/100（警戒/余悸）｜ 雷档 +x%」。眩晕/停顿复用敌人现有停顿接口（`PauseFromHeat` 之类，若只作用于热标记则抽通用 `PauseFor(seconds)`）。
4. **表现层（复用电弧面片）**：现有 `M_WindFX` + `T_WindStreak` 做黄白/紫蓝电弧条（落雷=敌人头顶→地面的竖直亮条；弹射=两名敌人之间拉伸面片约 80ms）、电荷标记=敌人头顶小方块；雷殛=身上电弧 + 屏幕边缘闪白 + 麻痹提示。
5. **验证**：PIE 慢动作截图（引雷/雷环/万雷/感电弹射/静电回击/雷殛）；数值链路：选 2 号（惊雷使·引雷）→ 手枪 3 发叠 3 层 → Q 引爆按层数扣血并弹射 → 过载 100 触发雷殛（自伤 20、麻痹 2 秒、过载清零、余悸 8 秒、**不回档**）→ 接地线/静电引流/避雷针/商店品泄放 → 确认小刀命中不改变电荷与过载。

### 实装结果（2026-12-23）

- **数据**：`Config/Skills/ARCH_02/DT_Skill.csv` 12 行（`WS_GUARD` 与 ARCH_01 回风重名 → 静电回击实装 ID 为 `WS_THUNDER_GUARD`）；`DT_Skill.csv` 43 行、`DT_RiskLine.csv` 2 行（`RISK_02,雷殛,ARCH_02,100,70,100,SHOP_RISK_02`）、`DT_ShopItem.csv` 9 行（`SHOP_RISK_02,铜接地线,RiskMitigation,40,10,0,1.00,False`）、`DT_Archetype.csv` ARCH_02=惊雷使；`DT_GreyboxTuning.csv` / `RougeTypes.h` 新增 85 个 `Thunder*` 列（含文档早先遗漏的 `ThunderRingChainRangeUp`、`ThunderGroundRadius/Targets3`、`ThunderDrainRadius/Targets3`、`ThunderRodTrigger`、`ThunderRodStormBonusPct`、`ThunderExtExtraBounce`、`ThunderShopVent`）；`validate_config.py` 通过；DataTable 已重导并保存。
- **公共层**：`RougeCore.cpp` 初始风险值与商店缓解按风险线映射（RISK_02 初始 0、商店降 `ThunderShopVent=35`）；`RougeGameMode.cpp::HandleRiskTick` 为 RISK_02 分流：不自动涨过载、致命不走死亡/回档而调 `TriggerThunderFatal()`、保留警戒提示；`RougeRange`/UI 商店缓解文案按线显示；`RougeAddSkill` 现在会调用 `Run.NotifySkillAcquired`（调试加致命技能也会激活风险线）。
- **玩法**：新增 `Source/Rouge/Private/RougeThunder.cpp`（约 900 行）与 `RougeGameMode.h` 的 `FThunderCharge/FThunderBolt/FThunderStrikeCtx` 与 `Thunder*` 状态/方法；接入手枪命中/换弹完成/受击/击杀/`DispatchSkillInput`/`RougeCast`/`Tick`/`RunRestored`/`ClearAllEnemies`/丢弃技能清理/`UpdatePlayerMaxWalkSpeed`（麻痹移速 0）/`UpdateWeapon` 与 `DispatchSkillInput` 麻痹拦截；HUD 第 4 行显示「惊雷 ｜ 电荷 N 目标 ｜ 过载 xx/100（安全/警戒/雷殛·麻痹/余悸）雷伤 +x% ｜ Q/F/G 冷却」；调试指令 `RougeThunder`、`RougeSetThunder`。
- **实装口径补充**（实现细节，与上文不冲突）：① 引雷目标 = 1200 内、瞄准方向 ±50°、无遮挡的最近敌人；无目标不消耗冷却也不消耗余电瓶。雷环/万雷无合法目标同样不消耗冷却。② 余电瓶只在主动施放的引雷/雷环/万雷有目标时消耗（散雷/静电回击等被动雷击不消耗）。③ 感电引爆 +4 过载对散雷/静电回击触发的引爆同样生效；散雷小雷作为独立雷击只计其引爆、不另计每道过载。④ 暴击/增伤档位在每次事件开始时快照（同一发雷环/万雷内各目标同档）。⑤ 麻痹期间 `UpdateWeapon`/`DispatchSkillInput` 直接拦截且移速设 0，自伤致死走 `HandlePlayerDeath(false)`（有重生则消耗重生并回本层起点，无重生则本局失败）；麻痹/余悸在 `TickThunder` 计时。⑥ 避雷针触发阈值读 `ThunderRodTrigger=95`，命中后过载回到 50/40/30 并停涨 4/5/6 秒，`bThunderRodUsed` 整层一次、新层/回档/ClearAllEnemies 重置。⑦ 表现层复用 `M_WindFX + T_WindStreak` 薄光晕，另用 `Marks` 池的不透明金色方块做落雷折线/弹射电弧/地面雷环/头顶电荷标记，避免高亮度面片过曝成白块。
- **验收记录**：
  - 自动化测试 **22/22 通过**（`Rouge.Core.LoadTables` 行数 43/9/2 更新；新增 `Rouge.M5.5.ThunderCaller`：12 技能配置/前置/互斥组、Thunder* 调参列、RISK_02 风险线与商店降 35）。
  - PIE（选 2 号惊雷使，F01 第 1 波）：雷环（+12 过载，2 名敌人挂上 1 层电荷）→ 万雷（击杀 2 名带电敌人，每道 +4 共 +8；击杀触发静电引流 -5 → 15/100）→ 引雷（+6，引爆带电目标 +4 → 25/100，HUD 雷伤 +8%，电荷清空）；`RougeSetThunder 97` → 避雷针触发：过载 50、停涨中（日志 1.6s/4s）、已用=是、增伤档 x1.16；`RougeSetThunder 100` → 雷殛：过载 0、HUD 第 4 行显示「过载 0/100（雷殛·麻痹）雷伤 +0%」、自伤 20（截图生命 72/100 = 100−20−1 次接触 8）、余悸进入 8 秒计时（日志 5.7s→2.7s→0）、玩家留在本层继续战斗；随后玩家因接触伤害阵亡，走的是常规重生/回层起点流程（非风险回档）。麻痹 2 秒内不可开火/放技能由 `UpdateWeapon`/`DispatchSkillInput` 代码拦截，PIE 中因指令往返耗时未能在 2 秒窗口内精确验证「RougeCast 被拦」，需试玩确认手感。
  - 截图：`rouge_pack/shots/thunder/`（th2 雷环、th3 万雷落雷、th4 引雷+引爆、th5 避雷针、th6 雷殛麻痹）。
  - 未在 PIE 逐一实测（代码已接入，待试玩确认）：散雷 3 级接力、静电回击受击放电/3 级停顿、雷环 3 级雷球、蓄雷弹 2/3 级、连锁导体 2/3 级、万雷 2/3 级、避雷针 3 级万雷强化、引雷入体 2/3 级、余电瓶、商店铜接地线实战购买、相位 8 秒完整度过、小刀命中不改电荷（代码路径不触碰）。

## 可复制空白模板对照

| 项目 | 本流派填写 |
| --- | --- |
| 开局与成型 | ARCH_02 惊雷使 / 叠电-引爆-连锁-过载 / 引雷（手枪叠层）+ 雷电主动引爆 / 蓄雷弹+连锁导体+散雷 / 引雷入体+接地线+避雷针 |
| 每技能一行 | 见上表 12 行，全部占 1 格、最高 3 级 |
| 武器与触发 | 手枪（蓄雷弹，`WeaponTarget=Pistol`）；不读写小刀；事件：PistolHit、ReloadCompleted、EnemyKilled、PlayerDamaged、RunRestored |
| 风险与外援 | 致命风险 `RISK_02 雷殛`（上限 100、警戒 70、致命 100；致命效果为麻痹+自伤+清空过载+余悸，不回档）；保命/控温：`接地线`、`静电引流`、`避雷针`；商店品 `SHOP_RISK_02 铜接地线`（降 `ThunderShopVent=35`）；外援 `WS_OVERLOAD_EXT 余电瓶` |
| 接入与验收 | 见上文「接入与验收（已完成，2026-12-23）」 |

## v2.1 仍待评审拍板的点（不阻塞接入，按默认口径可先做）

1. **万雷 2 级全屏落雷**：当前口径是「全场存活敌人、不限距离」，25 秒 CD 下会不会清场过强？备选：限 1200 内或仅视野内。
2. **弹射基数**：当前按「本次引爆追加雷伤总和 × 衰减率」（3 层 → 弹射 7.5），若想更强可改成「按每层逐层弹射」或衰减率提到 0.6。
3. **过载增伤阶跃**：当前 `floor(过载/20)` 阶跃；是否要改成连续线性（70 点即 +28%）。
4. **雷殛自伤 20**：配合接触伤害 8/秒与麻痹 2 秒，是否够肉疼；可调 `ThunderFatalSelfDamage`。
