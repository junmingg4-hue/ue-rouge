# M5.5 流派设计 · ARCH_01 疾风剑豪

> 状态：**已接入 UE 并可试玩**（数值待试玩标定）。配置在 `Config/Skills/ARCH_01/DT_Skill.csv`（已合并、校验通过、DataTable 已重导），玩法原生实现见 `Source/Rouge/Private/RougeWind.cpp`。详见文末「接入与验收」。

## 一句话

**贴脸挥刀、以「剑意」蓄势，靠更厚的血和更高的近战伤害滚雪球。** 持有本流派技能时近战武器换成**太刀**（横扫范围攻击）；风刃和旋风斩把近战伤害放大并打到更多人身上，风起后的高攻速、更厚的血条与近身减伤让玩家敢站在怪堆里砍。

## 目标与边界

- **事实**：占用流派槽 `ARCH_01`（`DT_Archetype.csv` 显示名已改为「疾风剑豪」）。规则遵循 [v1.2](M5.5-技能与成长规则-v1.2.md) 与 [共同创作手册](../共同创作-技能设计与接入手册.md)。
- **设计假设**：近战核心 + 高血量 + 高近战伤害。资源「剑意」是流派专属资源，**不是致命风险线**（不进 `DT_RiskLine`，不会失控回档）。
- **待核实**：数值均为按当前占位调参（小刀 20 基础 + 初始两条词条 10% = 22、手枪 25、玩家 100 血、敌人 50 血、接触伤害 8/秒）推算的试玩起点；「每 3 刀断风」「风隙引爆」的手感与 DPS 收益需一楼实测。文中百分比括号里的绝对值按 20 基础值示意，实际以当前小刀伤害为准。
- **归档 ID**：启动技能沿用占位 ID `SKILL_01_00`，主动沿用 `SKILL_01_01`，手枪改造沿用 `SKILL_01_02`（测试 `RougeCoreTests` 以 `SKILL_01_02` 为手枪改造样例、`SKILL_01_01` 为非启动样例，故保持）。新增被动与旋风斩用 `WS_` 前缀，全项目唯一。

## 战斗体验

| 阶段 | 玩家在做什么 | 观察点 |
| --- | --- | --- |
| 开局 | 拿「起风斩」：Q 刮一道风刃拿剑意，贴近用太刀横扫，剑意自然涨 | 只有启动技能也能打：风刃远程补刀、太刀扇形横扫一次砍到多只，剑意开始累积 |
| 第一对联动 | 「断风刀」每 3 刀强化一刀，或「旋风斩」把攒下的剑意一次泄掉 | 不必等核心，出刀节奏和泄剑意的时机就能被感知 |
| 成型 | 「剑豪体魄」加血加刀伤，「疾风剑心」让高剑意进入风起（加速、缩短挥砍恢复、再提攻速），「回风」贴身减伤 | 血条明显变长、出刀变快、敢站桩砍；太刀横扫清小怪、旋风斩满剑意伤害翻倍级 |
| 混搭 | 手枪流拿「枪斗术」：手枪叠风隙、小刀引爆；或拿通用补生存 | 手枪只作为「上标记」的工具，不抢走小刀的主输出位 |

## 专属资源：剑意（0—100）

- **归属**：只要拥有任意 `ARCH_01` 技能即启用；HUD 显示刻度条 + 数值。不参与风险线系统，通用技能不读写剑意。
- **获取**：小刀命中 +8（每次挥砍至多计一次，多目标命中只计一次）；小刀击杀 +6。各技能另有注明。
- **基础增益**：每 10 点剑意使小刀伤害 +3%（满 100 时 +30%）。计入小刀伤害，先于百分比伤害（如旋风斩）结算。
- **衰减**：脱战 4 秒后每秒 -8；「疾风剑心」1 级后改为 6 秒后开始。
- **消耗**：目前仅「旋风斩」清空全部剑意（增伤按施放瞬间快照计算）。
- **回档 / 换层**：`RunRestored` 时清空剑意与所有临时状态（连击计数、风隙层数、冷却、增益窗口），按当前技能等级重建。

## 流派特有武器：太刀

- **外观**：持有任意 `ARCH_01` 技能时，近战武器由灰盒小刀替换为**太刀**模型（`/Game/Weapons/Katana/SM_Katana`，来源 OpenGameArt「Low poly Katana」by tbbk，CC0，见 `ArtSource/Weapons/Katana/README.md`）。模型为低模分材质槽，游戏内逐槽使用 `M_GreyboxColor` 纯色实例（刀身亮钢、刀镡暗铁+金饰、刀柄缠绳），与灰盒关卡风格一致。未持有本流派技能时仍是原灰盒小刀与单目标近战。
- **动作**：待机为右手持太刀、刀身水平前伸略偏左；挥砍为**左前 → 右前**的大弧度**横斩**（前 22% 为左侧蓄势回拉，随后从左向右扫出）（前摇 0.16 秒、恢复 0.32 秒沿用 `KnifeWindup` / `KnifeRecovery`，受风起/踏风步/断风/风起 3 级攻速修正）。
- **判定**：普通挥砍改为**扇形范围攻击**——前方半径 `WindKatanaRange=240`、半角 `WindKatanaHalfAngle=60°` 内所有未被掩体遮挡的敌人都会被命中（按距离由近到远排序结算）。每名敌人的伤害独立按当时的小刀伤害结算（不吃分摊）。HUD 武器标签显示「太刀」。
- **与技能口径的关系**：基础剑意 +8、断风计数每次挥砍至多一次（详见结算口径）；击杀类效果按被击杀的敌人逐个结算（每个击杀各给击杀回血 / 击杀剑意 / 击杀加速）。

## 已填技能表

所有条目固定占 1 格，最高 3 级。「常 / 首 / 保」= 普通池 / 主导首位 / 专属保底资格。

| ID / 名称 / 类别 | 1 级 | 2 级 | 3 级 | 池与特别约束 |
| --- | --- | --- | --- | --- |
| SKILL_01_00 起风斩 / 主动（启动，Q） | 向前方斩出贯穿风刃：长 600、宽 120，伤害为小刀伤害 70%（14），击退 60；冷却 6 秒。每命中一名敌人 +4 剑意（每次至多 12） | 伤害 100%（20），长 720、宽 180 | 每命中一名敌人额外 +2 剑意（每次至多 18）；风刃击杀回复 5 生命 | 默认启动。普通解锁否，持有时可升级且可在首位出现，保底否 |
| SKILL_01_01 踏风步 / 主动（F） | 向移动方向冲刺 450，穿过的敌人受小刀伤害 60%（12）；每穿过一名敌人 +8 剑意（每次至多 16）；冷却 8 秒 | 冲刺 550，伤害 90%（18）；冲刺后 1.5 秒内下一次小刀挥砍恢复缩短 40% | 冲刺期间不受伤害；每穿过一名敌人使旋风斩剩余冷却 -1 秒（每次至多 3 秒） | 常/首/保 |
| WS_TEMPEST 旋风斩 / 主动（G） | 横扫周身半径 250，对小刀伤害 80%（16）结算后击退 40；清空全部剑意，每消耗 10 点剑意本次伤害 +6%（满 100 时 +60%）；冷却 12 秒 | 半径 320，伤害 100%（20），击退 60 | 消耗剑意 ≥ 50 时，0.4 秒后追加回风二段：60% 伤害并停顿 0.5 秒 | 常/首/保。需 `SKILL_01_00\|WS_KNIFE`。G 键；与回炉者技能同键位，混搭时按已拥有技能各自响应（手册约定） |
| SKILL_01_02 枪斗术 / 被动（手枪改造） | 手枪命中给敌人叠 1 层「风隙」（持续 4 秒，至多 3 层）；小刀命中带风隙的目标时消耗全部层数，每层额外 4 伤害并 +4 剑意 | 风隙持续 6 秒；每层 6 伤害并 +5 剑意 | 3 层引爆时对目标周围 200 内其他敌人溅射 50% 伤害；换弹后首发命中直接叠 2 层 | 常/首，保否。关联手枪命中与换弹完成。属武器改造，另按通用规则每级 +10% 手枪伤害 |
| WS_BODY 剑豪体魄 / 被动 | 生命上限 +20%；小刀伤害 +12%；击杀回复 3 生命 | 生命上限 +35%；小刀伤害 +24%；击杀回复 4 | 生命上限 +50%；小刀伤害 +36%；击杀回复 5；击杀后 2 秒移速 +10% | 常/首/保。流派身份件（血厚、刀疼） |
| WS_KNIFE 断风刀 / 被动（小刀改造） | 小刀每第 3 次命中触发「断风」：该刀伤害 +50%，额外 +6 剑意 | 小刀挥砍恢复缩短 15%；断风对目标周围 180 内至多 1 名敌人溅射 50% 伤害 | 断风回复 4 生命，并使踏风步与旋风斩剩余冷却各 -1 秒 | 常/首，保否。属武器改造，另按通用规则每级 +10% 小刀伤害 |
| WS_GUARD 回风 / 被动 | 300 内每有一名敌人，受到的伤害 -4%，至多 -16% | 上限 -24%；每次通过该效果减免伤害时 +1 剑意（每秒至多 3 次） | 每 10 秒一次，受击时向周围 200 释放回风：造成小刀伤害 50%（10）并击退 80 | 常/首/保。贴身生存件 |
| WS_SPIRIT 疾风剑心 / 被动 | 剑意 ≥ 60 进入「风起」：移速 +10%，小刀挥砍恢复缩短 15%；脱战衰减延后至 6 秒 | 所有剑意获取 +25%；风起时小刀伤害 +10% | 风起时小刀攻速再 +25%（挥砍前摇与恢复时间 ×0.8：前摇 0.16→0.13、恢复 0.32→0.26） | 常/首/保。需 `SKILL_01_00\|WS_KNIFE` |

### 结算口径

- **小刀伤害**：基础 20 ×（1 + 武器改造 10%/级 × 改造等级 + 剑豪体魄百分比 + 剑意基础加成 + 风起加成）。`起风斩 / 踏风步 / 旋风斩 / 断风 / 风隙 / 回风` 中写「小刀伤害 X%」的条目都按当时的小刀伤害结算。
- **击杀认定**：击杀回复类效果只认「小刀直接击杀」与「旋风斩直接击杀」；风刃、断风溅射、风隙溅射、回风反击等派生伤害的击杀不计。起风斩 3 级自带的「风刃击杀回复 5」是条目例外，单独生效。
- **派生伤害**：技能与溅射伤害一律 `Derived=true`，不触发小刀命中类计数（断风连击、风隙引爆、小刀命中 +8 剑意、瞄准线等），也不触发击杀补标记之类的连锁。
- **每次挥砍至多一次**：基础剑意 +8 每次挥砍至多计一次（无论命中几个敌人）；断风计数每次挥砍至多 +1；断风触发时该次挥砍**所有命中目标**的伤害都 +50%，断风的溅射（2 级）/回血与减冷却（3 级）只结算一次（以最近的命中目标为断风中心）。
- **太刀范围命中**：范围判定见上文「流派特有武器：太刀」；每个被命中的敌人各自结算 风隙引爆、击杀回血/击杀剑意/击杀加速，彼此的溅射互不重复计入同一目标；被掩体挡住的目标不吃伤害。
- **攻速叠加**：小刀挥砍前摇与恢复的缩短来源（风起 1 级恢复 -15%、踏风步 2 级 -40%、断风刀 2 级 -15%、风起 3 级攻速 +25%）按乘法叠加，前摇与恢复分别计算、各自不低于 0。
- **冲刺穿透**：踏风步冲刺期间玩家胶囊忽略 Pawn 阻挡，可直接穿过敌群（只被墙体/掩体挡下），冲刺结束或状态清理时恢复阻挡；路径按「上一帧位置→当前位置」线段判定命中（判距 = 玩家半径 40 + 敌人胶囊半径 + 20 余量），同一名敌人每次冲刺至多结算一次。
- **冷却与充能**：三个主动各自独立冷却；被断风/踏风步缩短的冷却不低于 0。

## 数值占位（`DT_GreyboxTuning` 的 `Wind*` 列，已入库）

| 组 | 列名与默认值（已写入 `DT_GreyboxTuning.Default`，均为正数） |
| --- | --- |
| 剑意 | WindMax=100，WindOnKnifeHit=8，WindOnKill=6，WindDecayDelay=4，WindDecayRate=8，WindKnifeDamagePer10Pct=0.03 |
| 起风斩 | WindSlashDamagePct=0.70，WindSlashDamagePctUp=1.00，WindSlashLength=600，WindSlashLengthUp=720，WindSlashWidth=120，WindSlashWidthUp=180，WindSlashKnockback=60，WindSlashCooldown=6，WindSlashWindPerHit=4，WindSlashWindPerHitUp=6，WindSlashWindCap=12，WindSlashWindCapUp=18，WindSlashKillHeal=5 |
| 踏风步 | WindStepDistance=450，WindStepDistanceUp=550，WindStepDamagePct=0.60，WindStepDamagePctUp=0.90，WindStepCooldown=8，WindStepDuration=0.15，WindStepWindPerEnemy=8，WindStepWindCap=16，WindStepHasteWindow=1.5，WindStepRecoveryCut=0.40，WindStepRefund=1.0，WindStepRefundCap=3.0 |
| 旋风斩 | WindTempestRadius=250，WindTempestRadiusUp=320，WindTempestDamagePct=0.80，WindTempestDamagePctUp=1.00，WindTempestBonusPer10Pct=0.06，WindTempestCooldown=12，WindTempestKnockback=40，WindTempestKnockbackUp=60，WindTempestSecondPct=0.60，WindTempestSecondDelay=0.4，WindTempestStun=0.5，WindTempestSecondThreshold=50 |
| 枪斗术 | WindGapDuration=4，WindGapDurationUp=6，WindGapMaxStacks=3（整数），WindGapDamagePerStack=4，WindGapDamagePerStackUp=6，WindGapWindPerStack=4，WindGapWindPerStackUp=5，WindGapSplashRadius=200，WindGapSplashPct=0.50，WindReloadDoubleStack=2（整数） |
| 剑豪体魄 | WindBodyMaxHpPct1/2/3=0.20/0.35/0.50，WindBodyKnifePct1/2/3=0.12/0.24/0.36，WindBodyKillHeal1/2/3=3/4/5，WindBodyKillHastePct=0.10，WindBodyKillHasteTime=2.0 |
| 断风刀 | WindComboEvery=3（整数），WindComboDamagePct=0.50，WindComboWind=6，WindComboRecoveryCut=0.15，WindComboSplashRadius=180，WindComboSplashPct=0.50，WindComboHeal=4，WindComboRefund=1.0 |
| 回风 | WindGuardRadius=300，WindGuardPerEnemyPct=0.04，WindGuardCapPct1/2=0.16/0.24，WindGuardWindPerProc=1，WindGuardWindProcPerSec=3，WindRetaliateRadius=200，WindRetaliatePct=0.50，WindRetaliateKnockback=80，WindRetaliateCooldown=10 |
| 疾风剑心 | WindSpiritThreshold=60，WindSpiritHastePct=0.10，WindSpiritRecoveryCut=0.15，WindSpiritDecayDelay=6，WindSpiritGainPct=0.25，WindSpiritKnifePct=0.10，WindSpiritAttackSpeedPct=0.25（前摇与恢复时间 ×1/(1+0.25)=0.8） |
| 太刀范围 | WindKatanaRange=240（cm，自视角起算的扇形半径），WindKatanaHalfAngle=60（度，扇形半角） |

校验：`Tools/validate_config.py` 要求全部 `Wind*` 浮点列 > 0、整数列 ≥ 1；`URougeConfigValidator` 用反射按 `Wind` 前缀做同一套检查。

## 风险与外援

- **无致命风险线**：本流派不设 `DT_RiskLine` 行、不配外援版，`GrantsLethalRisk` / `IsExternalVersion` 全为 False。剑意是可自由衰减的增益资源，不是会失控的刻度。
- **保命件**：`WS_BODY`（生命上限 + 击杀回血）与 `WS_GUARD`（贴身减伤）构成两条生存路线，攻击件与生存件同池同权，符合「近战站桩」的定位。
- **可选扩展（本轮不做）**：如果以后想加致命线（例如「血怒：剑意越接近满值、受到的伤害越高，满 100 或血怒叠满时回档」），需要另加 `DT_RiskLine` 行、商店缓解品、3 项控风险件与外援版，工作量另计，不要在未确认前塞进来。

## 接入与验收（已完成，待试玩标定）

1. **数据层（已完成）**：`Config/Skills/ARCH_01/DT_Skill.csv` 8 行 → `merge_skill_tables.py --write` → `Config/Data/DT_Skill.csv` 34 行；`DT_Archetype.csv` 的 `ARCH_01` 显示名改为「疾风剑豪」；`DT_GreyboxTuning.csv` 追加全部 `Wind*` 列。编辑器内已重导三张 DataTable（`/Game/Data/DT_Skill` 34 行、`/Game/Data/DT_Archetype` 7 行、`/Game/Greybox/Data/DT_GreyboxTuning` 1 行）并保存。`python Tools/validate_config.py` 通过。
2. **玩法层（已完成，C++ 原生）**：实现集中在 `Source/Rouge/Private/RougeWind.cpp`（状态机、三个主动、八个被动、命中钩子、HUD 文本），接入点如下：
   - `RougeGameMode.h`：新增 `UseWindSkill / GetWindStatus / GetWindKnifeDamage / IsWindSpiritActive` 与全部 `Wind*` 状态、`ResetWindEncounter`；`RougeGameMode.cpp`：`Tick` 调 `TickWind`，`ClearAllEnemies` 调 `ResetWindEncounter`，`UpdateWeapon` 接入前摇/恢复倍率与换弹钩子，`Strike` 接入 `GetWindKnifeDamage / ApplyWindKnifeOnHit / WindOnKnifeKill / WindOnPistolHit`，`DamagePlayer` 接入踏风步 3 级免伤与回风减伤/反击，`UI_DraftPick / UI_DraftPickDiscard` 同步生命上限差额并在丢弃剑豪技能时清状态，`HandlePlayerDeath` 回档分支清状态并夹紧生命。
   - `RougeSkillEvents.cpp`：`DispatchSkillInput` 在回炉者之后调 `UseWindSkill`（同为 Q/F/G 槽位，混搭时各自按已拥有技能响应）。
   - `RougeCore.cpp`：`GetPlayerMaxHP` 与 `GetKnifeDamage` 计入 `WS_BODY`（武器改造 +10%/级仍由 `GetWeaponModLevel` 统一计算，`WS_KNIFE`、`SKILL_01_02` 自动生效）。
   - `RougeEnemy.h/.cpp`：`ApplyHit` 新增可选击退覆盖参数（默认沿用 `ImpactPush`），供风刃/旋风斩/回风使用。
   - `RougeUIWidget.cpp`：HUD 第 4 行合并显示回炉者与疾风剑豪状态（`GetFoundryStatus` + `GetWindStatus`），「当前伤害」改用 `GetWindKnifeDamage()`；武器标签持有剑豪技能时显示「太刀」。
   - `GreyboxCharacter.cpp`：`BuildWeapons` 加载 `SM_Katana` 构建 `Katana` 组件（逐材质槽 `M_GreyboxColor` 纯色实例，相对握点 `(44, 6, -2)`、旋转 `(180, 82, 0)`、缩放 `90`；**实测导入后 UE 局部 +Y 是刀柄、-Y 是刀尖**（导入器把 OBJ 的 Y 取反），Yaw 82 才能让刀身朝前；刃口在局部 -X 侧，Pitch 180 绕刀身长轴翻面使刃口朝右、领先左→右横斩）；`PoseWeapons` 在持有剑豪技能时隐藏小刀方块、显示太刀，横斩为左→右。
   - `RougeGameMode.cpp`：`Strike` 在 `HasKnife() && HasWindSkill()` 时按 `WindKatanaRange / WindKatanaHalfAngle` 收集扇形内所有可见敌人逐个结算（`ApplyWindKnifeOnHit` 增加「本次挥砍主目标」参数，断风/基础剑意只在主目标计一次）；`RougeWind.cpp` 调试指令新增 `RougeWeapon <1|2>`、`RougeAttack`，`RougeWind` 追加「上次挥砍命中 N」。
   - `RougeConfigValidator.cpp`：反射检查全部 `Wind*` 列（浮点 > 0、整数 ≥ 1）。
   - **技能特效（第 3 步）**：`RougeFeedback.h/.cpp` 新增 `WindSlash(Origin, Dir, Length, Width)` 与 `WindTempest(Origin, Radius, bSecond)`，用 `/Engine/BasicShapes/Plane` + 半透明自发光材质 `M_WindFX`（`Color`/`Opacity` 参数，采样条状拖尾纹理 `T_WindStreak`，源图 `ArtSource/VFX/WindStreak.png`，256×128 RGBA 由脚本生成）做最多 192 片面片池，按「位置/缩放缓出、旋转/透明度线性」在 `ARougeFeedback::Tick` 里逐帧插值。`RougeWind.cpp`：起风斩在 `UseWindSkill` 槽 0 调 `WindSlash`（贴地轨迹带 + 贴地高亮中心线 + 三层错位竖直风刃锋面，宽按 `Width`、长按 `Length`）；旋风斩在槽 2 调 `WindTempest(...,false)`（24 段竖直环墙 + 24 段贴地环带，从 0.4R 扩张到 R 并顺转 80°），3 级回风二段在 `TickWind` 结算时调 `WindTempest(...,true)`（更亮、反向转 -120°）并播放音效音调 1.12。颜色/时长均为代码常量，未占 CSV 列。
3. **调试指令（控制台）**：`RougeAddSkill <技能ID> [等级]`（如 `RougeAddSkill WS_BODY 3`）、`RougeWind`（打印剑意/风起/冷却/连击/风隙/上次挥砍命中数/当前小刀伤害）、`RougeSetWind <值>`、`RougeCast <0|1|2>`（按当前视角施放 Q/F/G）、`RougeWeapon <1|2>`（切手枪 / 太刀）、`RougeAttack`（按当前视角攻击一次）。`RougeHelp` 已列出。
4. **已执行的验证**：
   - 编译：`RougeEditor Win64 Development` 通过（`Build.bat -NoUBA`；本机 UBT 经 ue-mcp 调度 cl 偶发 `error code 5`，可改 `Build.bat` 或手动 cl/link，非代码问题）。
   - 自动化测试：编辑器内 21/21 通过，含新增 `Rouge.M5.5.WindSwordsman`（校验 8 条技能归属/等级/池与保底资格、`Wind*` 调参已导入、`WS_BODY 3` 生命 150 与小刀伤害 29、`WS_KNIFE 1` 后 31、`SKILL_01_02` 提升手枪伤害）。
   - 太刀验证（PIE，`L_Greybox_Floor`）：待机/横斩连续帧截图确认外观与挥砍动作；`RougeWeapon 2` 后 3 名敌人在正前方 110cm（±0、±70 横向）单次挥砍 `RougeWind` 显示「上次挥砍命中 3」且剑意仅 +8（`8.0`）；再挥一刀后 3 名敌人全部击杀、剑意 34（8+8+3×6），`杀加速` 触发。踏风步穿透测试（见下）。
   - 特效验证（PIE 慢动作 `slomo 0.05~0.08` 连拍）：起风斩可见三层青白风刃从身前冲向最远距离、贴地亮线贯穿；旋风斩可见青白环墙与贴地环带从内向外扩张并旋转，3 级回风二段再次爆发（更亮 + 反向）。截图 `Saved/Renders/q6_*.png`、`g4_*.png`（备份包 `shots/vfx/`）。
   - PIE 冒烟（`L_Greybox_Floor`）：`RougeSelect 1` → 疾风剑豪·起风斩；`WS_BODY 3` 生命 150、小刀 29；`WS_KNIFE 3` 小刀 35；`RougeSetWind 80` + `WS_SPIRIT 3` 立即风起、小刀 47；`RougeCast 2` 旋风斩进 12 秒冷却并清空剑意；`RougeCast 0` 起风斩进 6 秒冷却；`RougeCast 1` 踏风步冲刺穿过敌人 +剑意 11.2（含 +25% 与回风 L2 的 +1.25）、给旋风斩返还冷却、触发回风 L3 反击（冷却 9.0）并击杀至少 1 只敌人（经验 20）；受击伤害按 8×(1-24%)≈6 递减（47→40→34→28）。
5. **试玩待办（需真人手感标定）**：
   - 只有起风斩：Q 刮兵、小刀收尾，确认剑意增长与衰减、6 秒冷却手感。
   - 拿到断风刀 + 旋风斩：第 3 刀节奏、旋风斩满剑意伤害约 1.6 倍、≥50 剑意二段停顿。
   - 拿到剑豪体魄 L3 与疾风剑心 L3：生命 150、风起攻速（前摇 0.16→0.13、恢复 0.32→0.26）是否可感知。
   - 混搭回炉者：同键位 Q/F/G 同时响应是否符合预期；与回炉者同为 KnifeHit/PistolHit 监听时无互相吞事件；重生回档后剑意清零。
   - 太刀手感：横斩前摇 0.16 秒 / 恢复 0.32 秒是否顺手；范围（半径 240、半角 60°）是否过宽或过窄；扇形内多目标 DPS 是否偏强。
   - 数值问题：「每次挥砍至多一次」的 +8 剑意是否让多目标清场回得慢（太刀一次砍多只时更明显）；枪斗术 3 层叠层速度；三级旋风斩二段停顿是否要加前摇提示。

## 可复制空白模板对照

| 项目 | 本流派填写 |
| --- | --- |
| 开局与成型 | ARCH_01 疾风剑豪 / 近战蓄势滚雪球 / 起风斩 + 小刀 / 断风刀+旋风斩 / 剑豪体魄+疾风剑心+回风 |
| 每技能一行 | 见上表 8 行，全部占 1 格、最高 3 级 |
| 武器与触发 | 小刀（断风刀，`WeaponTarget=Knife`）、手枪（枪斗术，`WeaponTarget=Pistol`）；事件：KnifeHit、PistolHit、ReloadCompleted、EnemyKilled、RunRestored |
| 风险与外援 | 无致命风险、无外援；保命件为剑豪体魄、回风 |
| 接入与验收 | 见上文「接入与验收（已完成，待试玩标定）」 |
