# 三国杀 · 极简版（正式版 1.4）

军争篇官方真牌堆（1v1 153 张不含坐骑 / 多人模式 160 张含官方 7 张坐骑）、**28 名武将**（27 名具名武将进入「标将池」：五虎上将 + 标准版补齐 + 袁术，开局随机抽 5 名供玩家五选一）、
**1v1 单挑 / 无限火力 / 2v2 团队战 / 5 人、8 人身份局**、距离系统与座位位置显示、C++17 多文件工程。

当前版本：**v1.4.0**。每次更新的变更见下方[更新日志](#更新日志)；CI 全部测试通过后会自动打包并发布到 [GitHub Releases](https://github.com/canfengplaeir/sanguosha-mini/releases)。

## 更新日志

> 约定：每次更新必须递增根目录 `VERSION`，并在本节顶部按版本号记录变更（详见 [`CONTRIBUTING.md`](CONTRIBUTING.md) 第 4 节）。

### v1.4.0（2026-12-20）

**核心架构解耦：`PublicGameView` 编译期防透视 + `PlayerController` 3 档难度/镜像 `--bench-ab` + `EventSink` 静默提速 + `RoleBelief` 缓存 + `SkillFlag` 收敛 & 声明式 `CardMeta`**

- **编译期防透视只读公开视图 `PublicGameView`（`src/ai_view.h`）**：
  - 新增 `struct PublicPlayerView`（仅座次/武将/体力/公开装备与判定区/横置/裸衣/lordStance/手牌**张数**/`revealedIdentity`——仅主公、已阵亡或观察者自己显示真实身份，其余固定 `ID_NONE`；结构体**绝不包含**存活他人的 `handCards` 牌面与隐藏 `identity`）与 `class PublicGameView`（`self()`、`selfHand()`、`knownOppHand()/knownOppOwnerSeat()/knownOppTotal()/knownOppCountType()`、`playerBySeat(seat)`、`allPlayers()`、`discardPile()`、`cardNumOf()`、`distanceBetween/attackRange/inShaRange`、`roleBeliefs()`、`buildUnknownSuitPool()` 等纯公开接口）；
  - 把 `estimateRedCardProb`、`aiPickFanjianSuit`、`aiHuogongKnownSuit`、`knownOppCount` 等核心公开信息估算改为经 `PublicGameView` 读取数据，从类型层面根除误读隐藏手牌/隐藏身份的透视可能；
  - 新增 `tests/selftest_arch.cpp` 回归：存活他人 `revealedIdentity == ID_NONE`、主公/阵亡/自己身份可见、手牌仅暴露张数、公开区/距离/牌堆元数据与规则内核逐项一致。
- **`PlayerController` 策略解耦 + 3 档 AI 难度 + 镜像 A/B 评测（`src/controller.h` / `src/controller.cpp`）**：
  - 新增 `enum AiDifficulty { AI_CASUAL = 0, AI_STANDARD = 1, AI_TACTICAL = 2 }`（默认高手档，保持 v1.3.0 完整 EV 评分器 + 精确贝叶斯 + 明牌/装备联动 + 弃牌协同）；`Player::aiDifficulty` 逐座位可设、`Game::defaultAiDifficulty` / `seatDifficultyPreset` 在开局建座时继承；
  - `PlayerController` 接口覆盖出牌阶段（`runPlayPhase`）、无懈决策（`decideWuxie`）、弃牌决策（`decideDiscard`），提供 `HumanConsoleController` 与 `AiController`，`Game::controllerFor(Player*)` 分派；`game_turn.cpp`、`game_target.cpp`、`game_play.cpp` 全部接入；
  - 难度梯度：`AI_CASUAL` 走独立 `aiPlayPhaseCasual` 基础直接出牌（无贝叶斯消元/无酒杀连招/无明牌火攻/无装备技能联动/无弃牌协同，敌友按主公+粗规则判定且防僵局）；`AI_STANDARD` 复用 EV 评分器但关闭酒杀连招、明牌火攻、枭姬/白银/连营/连弩保护、最后无懈留防与协同弃牌；`AI_TACTICAL` 为完整策略；
  - 新增镜像对称评测 `./sgs_selftest --bench-ab [--games N] [--mode duel|team] [--seed S]`（默认 `games=200, mode=duel, seed=20261400`）：同种子同选将同发牌跑镜像两局（局 A 高手在 1 号位/蓝队、局 B 仅互换双方难度），输出 `TACTICAL vs CASUAL` 与 `TACTICAL vs STANDARD` 的胜场/胜率/净胜差。
- **快照升级 `SGS_SNAPSHOT 5`（`src/snapshot.cpp`）**：`pflags` 行在 `lordStance` 后新增 `aiDifficulty` 字段（严格整数校验 `∈ {0,1,2}`），拒绝旧版 `1/2/3/4` 与未来版本；保留 v4 键值格式与事务性。
- **性能与事件解耦（`src/console.h/.cpp`、`src/game_play.cpp`、`src/simulation.cpp`、`tests/`）**：
  - 新增 `EventSink` / `ConsoleEventSink` / `NullEventSink` 与零拷贝 `NullStreambuf` + `ScopedSilentOutput` / `isOutputSilent()`；`ScopedCoutCapture` 保持原样兼容全部逐字节比对测试；
  - `showBothStatus()` 在静默模式直接早退，跳过状态字符串拼接；`--fuzz` 正常路径走零开销静默运行（失败时再用 `ScopedCoutCapture` 重跑捕获 `transcript.txt`），`--bench`/`--bench-ab` 与 `runAiSelfPlaySimulation` 全部改用 `ScopedSilentOutput`；
  - 实测 `--bench --games 200 --mode identity8 --seed 20261300`：**2238 ms → 416 ms（约 5.4×）**；250×5 fuzz：`ai` **3208 ms → 1036 ms（约 3.1×）**、`script` **2979 ms → 881 ms（约 3.4×）**；
  - 镜像 `--bench-ab`（seed 20261400，每对局 100 种子共 400 局/模式）：`duel` TACTICAL vs CASUAL **69.5%（139/200，净胜 +78）**、vs STANDARD **53.5%（107/200，净胜 +14）**；`team` vs CASUAL **74.0%（148/200，净胜 +96）**、vs STANDARD **52.0%（104/200，净胜 +8）**；均零失败。
- **`RoleBelief` 状态版本号缓存（`src/game.h` / `src/ai.cpp` / `src/game_core.cpp` / `src/game_skills.cpp` / `src/snapshot.cpp`）**：
  - 新增 `Game::beliefEpoch`（`recordPublicAction` 改变 lordStance、`handleDeath`、`setLord`、`assignIdentities`、`setupIdentitySeats`、`loadSnapshot` 成功提交时 `invalidateRoleBeliefCache()` 递增并清槽）与按观察者座位索引的 `mutable RoleBeliefCacheSlot roleBeliefCache[]`；缓存键叠加公开状态指纹，防直接改写 lordStance 的过期命中；
  - `computeRoleBeliefs()` 走缓存，`computeRoleBeliefsUncached()` 保留直算；`--verify` 校验全部 5 座位缓存结果与直算差值 `< 1e-12`、重复调用命中同一缓存槽、立场变化/阵亡/重分配/快照提交后自动刷新。
- **`General` 37 个虚布尔收口为 `SkillFlag` 位标志（`src/general.h` + `src/general_{shu,wu,wei,qun}.cpp`）**：
  - 定义 `enum SkillFlag : std::uint64_t`（37 位覆盖全部技能/性别标识）；`General` 只保留单一虚函数 `virtual std::uint64_t skillFlags() const` 与 `hasSkill(SkillFlag)`；原 37 个 `isX()/hasX()/isFemale()` 改为非虚内联单行转发器（调用点零改动）；
  - 27 名具名武将各覆写一行 `skillFlags()` 返回自身位组合；`AiTriedBit` 枚举具名 `aiTriedMask` 的 1/2/4/8/16 魔数；`--verify` 遍历全部 28 名武将校验 `skillFlags()` 与 37 个转发器逐项一致。
- **声明式 `CardMeta` 元数据表（`src/card.h` / `src/game_core.cpp`）**：
  - 定义 `enum CardCategory`（7 类）与 `struct CardMeta { name, category, weaponRange, weaponRank, armorRank, trickRange, isResponse }`，`constexpr CardMeta CARD_META[41]` 逐项登记 41 种牌，并以多条 `static_assert` 锁定条目数、顺序与关键枚举匹配；
  - `cardNameOf`、`isBasicCardType`、`isDelayTrickCard`、`isWeaponCard`、`isArmorCard`、`isOffMountCard`、`isDefMountCard`、`isMountCard`、`isEquipCard`、`isResponseCardType`、`weaponRangeOf`、`weaponRank`、`armorRank`、`Game::trickUseRange` 全部改查 `CARD_META`，消除分散的 10 余个 `switch`；`--verify` 对 41 种牌逐项校验分类互斥且覆盖、名称/射程/评分/距离与既有规则 100% 一致。
- **专项测试（`tests/selftest_arch.cpp`，`--verify` 1290 → 1380，+90）**：覆盖 `PublicGameView` 防透视与公开数据一致性、`RoleBelief` 缓存与失效、`SkillFlag` 全量 28×37、`CardMeta` 全表 41 项、5 模式 × 3 档难度完整对局不变量与结算、`SGS_SNAPSHOT 5` `aiDifficulty` round-trip 与拒绝 `v4/v99`、`ScopedSilentOutput`/`EventSink` 及静默 5 模式模拟。
- **兼容性验证**：默认 `AI_TACTICAL` 下 5 模式 `seed=20261219` 输出与 v1.3.0 逐字节一致（SHA-256 5/5 相同：`ec7bc53d…` / `25a6384d…` / `7eb3561a…` / `24011056…` / `51608e62…`）；`smoke_test` 212/212、`--verify` 1380/1380、CMake+Ninja Release CTest 4/4、250×5 `ai`/`script` fuzz 各 1250 局全过、`objdump -p` 三 exe 0 个 MinGW 运行时 DLL、`check_version.py` 与 `release_notes.py 1.4.0` 全绿；顺带修复 AI 吕蒙【克己】极端长局无上限囤牌导致牌堆/弃牌堆同时耗尽的隐患（手牌超过 `弃牌上限+6` 时不再发动克己）。

### v1.3.0（2026-12-19）

**新增与跃升：AI 5 处瑕疵修复 + 精确贝叶斯 3 维身份信念 + 候选动作 EV 评分器 + 弃牌协同 + `--bench` 量化评测**

- **修复 5 处现行 AI 瑕疵**：
  1. **消除华佗【急救】2 处隐藏手牌透视（`src/ai_play.cpp` / `src/game_target.cpp` / `src/ai.cpp`）**：彻底移除读取 `opponent->handCards[k].red` / `hasRedHandCard(f)` 的代码，新增纯公开信息概率估算 `Game::estimateRedCardProb(observer, target)`（装备区有红牌或明牌记忆确知有红牌返回 `100`，否则基于 `buildUnknownPoolBySuitAll` 扣除已知牌后用 `hypergeomAtLeastOne` 按目标未知手牌数估算红牌概率，≥ 50% 才触发扣分与中性提示，同公开局面下全黑/全红隐藏手牌行为与日志逐字节一致）；
  2. **修复手牌溢出防弃误伤与自杀（`src/ai_play.cpp`）**：多人模式溢出【南蛮入侵】/【万箭齐发】必须校验 `teamAoeValue >= 0.0`，杜绝震死残血友方/主公；溢出【决斗】走 `aiPickTarget` 并校验 `aiShouldDuel` 且禁止 1 血 0 杀自杀；顺手/过河均走 `aiPickTarget` 与 `aiWorthDisrupting`；
  3. **修复多人局无脑开【五谷丰登】（`src/ai.cpp` `Game::aiWuguScore`）**：1v1 维持积极；2v2 / 身份局按公开友方权重（含自己）vs 公开敌方权重（结合 `aiHostility`）评估净牌差，敌众我寡（`netDiff <= -1.0`）且非 1 血无桃急寻救命/非手牌溢出时不白给敌方送牌；
  4. **修复延时锦囊检查过于保守（`src/ai_play.cpp`）**：【乐不思蜀】【兵粮寸断】与大乔【国色】由 `judgeArea.empty()` 改为 `!hasJudgeCard(...)`，对齐官方规则与 `legalTargets`，允许对已有【闪电】或另一延时锦囊的目标叠加控场；
  5. **优化【桃】吃药时机（`src/ai_play.cpp`）**：危急血量（`hp <= 2`）仍高优吃桃保命；健康缺血（`hp >= 3`）让位于更低成本回血（【白银狮子】换装、华佗【青囊】、孙尚香【结姻】、【桃园结义】）以省下【桃】；多人局存在 1 血濒危公开友方且手牌不溢出时保留 1 张【桃】留作回合外救人。
- **身份局精确贝叶斯 3 维身份信念 + 剩余坑位消元（`src/ai.h` / `src/ai.cpp` / `src/game_core.cpp`）**：
  - 新增 `struct RoleBelief { double loyal; double rebel; double renegade; };` 与 `Game::computeRoleBeliefs(observer)`（100% 确定性、微秒级、**完全兼容 `SGS_SNAPSHOT 4`**）：固定主公、已阵亡揭示身份与观察者自身身份后扣减剩余槽位 `(remLoyal, remRebel, remRenegade)`，对存活未知角色按公开 `lordStance` 计算平滑正似然 `wLoyal = exp(s)` / `wRebel = exp(-s)` / `wRenegade = exp(-0.35*|s|)*0.85`（`s = clamp(lordStance/20.0, -4, 4)`），递归精确枚举全部剩余合法身份分配并归一化为边际后验概率；
  - 天然实现牌桌槽位消元（5 人 2 反亡后 `pRebel == 0`、5 人忠臣/内奸视角分别消元 `pLoyal == 0` / `pRenegade == 0`、8 人 2 忠亡后主公瞬推全部非主公 `pLoyal == 0`）；
  - 接入 `Game::aiHostility` 与内奸期望人数/血量控场，并加入“最高嫌疑者防全员友方僵局”机制与 `runLoop()` 防误跳回合兜底，全程零隐藏身份词日志泄露。
- **候选动作期望评分器（`src/ai_play.cpp`）**：
  - 将 `aiPlayPhase` 原 12 级硬编码 if-else 瀑布重构为 `enum AiActionKind` + `struct AiCandidate` 的统一候选动作生成与最高 EV 执行架构（同分按固定顺序确定性打破平局）：
  - **过牌换牌前置**（【无中生有】/ 孙权【制衡】含受伤白银狮子 / 有利【五谷】 / 重铸【铁索】高于普通装武器，避免先穿弱武器再摸强武器）；
  - **破防先于进攻**（解友方判定区极高优；【顺手牵羊】/【过河拆桥】/【奇袭】破防具/+1 马/连弩高于普通【杀】/【火攻】）；
  - **连招顺序保持并优化**（【铁索】横置先于属性伤害、【南蛮】先于【决斗】、【万箭】先于【酒杀】、【决斗】先于普通【杀】），兼容全部 27 名武将主动技与安全防弃/空城收尾。
- **弃牌阶段手牌结构协同估值（`src/ai.cpp` / `src/game_play.cpp`）**：
  - 新增 `Game::aiDiscardCardValue` / `aiPickDiscardIndex` / `aiPickYongsiDiscard`：装备【诸葛连弩】或张飞【咆哮】/无限火力多留【杀】；有【杀】留 1 张【酒】配对、无【杀】非 1 血优先弃【酒】；残血（`hp <= 2`）严格保【桃】>【闪】>【无懈】；保留花色多样性防【火攻】/【反间】并优先去重同花色冗余；袁术【庸肆】优先弃置受伤【白银狮子】白嫖回血并在对手装【古锭刀】时尽量避免弃空最后一张手牌。
- **内置量化评测命令 `sgs_selftest --bench`（`tests/selftest.cpp`）**：
  - 新增 `./sgs_selftest --bench [--games N] [--mode all|duel|barrage|team|identity5|identity8] [--seed S] [--omniscient]`（默认 `games=100, mode=all, seed=20261300`），每局运行完整规则与不变量门禁（异常非零退出），输出各模式胜率、平局、平均回合与耗时，并支持 `--omniscient` 直接对比公开贝叶斯 AI 与全知 AI。

**测试与量化基准**
- `tests/selftest_ai.cpp`：`--verify` 新增 73 项 v1.3.0 专项回归（1217 → **1290**）：覆盖华佗【急救】隐藏全黑 vs 全红完全一致的非透视测试与红装/明牌 100% 校验、2v2 溢出不放负期望 AOE 误伤 1 血友方与 1 血 0 杀溢出不自杀决斗、5 人敌众我寡（1v3）不白开五谷、延时锦囊与大乔【国色】叠加已有闪电、健康缺血换白银狮子省桃与 2v2 留桃救濒危友方、EV 动作排序（无中生有先于装武器 / 孙权制衡受伤白银狮子先于出牌 / 过河拆仁王盾先于黑杀）、5/8 人精确贝叶斯槽位消元与行为后验更新、弃牌协同（连弩保多杀 / 残血严格桃>闪>无懈 / 庸肆白银狮子回血）及多局 5/8 人身份局日志零泄密复测。
- **1000 局全模式基准 + 身份局公开贝叶斯 vs 全知对比**（`--bench --games 200 --seed 20261300`，零失败零不变量违例）：
  - `duel`（200 局）：先手 53.5%（107）/ 后手 46.0%（92）/ 平局 0.5%（1），平均 10.2 回合（56 ms）；
  - `barrage`（200 局）：先手 47.5%（95）/ 后手 52.0%（104）/ 平局 0.5%（1），平均 4.7 回合（30 ms）；
  - `team` 2v2（200 局）：蓝队 45.0%（90）/ 红队 54.5%（109）/ 平局 0.5%（1），平均 10.3 回合（125 ms）；
  - `identity5`（200 局）：公开贝叶斯 **主忠 61.5%（123）/ 反贼 27.0%（54）/ 内奸 11.5%（23）**，平均 14.3 回合（527 ms） vs 全知 **主忠 50.5%（101）/ 反贼 46.5%（93）/ 内奸 3.0%（6）**，平均 10.3 回合（158 ms）；
  - `identity8`（200 局）：公开贝叶斯 **主忠 34.0%（68）/ 反贼 63.0%（126）/ 内奸 3.0%（6）**，平均 11.4 回合（2122 ms） vs 全知 **主忠 17.5%（35）/ 反贼 82.5%（165）/ 内奸 0.0%（0）**，平均 7.3 回合（223 ms）。
- 全量门禁：`-Wall -Wextra -Wshadow` 零警告；`smoke_test` 212/212、`sgs_selftest --verify` 1290/1290；CMake + Ninja Release `ctest` 4/4；`objdump -p` 确认 3 个 exe 0 个 MinGW 运行时 DLL；扩展 250×5 全模式 `ai`（1250 局）与 `script`（1250 局）fuzz（seed `20261225`）全过；`check_version.py` 与 `release_notes.py 1.3.0` 全绿。

### v1.2.14（2026-12-19）

**修复与收官：全量官方 FAQ 深度审计 + 控制台速查校准 + README/CI/LICENSE 现代化 + 5000 局高强度 Fuzz**

- **全量 27 将 × 41 牌 × 5 模式官方 FAQ 深度审计与修复**：
  - **濒死求桃座次顺序统一（`src/game_turn.cpp` `resolveDyingState` / `askForHelp`）**：移除原“阶段一强制濒死者先自救、阶段二再问他人”的拆分，改为严格从 `currentTurnPlayer` 起按逆时针座次依次询问全部存活角色（轮到濒死者本人时可用【桃】【酒】【急救】自救，轮到他人时可用【桃】【急救】并适用孙权/伪帝【救援】），并将濒死回复上限钳制在 `maxHp`；
  - **大乔【国色】延时锦囊无懈时机修正（`src/game_skills.cpp` `useGuoseAsLebu`）**：依据官方 FAQ，置入目标判定区时不再提前调用 `resolveWuxie`（仅在目标判定阶段生效前询问【无懈可击】，与 `useDelayJudge` 一致），并同步记录身份局公开行为信念 `recordPublicAction`；
  - **【闪电】传递全员已有闪电绕回自己（`src/game_turn.cpp` `findShandianReceiver`）**：跳过判定区已有【闪电】的存活角色；若所有其他存活角色判定区都已有【闪电】，绕回当前角色自己判定区末尾（本回合不重复判定，不再提前置入弃牌堆）；
  - **【铁索连环】先解除自身横置再结算（`src/player.cpp` `takeDamage`）**：处于连环状态的角色受到属性伤害时，先解除自身横置状态再完成濒死/受伤技结算，随后严格从 `currentTurnPlayer` 起按座次顺序传导给其他仍横置角色；
  - **吕蒙【克己】严格限定自己出牌阶段（`src/game.h` / `src/game_core.cpp` / `src/game_turn.cpp` / `src/player.cpp` / `src/game_sha.cpp` / `src/game_skills.cpp`）**：新增 `TurnPhase currentPhase`（RAII 守卫）与 `Game::isInOwnPlayPhase(p)`，仅在自己出牌阶段内使用或打出【杀】（含自己出牌阶段决斗打出杀、主动杀/转化杀/丈八/激将）才置位 `usedShaThisTurn`，回合外响应南蛮/决斗/借刀绝不影响【克己】；
  - **许褚【裸衣】持续时间对齐官方标准版（`src/game_turn.cpp` / `src/player.h`）**：在回合结束清理阶段重置 `luoyiActive = false`，【裸衣】严格仅持续到许褚本回合结束（回合外决斗/借刀不再误享 +1 伤害）；
  - **袁术【庸肆】弃牌覆盖装备区（`src/game_play.cpp` `discardPhase`）**：弃牌阶段须弃置 X 张牌由仅限手牌改为覆盖手牌与装备区（`ownCardCount` + `discardOwnCardAt`；AI 综合手牌与装备价值含受伤【白银狮子】回血，玩家通过 `pickOwnCardMenu` 自选，不足则全弃）；
  - **诸葛亮【观星】极低牌堆安全钳制（`src/general_shu.cpp`）**：牌堆不足 X 张时由 `drawOneCard` 自动洗回弃牌堆，且当 `drawPile + discardPile < X` 时安全钳制为可用张数，避免触发空牌堆重建导致重复物理牌；
  - **换装中段牌堆守恒（`src/game_play.cpp` `equipCard`）**：替换旧装备时先完成旧装备入弃牌堆、新装备入槽与 `takeHandCardAt` 离手，再结算【白银狮子】回血与孙尚香【枭姬】摸 2 张，确保低牌堆触发洗牌及玩家手牌面板刷新时全程严格守恒；
  - **司马懿【鬼才】日志与郭嘉【天妒】守卫（`src/game_core.cpp` `flipJudgeCardFor`）**：修正【鬼才】AI 日志中“对判定者有利/不利”错读阵营布尔的措辞缺陷，为【天妒】补充 `!who->isDead` 防御保护。
- **控制台规则速查与快捷键提示校准（`src/game_play.cpp` / `src/general_wu.cpp` / `src/general_qun.cpp`）**：
  - 全面校准 `showRuleHelp()` 与武将 `desc()`：同步 27 名具名武将（含周瑜及曹操【护驾】/孙权【救援】）、5 种游戏模式、全部主动技快捷键、装备区可用口径（【制衡】【奇袭】【国色】【急救】【武圣】）与官方 FAQ 摘要，清除“第五批 6 名 / 为身份局铺路 / 仅手牌”等过时文案；
  - `playPhase()` 快捷键栏为主公技【激将】持有者补显 `j=激将`，并为全部每回合限一次主动技统一标注`（本回合已发动）`。
- **文档清理、CI Actions 升级与 MIT 许可（P1-4 & P2-8 彻底闭环）**：
  - 彻底清理 `README.md` 与 `build-guide.txt` 中已不存在的旧测试文件名（`test_round26`、`test_round20~25`、`test_general19`、`test_ai18`、`test_fix17`、`test_extra14`、`test_2v2` 等）与过时规则段落，整合为与现行代码逐项一致的权威文档；
  - 升级 `.github/workflows/ci.yml` 至官方最新 Node 24 主版本：`actions/checkout@v7`（核实最新 `v7.0.1`）、`actions/upload-artifact@v7`（核实最新 `v7.0.2`）、`actions/download-artifact@v8`（核实最新 `v8.0.2`），`msys2/setup-msys2@v2`（`v2.35.0` 已支持 Node 24），消除全部 Node 20 deprecation 警告；
  - 新增根目录标准 MIT `LICENSE`（2026，UTF-8 无 BOM + LF），并纳入三平台 Release 打包归档与 `README.md` 开源许可说明。

**测试与验证**
- 新增 `tests/selftest_audit.cpp`（`runVerifyAudit`，接入 `Makefile`、`CMakeLists.txt`、`selftest_common.h`、`selftest.cpp`），`--verify` 新增 151 项深度审计回归（1066 → **1217**）：覆盖判定 LIFO、闪电跳过已有闪电与两人绕回、国色不提前无懈、5 人铁索座次传导与独立防具、司马懿鬼才+郭嘉天妒与明牌清理、陆逊连营全路径（无双连闪/火攻连营/丈八双牌单触发/突袭/过河拆桥）、孙尚香枭姬全路径+低牌堆白银狮子换装洗牌、5 人濒死求桃座次/双点回复/AOE 多人依次濒死/华佗回合内不可急救、吕蒙克己（回合外 vs 己方出牌阶段决斗）、张辽空手回退、诸葛亮低牌堆洗回与钳制、黄忠烈弓两条件、吕布无双主被动决斗、黄月英集智/奇才、甄姬倾国、许褚裸衣回合结束清理、袁术庸肆含装备区与白银狮子回血、以及 `showRuleHelp()` 全量内容校验。
- 全量门禁：`-Wall -Wextra -Wshadow` 零警告；`smoke_test` 212/212、`sgs_selftest --verify` 1217/1217；CMake + Ninja Release `ctest` 4/4；`objdump -p` 确认 3 个 exe 0 个 MinGW 运行时 DLL，纯净 `PATH=C:\Windows\System32` 下复验 `sgs.exe` 独立模拟通过；**终极 5000 局高强度全模式 fuzz**（`seed=20261219`：`ai` 500×5 = 2500 局 + `script` 500×5 = 2500 局）零失败、零不变量违例；`check_version.py --check-self` 与仓库校验、`release_notes.py 1.2.14` 全过。

### v1.2.13（2026-12-19）

**改进：AI 逻辑深度进化（装备联动 / 酒杀 / 无懈 / 明牌记忆 / 身份局内奸控场）+ `src/ai.cpp` 拆分 + 800 局跨模式自对弈基准**

- **装备与技能联动动态估值（`src/ai.h` / `src/ai_play.cpp` / `src/game_target.cpp`）**：
  - 修复【方天画戟】多人模式估值：`weaponScoreForAI` 扩展 `int multiEnemyCount = 1` 默认参数，1v1 维持偏低分，多人模式（存活敌对目标 ≥ 2）显著提升评分，手牌较少接近最后手牌【杀】及持【酒】/属性【杀】时进一步加权；`aiKeepValue` 同步保护多人模式【方天画戟】；
  - 新增四项装备替换与技能联动：残血装备【白银狮子】换装回 1 血按血量分档大幅加权；孙尚香【枭姬】顶替同槽武器/防具/坐骑刷牌（保护残血关键防具与多杀连弩）；陆逊【连营】最后一张手牌为装备时清手摸牌加权（且不受古锭刀空手顾忌误拦）；【诸葛连弩】手有 ≥2 张可用【杀】（含转化杀）且能命中目标时防普通武器误顶；修正同类坐骑替换阈值避免无收益互换。
- **【酒】与斩杀线决策深化（`src/ai.cpp` `Game::aiTryJiuSha`）**：
  - 先确认存在真实有效【杀】（综合距离、仁王盾、藤甲、空城、丈八双牌花色合成与武圣/龙胆转化）才主动喝酒，杜绝空喝；
  - 面对装备【白银狮子】且无【青釭剑】的目标（伤害含传导基值被锁定为 1）不浪费【酒】；
  - 结合明牌【闪】（无贯石斧/无双/烈弓/铁骑破闪时降低盲喝冲动）、残血斩杀线/空手目标、【方天画戟】多目标酒杀与【铁索连环】属性酒杀传导综合决定。
- **【无懈可击】极性重构与智能化留牌反制（`src/ai.cpp` `Game::aiShouldUseWuxie`）**：
  - 严格基于公开信念与“希望锦囊生效/抵消”的布尔极性重构决策，修复自己判定阶段【乐不思蜀】/【兵粮寸断】因 `self == currentTurnPlayer` 被跳过与友方反无懈链误互相抵消的隐患，避免误抵消友方解控【过河拆桥】及无视【藤甲】免疫 AOE；
  - 判定区挂【乐】/【兵】且仅剩最后 1 张【无懈可击】时，面对普通非关键顺手/过河、非致命 AOE/决斗/火攻、借刀、无中生有等优先留牌自保；己方濒死 AOE 或致命决斗/火攻积极无懈救命；敌方中【乐】/【兵】绝不帮无懈且在其自保时允许反无懈压制。
- **明牌记忆 `knownOppHand` 深化与身份局控场协同（`src/ai.cpp` / `src/game_target.cpp` / `src/game_core.cpp`）**：
  - 新增 `Game::aiHuogongKnownSuit`：通过明牌确知目标花色且自己有同花色可弃牌时火攻视为 100% 必中（配合【藤甲】/横置最高优先），单花色无明牌非斩杀时减少盲目空放；【杀】/【决斗】/【顺手】/【拆桥】与手牌期望价值综合明牌【闪】/【杀】/【桃】/【无懈】；
  - 身份局内奸精细控场（严格公开信息：存活人数、主公血量、阵亡揭示身份、`lordStance` 跳反/表忠人数与血量）：≥3 人存活且反贼势大/主公危急时压制高威胁跳反并出桃保主；反贼大部阵亡主忠占优时转压表忠者；主公 vs 内奸 1v1 残局全力集火主公并不再保主；同敌意层级优先收割残血。
- **拆分 `src/ai.cpp`（P2-6 收口）**：按职责拆分为 `src/ai.cpp`（856 行：牌池/概率估计、无懈、酒杀、拆牵估值、火攻/威胁/群体锦囊评估）与 `src/ai_play.cpp`（880 行：决斗/苦肉/制衡/奇袭与 `aiPlayPhase` 出牌阶段主循环），单文件均 < 900 行。

**测试与基准**
- 新增 `tests/selftest_ai.cpp`（`runVerifyAi`，接入 `Makefile`、`CMakeLists.txt`、`selftest_common.h`、`selftest.cpp`），`--verify` 新增 66 项（1000 → **1066**）：覆盖方天多人 vs 1v1 估值、白银狮子换装回血、孙尚香枭姬换装与残血护甲、陆逊连营装备、诸葛连弩多杀保护、酒防白银狮子/仁王盾黑杀/明牌闪与残血酒杀斩杀、无懈留牌防自身乐+判定阶段自保+濒死 AOE 救友方+敌方中乐不帮无懈与反无懈、明牌火攻必中 vs 单花色盲放停手、身份局内奸三阶段控场与 5/8 人身份局日志零泄密复检。
- **800 局跨模式自对弈基准**（固定种子 `20261213`，零卡死、零崩溃、零平局）：
  - 1v1 单挑（200 局）：先手 54.0%（108）/ 后手 46.0%（92），平均 7.92 回合；
  - 2v2 团队战（200 局）：蓝队 59.5%（119）/ 红队 40.5%（81），平均 9.08 回合；
  - 身份局·5 人（200 局）：主忠 49.0%（98）/ 反贼 22.5%（45）/ 内奸 28.5%（57），平均 14.59 回合；
  - 身份局·8 人（200 局）：主忠 28.5%（57）/ 反贼 65.5%（131）/ 内奸 6.0%（12），平均 8.73 回合。
- 全量门禁：`-Wall -Wextra -Wshadow` 零警告；`smoke_test` 212 项、`sgs_selftest --verify` 1066 项；CMake + Ninja Release `ctest` 4/4；`objdump -p` 确认 3 个 exe 仍为 0 个 MinGW 运行时 DLL；全模式 `ai`/`script` fuzz 各 1250 局（250×5，seed `20261225`）全过；`check_version.py` 与 `release_notes.py 1.2.13` 通过。

### v1.2.12（2026-12-19）

**重构：快照键值结构化 `SGS_SNAPSHOT 4` + 轻量 staging 构造 + 28 武将按势力拆分**

- **快照格式 `SGS_SNAPSHOT 4`**：`g` 行与 `pflags` 行由位置参数（旧 `int b[20]` 下标解包）升级为自描述 `key=value` 字段：
  - `g` 行 18 个字段：`turnNo/loopIdx/loopRounds/skipDrawPhase/skipPlayPhase/chainLock/teamMode/deckWithMounts/forceAllAI/modePreset/forcedPickIdx/nextCardUid/modeIdx/hasDamageCard/currentTurnSeat/currentDamageSourceSeat/lordSeat/omniscientAI`；
  - `pflags` 行 25 个字段：`identity/isLord/hasUsedJiu/isJiuActive/luoyiActive/usedShaThisTurn/rendenGiven/rendenHealed/jieyinUsed/qingnangUsed/lijianUsed/fanjianUsed/jijiangTried/aiTriedMask/shaUsedCount/zhihengUsed/chained/ignoreArmorNow/isDead/handFresh/shownCount/totalDrawn/totalUsed/gainedCount/lordStance`；
  - 读写统一经 `KvOut`/`KvIn` 集中辅助：字段名与顺序集中可读；解析要求每个 token 必须为 `key=value`（键值非空、值不含 `=`），必填键缺失/重复键/未知键/非 key=value 一律报错返回 `false`；布尔字段严格 `0/1`，整型严格十进制解析并校验范围（`lordStance ∈ [-100,100]`、`modeIdx`、`nextCardUid >= 1`、非负账本/计数、`identity`、`turnNo/loopIdx/loopRounds >= 0` 等）；头部拒绝旧版本 `1/2/3` 与未来版本 `99`；事务性保持（任何失败不修改目标 `Game` 及 `turnBoundaryHook`）。
- **轻量 staging 构造**：`Game` 新增私有 `SnapshotStagingTag` 轻量构造（`Game staging(SnapshotStagingTag{})`），仅初始化空状态，不再创建默认 `Player`、不调用 `initDeck()` 构建与洗牌 153 张牌；`loadSnapshot()` 的临时对象校验与整体提交流程不变。
- **28 武将按势力拆分**：`src/general.h`（203 行）只保留 `General` 基类、`StandardGeneral`、27 个具名武将工厂声明 `createGeneralXxx()`、`GeneralRegistry`（`Holder` 构造/`holder()` 声明）与 `GeneralPoolRegistry`；`src/general.cpp`（76 行）为 `General` 默认实现、`GeneralNone` 0 号占位、`GeneralRegistry::Holder`（按 0..27 固定顺序调用工厂注册）与 `GeneralPoolRegistry::drawFromPool`；新增 `src/general_shu.cpp`（300 行，蜀：关羽/张飞/赵云/马超/黄忠/诸葛亮/刘备/黄月英）、`src/general_wu.cpp`（222 行，吴：孙权/甘宁/黄盖/陆逊/大乔/孙尚香/吕蒙/周瑜）、`src/general_wei.cpp`（663 行，魏：甄姬/郭嘉/曹操/张辽/夏侯惇/司马懿/许褚）、`src/general_qun.cpp`（104 行，群：吕布/袁术/华佗/貂蝉）。`GeneralRegistry::count()==28` 与下标 0..27 的名称/势力/体力/标将池完全不变，不依赖跨翻译单元静态构造顺序（工厂仅在 `Holder` 构造中显式调用）；Makefile `wildcard`/CMake `GLOB` 自动纳入新源文件。

**测试**
- `tests/selftest_common.h`：新增 `snapshotSplitLines/JoinLines/ReplaceField/RemoveField/AppendField/SetVersion` 键值行操作辅助；`corruptSnapshotDeckFlag` 改用 `snapshotReplaceField("g","deckWithMounts",...)`；`tests/selftest_rules.cpp` 快照断言改用 `snapshotReplaceField` 并更新为 v4。
- `--verify` 新增 105 项（895 → **1000**）：`SGS_SNAPSHOT 4` 专项（全持久化字段含 bool=1/非零计数/`lordStance`/`omniscientAI`/装备/手牌/判定/明牌记忆/阵亡标记 round-trip 逐字节等价与字段还原；缺失/重复/未知/非 key=value/非法布尔 `isLord=2`/`skipDrawPhase=2`/`omniscientAI=2`/越界 `lordStance=±101`/`identity=99`/`modeIdx=99`/`nextCardUid=0`/非整数/负账本/溢出整型全部拒绝且目标逐字节不变；拒绝 `SGS_SNAPSHOT 1/2/3/99`；5 模式回合边界快照头部均为 v4 且续跑逐字节等价）；`GeneralRegistry` 0..27 名称/势力/体力/标将池顺序锁定与关键技能标签抽查。
- 行为零变化证明：`seed=20261219` 5 模式全 AI 输出与 `v1.2.11` 基线 SHA-256 5/5 逐字节一致（duel `7a76ceba…`、barrage `9f55daf7…`、team `d57f4063…`、identity5 `4eb5a5a1…`、identity8 `26a1459b…`）。
- 全量门禁：`-Wall -Wextra -Wshadow` 零警告；`smoke_test` 212 项、`sgs_selftest --verify` 1000 项；CMake + Ninja Release `ctest` 4/4；`objdump -p` 确认 3 个 exe 仍为 0 个 MinGW 运行时 DLL；全模式 `ai`/`script` fuzz 各 1250 局（250×5，seed `20261225`）全过；`check_version.py` 与 `release_notes.py 1.2.12` 通过。

### v1.2.11（2026-12-19）

**重构：统一伤害上下文守卫 + 核心规则与自检模块拆分 + 版本校验 CI 门禁**

- **统一伤害上下文 `DamageContextGuard`（RAII）**：`src/game.h` / `src/game_core.cpp` 新增 `DamageContextGuard`，构造时保存并设置 `currentDamageSource`、`hasDamageCard`、`currentDamageCard`，析构时原样恢复（支持任意嵌套）；提供无伤害牌 `(Game*, Player*)` 与带实体伤害牌 `(Game*, Player*, const Card&)` 两个重载。
- **统一技能/环境伤害入口 `Game::dealSkillDamage(source, target, dmg, elem)`**：内部以无伤害牌上下文守卫造成伤害（`source` 可为 NULL），自动保证不触发【奸雄】误拿外层伤害牌，并沿用 `takeDamage` 的藤甲/白银狮子/濒死/铁索传导与来源守卫语义。
- **伤害上下文全量收口**：`src/game_sha.cpp` 的 `shaStrike`（有牌/虚拟杀两分支）、`src/game_cards.cpp` 的 `duelLoop`/`useDuel`/`useNanman`/`useWanjian`/`useHuogong` 改走 `DamageContextGuard`；`src/game_skills.cpp` 的【离间】决斗移除手工 `hasDamageCard=false`（改由 `duelLoop(..., dmgCard=NULL)` 逐次伤害建立无牌上下文）、【反间】、`src/general.cpp` 的【刚烈】反伤与 `src/game_turn.cpp` 的【闪电】3 点雷伤改走 `dealSkillDamage`；`src/` 中不再存在守卫外的手工改写。
- **拆分 `src/game_sha.cpp`**：将 `src/game_cards.cpp` 中【杀】结算链路（`shaStrike`、流离、雌雄双股剑、贯石斧、青龙偃月刀、古锭刀、寒冰剑、麒麟弓、`useZhangba`、`collectConvertSha`/`useShaWithCard`/`useConvertSha`、`pickExtraShaTargets`、`useSha`）迁出（`game_cards.cpp` 1640 → 857 行，`game_sha.cpp` 789 行），`game_cards.cpp` 专注基础牌与锦囊；Makefile `wildcard` 与 CMake `GLOB src/*.cpp` 自动纳入构建。
- **拆分 `tests/selftest.cpp`（3776 行 → 4 个源文件 + 公共头）**：新增 `tests/selftest_common.h`（`VerifyResult`、`ScriptedInput`/`ReplayInput`、`ScopedConsoleInput`、`takeCardMatching`、`findGeneral`/谓词、`setupIdentity5/8`、快照/收缩辅助，均为 `inline`）；`tests/selftest.cpp`（417 行，CLI/RNG/不变量故障注入/快照变形与事务/录制回放与 ddmin/fuzz）、`tests/selftest_rules.cpp`（1196 行，基础规则/武将/方天/周瑜/v1.2.8/v1.2.11 伤害上下文）、`tests/selftest_rules_faq.cpp`（1319 行，v1.2.9 A/B/C）、`tests/selftest_identity.cpp`（420 行，身份局矩阵）；`Makefile` 与 `CMakeLists.txt` 同步 `sgs_selftest` 源文件列表。
- **版本门禁 `scripts/check_version.py`**：校验 `VERSION` 为单行合法语义化版本（无 `v` 前缀/BOM/多余空行）、`README.md`「## 更新日志」章节顶部第一条 `### v<version>` 与 `VERSION` 一致、并复用 `release_notes.py` 的 `extract_notes` 确认对应正文非空；支持 `--version-file`/`--readme`/`--release-notes` 路径参数与 `--check-self` 正反 13 例自测（异常返回非零）。
- **CI 版本门禁**：`.github/workflows/ci.yml` 新增轻量 `version_check` job（运行 `check_version.py --check-self` 与仓库校验），`release` job 增加对 `version_check` 的依赖，避免版本/日志错配时发布。

**测试**
- 新增 v1.2.11 `--verify` 回归 32 项（863 → **895**）：`DamageContextGuard` 三层嵌套的来源/伤害牌/`hasDamageCard` 逐层恢复；`dealSkillDamage`（含 `source=NULL`、空目标/非正伤害边界）对曹操造成伤害绝不触发【奸雄】且外层 `currentDamageCard`/`currentDamageSource` 不被破坏；真实技能入口【反间】对曹操不触发奸雄、外层上下文原样恢复；【反间】→【刚烈】技能伤害嵌套后上下文干净。
- 行为零变化证明：重构前后用同一 harness 对 5 模式（`duel`/`barrage`/`team`/`identity5`/`identity8`）固定种子 `20261219` 运行并比对输出文件，全部逐字节一致（SHA-256 一致：mode0 `7a76ceba…`、mode1 `9f55daf7…`、mode2 `d57f4063…`、mode3 `4eb5a5a1…`、mode4 `26a1459b…`）。
- 全量门禁：`-Wall -Wextra -Wshadow` 零警告；`smoke_test` 212 项、`sgs_selftest --verify` 895 项；CMake + Ninja Release `ctest` 4/4；`objdump -p` 确认 3 个 exe 仍为 0 个 MinGW 运行时 DLL；全模式 `ai` / `script` fuzz 各 1250 局（250×5，seed `20261225`）全过；`python3 scripts/check_version.py --check-self` 13 例与仓库校验通过。

### v1.2.10（2026-12-19）

**修复：Windows 分发版独立运行（MinGW 静态链接运行时库）**
- **修复缺失 MinGW 运行时 DLL 报错**：此前 Windows MinGW 构建动态链接 `libgcc_s_seh-1.dll`、`libstdc++-6.dll`、`libwinpthread-1.dll`，在未安装 MSYS2/MinGW 的 Windows 电脑上双击或运行 `sgs.exe` 会弹窗报错无法启动，且易受本机 `PATH` 中旧版 `libstdc++-6.dll` 干扰。
- **CMake 默认静态链接（`CMakeLists.txt`）**：新增 `option(SGS_MINGW_STATIC "Static-link MinGW runtime libraries on Windows" ON)`；仅在 `MINGW AND SGS_MINGW_STATIC` 时通过 `target_link_options(sgs_core PUBLIC -static)` 静态链接全部 MinGW 运行时库，生成独立单文件 `sgs.exe`、`smoke_test.exe`、`sgs_selftest.exe`（不影响 Linux GCC/Clang ASan+UBSan、macOS 与 MSVC 构建；如需动态链接可传 `-DSGS_MINGW_STATIC=OFF`）。
- **Makefile 默认静态链接（`Makefile`）**：在 Windows（`OS=Windows_NT`）下新增 `SGS_STATIC ?= 1` 默认追加 `-static` 链接参数（不破坏 Linux/macOS 的 `make` 构建；如需关闭可传 `SGS_STATIC=0`）。
- **CI 依赖防回归门禁（`.github/workflows/ci.yml`）**：在 `windows-mingw` job 测试通过后、打包之前新增依赖检查步骤，对 `build/sgs.exe`、`build/sgs_selftest.exe`、`build/smoke_test.exe` 执行 `objdump -p` 打印并校验 `DLL Name:` 列表，若出现 `libgcc` / `libstdc++` / `libwinpthread`（忽略大小写）则直接失败阻断发布。

**验证**
- 编译与回归：`-Wall -Wextra -Wshadow` 零警告；`mingw32-make test`（`smoke_test` 212 项、`sgs_selftest --verify` 863 项、内置 `ai`/`script` fuzz 全过）；CMake + Ninja Release `ctest --output-on-failure` 4/4 全过。
- 脱离环境实测：`objdump -p` 确认 Makefile 与 CMake 产出的 3 个 `.exe` 均仅依赖 `KERNEL32.dll` 与 `api-ms-win-crt-*.dll` 等 Windows 系统自带 DLL（0 个 MinGW 运行时 DLL）；在仅保留 `PATH=C:\Windows\System32` 的纯净环境下直接运行 `smoke_test.exe`、`sgs_selftest.exe --verify` 与 `sgs.exe` 静默模拟均正常通过。

### v1.2.9（2026-12-18）

**修复：官方 FAQ 规则边界与多人结算收口**
- **【方天画戟】+ 大乔【流离】防重复目标与弃马范围重算**：`Game::shaStrike` 新增可选 `shaTargets` 传入同一张【杀】已指定目标集合，流离目标过滤（玩家与 AI 统一路径）排除使用者、大乔自身及所有已在同一张【杀】目标列表中的角色，转移成功后将新目标追加记入已指定集合且外层按初始目标数遍历不重复结算；同时修正 `liuliTargetsAfter` 弃置进攻马（`-1` 马）时未按弃置后距离重算的边界，防止弃马后无合法目标或越范围转移。
- **【青龙偃月刀】追击兼容技能转化与防具过滤**：统一 `qinglongUsable` 校验，被【闪】抵消后的追击【杀】现支持【武圣】（含装备区红牌）与【龙胆】转化，玩家菜单与 AI 一致过滤【仁王盾】黑杀与【藤甲】普通杀；追击不继承首张【杀】的【酒】增伤、不计入本回合【杀】次数。
- **【寒冰剑】不弃置判定区牌**：依据官方 FAQ（「弃置其两张牌」仅限手牌/装备区，不含判定区），为 `aiCollectZoneScores` / `aiPickTargetZone` / `playerPickTargetZone` 增加 `allowJudge = true` 参数，寒冰剑判定与选择改查 `ownCardCount(opponent)` 并传 `allowJudge = false`；维持防止伤害不调用 `takeDamage`，不触发【奸雄】【遗计】【刚烈】【反馈】。
- **【贯石斧】AI 弃双装备防下标偏移**：AI 弃置两张牌改为与玩家一致先记录手牌下标与装备槽位、先倒序弃手牌再按实时 `equipZoneIndex` 弃装备，修复孙尚香 AI 弃两件装备触发【枭姬】摸牌后第二件装备下标偏移问题；`totalDiscardable` 与玩家/AI 菜单严格排除贯石斧自身。
- **周瑜【反间】AI 对玩家目标弹出花色菜单**：修复 `Game::useFanjianSkill` 中 AI 周瑜对玩家目标发动【反间】时绕过玩家交互直接调用 `aiPickFanjianSuit` 的缺陷，玩家作为反间目标时正常弹出 1~4 花色选择菜单。
- **身份局主公阵亡立即终止与全员阵亡平局判定**：在【南蛮入侵】【万箭齐发】【方天画戟】多目标【杀】、【铁索连环】传导及判定阶段【闪电】连环传导击杀主公处立即中止后续结算与回合流程；修复 `ModeIdentity::isGameOver` 在全员阵亡平局（`aliveSeatCount()==0` 且 `identityWinner()==IDW_NONE`）时误返回 `false` 的缺陷。

**核查确认（原实现符合官方 FAQ，补齐回归场景）**
- 【方天画戟】+【酒】多目标全员增伤且【酒】仅消耗一次；方天画戟装备区红牌/武器本体【武圣】转化与【丈八蛇矛】不误触发额外目标；
- 【古锭刀】+【白银狮子】空手增伤仍锁 1；【朱雀羽扇】+【藤甲】+【铁索连环】传导；【麒麟弓】射落坐骑触发【枭姬】；【仁王盾】防黑普通杀/黑雷杀/丈八双黑杀、不防红杀/丈八无色杀且可被【青釭剑】无视；
- 周瑜【英姿】在无限火力按 `drawCount()+1` 摸 4 张；【反间】对曹操不触发奸雄、对夏侯惇触发刚烈（来源周瑜）、可指定空城诸葛亮、对藤甲为 1 点普通伤害、致濒死正常走 `resolveDyingState`、`fanjianUsed` 回合开始重置；
- 拼点 `Game::pindian`（无手牌返 -1、严格大于返 1、小于/相等返 0、拼点牌入弃牌堆并触发陆逊【连营】）；
- 5/8 人身份局【五谷丰登】【桃园结义】【铁索连环】【无懈可击】多人结算，以及主公技【激将】【护驾】【救援】与袁术【伪帝】复制。

**测试**
- `tests/selftest.cpp`：`--verify` 扩充 331 项规则边界回归检查（532 → **863** 项），覆盖上述全部武器/防具/流离/酒/寒冰剑/周瑜/拼点/5&8 人身份局与主公技/终局全口径场景。
- 验证：`-Wall -Wextra -Wshadow` 零警告编译；`smoke_test` 212 项、`sgs_selftest --verify` 863 项、CMake+Ninja Release CTest 4/4；全模式 `ai` / `script` fuzz 各 1250 局（250×5，seed `20261225`）全过。

### v1.2.8（2026-12-18）

**改进：AI 公开信息视角（反间非透视 + 身份局行为信念 + 日志脱敏）**
- **反间非透视**：`Game::aiPickFanjianSuit(observer, source)` 改为只读公开信息——观察者的明牌记忆（`knownOppHand/knownOppOwner`，区分“确知在周瑜手里”与“确知在别人手里”）、场上明牌与牌堆花色分布（`buildUnknownPoolBySuitAll`），仅使用公开的周瑜手牌张数；期望张数 `expected[s] = knownSuit[s] + unknownH * remSuit[s] / remTotal`（`remSuit[s] = max(0, suitPool[s] - knownSuit[s] - otherKnownSuit[s])`，`unknownH = max(0, handSize - knownTotal)`），严格取最大、并列取最小花色下标；不再读取 `source->handCards` 的任何牌面/花色。
- **身份局行为信念 `lordStance`**：`Player` 新增 `lordStance`（[-100,100]，正=亲主公、负=反主公、0=未表明），只由公开行为经 `Game::recordPublicAction()` 更新：伤害/杀/决斗/延时锦囊/火攻/拆/顺/借刀/奇袭/离间等攻击行为计负，桃/急救救援、仁德、结姻、青囊、主公技响应、遗计交牌等援助行为计正；目标为主公直接计入，目标为已阵亡揭示或已跳反（≤-10）/已表忠（≥10）者按相反方向折算；`setupIdentitySeats()/assignIdentities()` 重置为 0，`validateInvariants()` 校验范围。
- **AI 关系接口**：新增 `Game::aiHostility/aiIsAlly/aiIsFoe`；身份局默认（`Game::omniscientAI=false`）下，主公/忠臣视主公与已表忠者为友方、已跳反者为敌人、身份未明者为 0（可攻击但降权、不救援/不给关键牌）；反贼视主公与已表忠者为敌、已跳反者为友、未明者为 0；内奸动态平衡（尚有第三方时保主公，仅剩主公与自己时反攻；压制已跳反者，反贼势大时暂缓打已表忠者）。`sameTeam` 仍用于胜负/结算等规则层；`enemiesOf/alliesOf`、目标选择、群体锦囊/桃园期望、救援、无懈、仁德/结姻/青囊/离间/激将/突袭/遗计/观星/裸衣/流离/借刀/铁索/奇袭/解控等 AI 决策全部改走 `aiIsAlly/aiIsFoe/aiHostility`；非身份局与 `omniscientAI=true` 时退化为真实阵营，1v1/无限火力/2v2 输出逐字节不变。
- **日志脱敏**：身份局 AI 日志不再出现“队友/敌方/敌人/忠臣/反贼/内奸/同阵营/盟友/己方”等可反推隐藏身份的措辞（改为“对方/友方/其他角色/同势力角色”等中性表述）；结算面板（`本 局 结 算`）之后仍正常揭示全部身份。
- **快照 `SGS_SNAPSHOT 3`**：`g` 行新增 `omniscientAI`，`pflags` 行末尾新增 `lordStance`；加载校验 `lordStance ∈ [-100,100]`、`omniscientAI ∈ {0,1}`；旧版本（v2 及更早）快照被拒绝。

**测试**
- `tests/selftest.cpp`：更新周瑜反间 AI/玩家驱动旧断言以匹配非透视行为；新增 v1.2.8 场景（`--verify` 462 → 532 项）：反间观察者不读源真实花色（同公开状态、不同真实手牌结果相同；明牌偏置与全知确定花色）、身份局 `lordStance` 开局/攻击主公跳反/忠臣救援表忠/目标选择偏好/全知开关切换、5/8 人 AI 对局结算前日志零身份词扫描、快照 v3 保存/恢复 `lordStance` 与 `omniscientAI` 及拒绝 v2/越界 `lordStance`/非法 `omniscientAI` 标志。
- 验证：零警告编译；`smoke_test` 212 项、`sgs_selftest --verify` 532 项、CTest 4/4；全模式 `ai` / `script` fuzz 各 1250 局（250×5）通过。

### v1.2.7（2026-12-18）

**修复**
- 修复 P0-1 全局牌堆计数污染：移除 `src/card.h` 的全局 `g_deckWithMounts` / `CARD_NUM[]` / `CARD_NUM_TOTAL` / `initCardCounts`，改由 `Game` 实例字段 `cardNum[CARD_TYPE_COUNT]`、`cardNumTotal`、`deckWithMounts` 维护；`Game` 构造 / `initDeck()` / `loadSnapshot()` 只更新本实例，AI 记牌（`buildUnknownPoolAll` / `buildUnknownPoolBySuitAll`）、`validateInvariants()`、`showRuleHelp()` 与 `prepareEstimatePool()` 等全部改读当前实例数据，不同牌堆配置（153 / 160 张）的多个 `Game` 实例可安全并存。
- 修复 P0-2 `Game::loadSnapshot()` 非事务缺陷：解析后在临时 `Game` 中完成全部角色构建、实例牌堆计数计算与 `validateInvariants()` 校验，全部通过后才整体提交到目标对象；任何解析或不变量失败返回 `false` 时原 `Game` 状态（`saveSnapshot()` 逐字节）与原 `turnBoundaryHook` 保持不变；成功加载后清理旧 `turnBoundaryHook`。`SGS_SNAPSHOT 2` 格式保持兼容。

**改进**
- `src/card.h` 保留无全局副作用的纯计算辅助函数 `computeCardCounts(bool, int[], int&)` 与 `deckRedCount(bool withMounts)`；`src/ai.h` 的未知牌池辅助函数显式接收当前 `Game` 的牌堆计数 / 坐骑配置。
- `tests/smoke_test.cpp` 同步改为读取 `Game` 实例牌堆计数（仍为 212 项检查）。

**测试**
- `tests/selftest.cpp` 的 `--verify` 新增 40 项回归检查（422 → 462）：并存 153 / 160 牌堆 `Game` 双向初始化顺序的不变量与计数隔离；拒绝重复 `uid`、截断、非法体力、不同牌堆配置且损坏的快照后，目标 `Game` 的 `saveSnapshot()` 逐字节不变、不变量通过、`turnBoundaryHook` 不受影响；合法 160 张快照加载到 153 张目标后 round-trip 一致且实例计数同步更新。
- 验证：零警告编译；`smoke_test` 212 项、`sgs_selftest --verify` 462 项、CTest 4/4；全模式 `ai` / `script` fuzz 各 1250 局（250×5）通过。

### v1.2.6（2026-12-18）

**文档：AI 交接文档**
- 新增根目录 [`HANDOFF.md`](HANDOFF.md)：面向接手 AI/开发者的完整交接文档（当前状态、快速上手与命令、架构与统一入口、不变量/快照/确定性约定、规则实现现状、测试与 CI/发布流程、已知问题清单与探针结论、下一步路线、扩展配方、版本提交规范）。
- 本版仅文档变更，不改变规则行为与测试结果（`smoke_test` 212 项、`sgs_selftest --verify` 422 项）；同步修正 README 目录表、袁术/大乔旧说明中的过期描述。

### v1.2.5（2026-12-18）

**新增：周瑜（英姿 / 反间）**
- 补齐标准版武将周瑜（吴 · 3 血，主动技能快捷键 `f`）：注册表扩展至 28 名武将，标将池 27 名具名武将（下标 1~27）。
- 【英姿】：摸牌阶段，你可以额外摸一张牌（AI 必发动，玩家确认）。
- 【反间】：出牌阶段限一次，令一名其他角色选择一种花色，然后该角色获得你的一张手牌并展示之，若花色不吻合则你对其造成 1 点伤害；目标 AI 选择周瑜手牌中数量最多的花色，周瑜 AI 给出异色且保留价值最低的牌并仅在拥有至少两种花色时发动；展示牌记入所有其他角色的明牌记忆。
- 状态与快照：新增 `Player::fanjianUsed`（回合开始时重置），`SGS_SNAPSHOT` 升级为 **2**（快照保留反间状态与展示明牌记忆）。
- 自检：新增周瑜注册/标将池、英姿摸牌、反间 AI 命中/花色吻合/每回合限一次/无手牌边界/快照 round-trip 场景（`--verify` 422 项）。
- 发布稳健性：`release` 任务仅依赖 Linux、Windows 构建测试成功，立即发布 Windows zip 与 Linux tar.gz（不等待 macOS runner，排队被取消也不阻塞）；macOS 构建成功后由 `attach-macos` 任务补传 macOS tar.gz（重跑成功同样可补传）。

### v1.2.4（2026-12-18）

**修复**
- 修正 CI 打包步骤：先将三平台二进制与 `README.md` / `build-guide.txt` / `CONTRIBUTING.md` 复制到暂存目录再压缩，避免 `tar -C build` 使文档路径失效；三个归档内文件均直接位于根目录，解压即可运行 `sgs(.exe)`。

### v1.2.3（2026-12-18）

**构建产物自动发布与版本记录**
- 新增 `VERSION` 文件（当前 `1.2.3`）与 `scripts/release_notes.py`（从本更新日志提取对应版本内容作为 Release 说明）。
- GitHub Actions 在 Linux（GCC/Clang + ASan/UBSan）、macOS、Windows MinGW 构建与全部测试通过后，由 `release` 任务自动发布/更新 GitHub Release（标签 `vVERSION`）：
  - `sanguosha-mini-windows-x64.zip`：`sgs.exe`、`sgs_selftest.exe`、`smoke_test.exe` 与文档；
  - `sanguosha-mini-linux-x86_64.tar.gz`：`sgs`、`sgs_selftest`、`smoke_test` 与文档；
  - `sanguosha-mini-macos-<arch>.tar.gz`：同上（按 runner 架构命名）。
- 约定：每次更新同步 `VERSION` 与 README 更新日志，推送到 `main` 即触发 CI 与 Release 产物刷新。

### v1.2.2（2026-12-18）

**新增：5 / 8 人身份局与【方天画戟】**
- 新增 `ModeIdentity(5)`「身份局·5人」与 `ModeIdentity(8)`「身份局·8人」：军争 160 张牌堆（含坐骑）、每人 4 张开局、身份分配（1 主 1 忠 2 反 1 内 / 1 主 2 忠 4 反 1 内）、主公体力上限 +1；主公身份公开，其余显示「身份未知」，结算面板揭示全部身份。
- 身份胜负四口径：主公+忠臣胜 / 反贼胜 / 内奸胜 / 全员阵亡平局；主公阵亡后立即终止出牌阶段与后续回合流程。
- 多人结算推广：`sameTeam` 按身份阵营判定；【南蛮入侵】【万箭齐发】【桃园结义】【五谷丰登】【铁索连环】【借刀杀人】、濒死求援、AI 阵营评分均支持 N 人；静默模拟按阵营统计胜场。
- 新增【方天画戟】：使用最后一张手牌【杀】（含【武圣】【龙胆】等手牌转化）可额外指定至多 2 名合法目标；玩家自选、AI 只追加敌方；用装备区武器本身转化时不触发。
- 自检：新增身份局分布/同阵营/胜负口径/多人锦囊/5&8 人多种子完整结算、方天画戟场景；快照等价、录制回放与同种子重放扩展至全部 5 种模式（`--verify` 382 项）。

### v1.2.1（2026-12-18）

**AI 装备区评估、失败输入自动缩小与贡献规范**
- 新增 `aiEquippedCardKeepValue()` 统一评估装备槽价值：【制衡】会弃置“手牌有更强同槽装备”的旧武器/防具（并保留受伤时换【白银狮子】回血）；【奇袭】可评估并使用装备区黑色牌；【国色】无合适方块手牌时回退方块装备。
- 自检输入录制/回放：`ScriptedInput` 记录每条动作（菜单选择 / 原始命令词），`ReplayInput` 按动作序列重放；`script` 策略失败时自动 delta-debug（ddmin）缩到 1-minimal，失败制品新增 `input.txt` 与 `input_min.txt`。
- 新增【刚烈】【反馈】“伤害来源为自身”不触发的守卫与回归场景。
- 新增 `CONTRIBUTING.md`（Conventional Commits、分支与 PR 流程、检查清单、代码风格、扩展放置指南）与 `.github/pull_request_template.md`。

### v1.2.0（2026-12-18）

**初始发布基线**
- 工程结构：`game.cpp` 按职责拆为 `game_core / game_target / game_turn / game_play / game_cards / game_skills` 六个模块；源码与文档统一 UTF-8（Windows 控制台切代码页 65001）；新增 CMake 与 GitHub Actions（Linux GCC/Clang + ASan/UBSan、macOS、Windows MinGW）；Makefile 支持 `test` / `fuzz` / `clean` 与头文件依赖跟踪。
- 确定性：新增 `src/rng.h`（xoshiro256** + 拒绝采样 + 自实现 Fisher-Yates 洗牌 + `deriveSeed`）；`Game(seed)` 持有 RNG，每局独立种子，可单局重放。
- 可验证性：`Game::validateInvariants()` 校验物理牌数与各牌型守恒、实体牌 `uid` 唯一、手牌账本守恒、体力范围、座位/队伍/主公、明牌记忆一致，失败抛 `InvariantViolation` 快速失败；新增实体牌身份 `samePhysicalCard()` 与虚拟牌 `physType` / `physicalCard()` 还原。
- 自检系统 `sgs_selftest`：`--verify`（RNG、故障注入、同种子重放、官方规则场景矩阵）、`--fuzz --policy ai|script`（AI 自对弈与随机玩家输入）、`--replay`、失败制品落盘与复现命令。
- 状态快照 `src/snapshot.cpp`：`saveSnapshot()` / `loadSnapshot()` 版本化文本格式、parse-don't-validate、加载即校验不变量；`Game::runLoop()` 可从完整回合边界续跑，自检含“快照→恢复→续跑逐字节等价”变形测试。
- 规则修复（按官方 FAQ）：1v1 同归于尽判平局；【国色】等虚拟牌离场还原实体牌型与牌名；【反馈】拿【白银狮子】原主回血；【离间】AI 过滤【空城】；【刚烈】伤害不误触发【奸雄】；【火攻】可对在自己使用（非最后手牌）且目标空手时失效；【集智】包含【无懈可击】；【洛神】走正式判定流程并可被【鬼才】改判；【制衡】【急救】【奇袭】【国色】可用装备区对应牌；【武圣】可用装备区红色牌当【杀】（主动/响应/借刀，用掉武器本身时不计其范围与效果）；【流离】弃置武器后按弃置后的攻击范围计算目标。
- 边界防护：移除手牌/选牌/装备/弃牌/取牌入口统一校验；AI 未知牌池按实体牌型扣减；明牌记忆按 `uid` 去重与清理。

## 目录结构

| 文件 | 职责 |
| --- | --- |
| `src/card.h` | 牌的枚举、名称/花色/点数工具、官方牌堆定义（`DECK` 153 张 + `MOUNT_DECK` 7 张坐骑）、**声明式 `CardMeta` 元数据表 `CARD_META[41]`（名称/分类/武器射程与评分/防具评分/锦囊距离/响应牌属性，`static_assert` 锁定；`cardNameOf`/分类/`weaponRangeOf`/`weaponRank`/`armorRank`/`trickUseRange` 全部查表）**、无全局状态纯计算辅助（`computeCardCounts` / `deckRedCount`）、虚拟牌实体牌型（`physType`/`physicalCard`）、实体牌 `uid` 精确匹配（`samePhysicalCard`） |
| `src/rng.h` | 跨平台确定性随机源：`xoshiro256**` + 拒绝采样 `below()` + Fisher-Yates 洗牌 + `deriveSeed()`；不依赖标准库分布/洗牌实现 |
| `src/console.h` / `console.cpp` | 控制台输入输出抽象：`ConsoleInput` 接口（脚本化随机输入可注入）、`ScopedCoutCapture` 输出捕获 RAII、**`EventSink`/`ConsoleEventSink`/`NullEventSink` 输出事件通道、`NullStreambuf` 零拷贝空缓冲、`ScopedSilentOutput`/`isOutputSilent()` 零开销静默输出（v1.4.0）** |
| `src/player.h` / `player.cpp` | 角色状态：手牌、`std::optional<Card>` 装备槽、队伍、`knownOppOwner` 明牌牌主、`gainCard()` 统一入牌、`takeHandCardAt()` 边界检查与手牌账本、手牌展示顺序 `handDisplayOrder`、响应与伤害结算 |
| `src/general.h` | 武将接口与注册表公共头：`enum SkillFlag : std::uint64_t`（37 个技能/性别位标志）与 `General::skillFlags()` 单一虚函数、37 个非虚内联转发器（`isX()/hasX()/isFemale()` 调用点不变，v1.4.0）、`StandardGeneral`、27 个具名武将工厂声明 `createGeneralXxx()`、`GeneralRegistry`、`GeneralPoolRegistry`（标将池 27 名具名武将，`drawFromPool()` 不重复随机抽样）；具体派生类定义位于各势力文件 |
| `src/general.cpp` | 武将公共模块：`General` 基类默认实现（`onShaTargeted`/`useActiveSkill`）、`GeneralNone`（0 号无名占位）、`GeneralRegistry::Holder`（按固定 0..27 顺序调用各势力工厂注册）与 `holder()`、`GeneralPoolRegistry::drawFromPool` |
| `src/general_shu.cpp` | 蜀势力 8 名武将（关羽/张飞/赵云/马超/黄忠/诸葛亮/刘备/黄月英）的类定义、技能实现与工厂函数（下标 1,2,3,4,5,13,21,22） |
| `src/general_wu.cpp` | 吴势力 8 名武将（孙权/甘宁/黄盖/陆逊/大乔/孙尚香/吕蒙/周瑜）的类定义、技能实现与工厂函数（下标 6,7,8,16,19,23,24,27） |
| `src/general_wei.cpp` | 魏势力 7 名武将（甄姬/郭嘉/曹操/张辽/夏侯惇/司马懿/许褚）的类定义、技能实现与工厂函数（下标 9,10,11,12,15,17,18） |
| `src/general_qun.cpp` | 群势力 4 名武将（吕布/袁术/华佗/貂蝉）的类定义、技能实现与工厂函数（下标 14,20,25,26） |
| `src/mode.h` / `mode.cpp` | 模式接口与「1v1 单挑 / 无限火力 / 2v2 团队战 / 5 人、8 人身份局」；`ModeRegistry` 用 `unique_ptr` 持有，胜负判定按队伍或身份阵营 |
| `src/ai_view.h` | **编译期防透视只读公开视图（v1.4.0）**：`PublicPlayerView`（公开状态 + 手牌张数 + `revealedIdentity`，不含存活他人手牌牌面与隐藏身份）与 `PublicGameView`（`self()`/`selfHand()`/`knownOppHand()`/`playerBySeat()`/`allPlayers()`/`discardPile()`/距离射程/`roleBeliefs()`/`buildUnknownSuitPool()`）；`estimateRedCardProb`/`aiPickFanjianSuit`/`aiHuogongKnownSuit`/`knownOppCount` 经其读取公开数据 |
| `src/controller.h` / `controller.cpp` | **`PlayerController` 策略层（v1.4.0）**：`HumanConsoleController`（转发控制台交互）与 `AiController`（按 `Player::aiDifficulty` 分派出牌/无懈/弃牌深度）；`Game::controllerFor(Player*)`；3 档难度 `AI_CASUAL`/`AI_STANDARD`/`AI_TACTICAL`（定义于 `player.h`） |
| `src/ai.h` / `ai.cpp` / `ai_play.cpp` | AI 策略层（v1.4.0 升级）：`ai.h`（`RoleBelief`、未知牌池 `buildUnknownPoolAll`、超几何概率、装备/坐骑/保留/拆牵估值、`IgnoreArmorGuard`）、`ai.cpp`（精确贝叶斯 3 维身份信念 `computeRoleBeliefs` + `RoleBelief` 状态版本号缓存 `cachedRoleBeliefs`/`computeRoleBeliefsUncached`、公开红牌概率 `estimateRedCardProb`、无懈三档分派 `aiShouldUseWuxie`、酒杀评估与连招、五谷/弃牌协同估值、基础弃牌 `aiPickDiscardIndexBasic`、火攻/威胁/群体锦囊评估）、`ai_play.cpp`（决斗/苦肉/制衡/奇袭、基于 `AiActionKind`/`AiCandidate` 的 EV 评分器 `aiPlayPhaseCore`、休闲简化循环 `aiPlayPhaseCasual` 与入口分派 `aiPlayPhase`） |
| `src/game.h` | `Game` 规则内核接口（`Game(seed)` 可复现构造、`Rng rng`、`randomInt`、`validateInvariants`、`InvariantViolation`）、`DamageSourceGuard` / `DamageContextGuard`（伤害来源与伤害牌 RAII 上下文）、`dealSkillDamage` 统一技能/环境伤害入口、私有 `SnapshotStagingTag` 轻量 staging 构造声明、`GameMode` 钩子接口与座次/目标/结算相关声明 |
| `src/game_core.cpp` | 规则内核·核心：确定性构造/析构（含 `SnapshotStagingTag` 轻量构造：不建默认 Player、不洗牌牌堆）、座位与队伍、距离与攻击范围、牌堆（实体牌 `uid` 分配）、判定翻牌（含【鬼才】【天妒】）、选将/选模式、开局、主循环与结算面板、状态不变量自检 `validateInvariants`、`DamageContextGuard`/`DamageSourceGuard` 与 `dealSkillDamage` 实现 |
| `src/game_target.cpp` | 规则内核·目标与 AI 辅助：`resolveWuxie`、`legalTargets`、目标选择（玩家/AI）、2v2 群体锦囊期望评估、威胁评估、`aiKeepValue`、对手技能判定标识 |
| `src/game_turn.cpp` | 规则内核·回合流程：濒死求桃与救援、回合开始/结束、判定阶段（延时锦囊、闪电传递与无来源雷伤） |
| `src/game_play.cpp` | 规则内核·出牌交互：状态面板、规则速查、出牌阶段直选与快捷键、玩家选牌辅助、弃牌阶段、拆/牵/装备取牌与移动、装备与菜单 |
| `src/game_sha.cpp` | 规则内核·【杀】结算链路（v1.2.11 拆出）：`shaStrike`（流离/雌雄双股剑/贯石斧/青龙偃月刀/古锭刀/寒冰剑/麒麟弓/仁王盾/藤甲等）、`useZhangba`、`collectConvertSha`/`useShaWithCard`/`useConvertSha`、`pickExtraShaTargets`（方天画戟多目标）、`useSha` |
| `src/game_cards.cpp` | 规则内核·卡牌结算：`consumeHandCard` 统一出牌入口、基本牌/锦囊/装备/坐骑效果、`duelLoop`（决斗）、铁索连环与重铸；`src/game_sha.cpp` 专注【杀】与武器/防具链路 |
| `src/game_skills.cpp` | 规则内核·武将与身份：制衡/苦肉/奇袭/国色/仁德/结姻/青囊/离间等主动技能、主公技（激将/护驾/救援）、身份分配与胜负、拼点、枭姬/空城/无双等技能查询 |
| `src/snapshot.cpp` | 状态快照/恢复：`Game::saveSnapshot()` / `Game::loadSnapshot()`，格式 **`SGS_SNAPSHOT 5`**（`g` 18 键 / `pflags` 26 键自描述 `key=value`，新增 `aiDifficulty`；经 `KvOut`/`KvIn` 严格校验必填键恰好一次/未知键/非法布尔/整型范围，拒绝旧版 1/2/3/4 与未来版本）；`loadSnapshot()` 用轻量 `Game staging(SnapshotStagingTag{})` 构建并校验后整体提交，失败不改原对象与 `turnBoundaryHook`，提交成功刷新 `beliefEpoch` 信念缓存，保留 rng/uid/明牌记忆/虚拟牌 physType 等全部状态 |
| `src/simulation.h` / `simulation.cpp` | AI vs AI 静默模拟 N 局（`ScopedSilentOutput` 零开销吞输出；统计武将胜率、平均回合数、队伍或身份阵营胜率） |
| `src/main.cpp` | 主菜单：开始对局 / 静默模拟 / 退出 |
| `tests/smoke_test.cpp` | 冒烟回归测试（牌堆守恒、实体牌 uid、明牌记忆、同归于尽平局、国色实体牌还原、反馈拿白银狮子回血、边界防护、不变量自检等） |
| `tests/selftest_common.h` | `sgs_selftest` 公共夹具头：`InputAction`/`ScriptedInput`/`ReplayInput`/`ScopedConsoleInput`、`VerifyResult`、`runGameWithInput`/`runGameCaptured`/`runGameSilent`（零开销静默运行）、快照探针与 `SGS_SNAPSHOT 5` 键值行损坏构造辅助（`snapshotReplaceField/RemoveField/AppendField/SetVersion`、`corruptSnapshot*`）、`takeCardMatching`/`findGeneral`/谓词、`setupIdentity5/8`、`shrinkActions` 等（均为 `inline`） |
| `tests/selftest.cpp` | 自检可执行 `sgs_selftest` 主入口：CLI（`--verify` / `--fuzz` / `--bench` / `--bench-ab` / `--replay`）、RNG、不变量故障注入、**回合边界快照→恢复→续跑的变形测试与事务回归**、`SGS_SNAPSHOT 5` 键值快照专项（含 `aiDifficulty` 全字段 round-trip / 严格校验 / 版本 1/2/3/4/99 拒绝）、输入录制回放与 ddmin 缩小、多模式量化基准、镜像 A/B 难度评测 `--bench-ab`、静默 fuzz 与失败落盘捕获、复现命令，并调用六个子套件 |
| `tests/selftest_rules.cpp` | 规则场景矩阵（一）：基础规则/武将/方天画戟/周瑜/v1.2.8 公开信息视角/v1.2.11 伤害上下文守卫与 `dealSkillDamage`/v1.2.12 `GeneralRegistry` 0..27 顺序锁定 |
| `tests/selftest_rules_faq.cpp` | 规则场景矩阵（二）：v1.2.9 官方 FAQ 扩展（杀链路、武器/防具/技能组合矩阵、周瑜全边界与拼点） |
| `tests/selftest_identity.cpp` | 身份局场景矩阵：5/8 人身份分配、胜负口径、群体锦囊、主公技/伪帝、主公阵亡中止与终局全口径 |
| `tests/selftest_ai.cpp` | AI 策略专项套件（v1.2.13 / v1.3.0）：方天多人估值、白银狮子/枭姬/连营/连弩换装联动、酒杀不浪费与斩杀线、无懈留牌自保与濒死救友、明牌火攻必中、华佗急救非透视、安全溢出防弃、多人五谷评估、延时锦囊叠加、吃桃时机、EV 动作排序、精确贝叶斯 3 维身份信念、弃牌协同、内奸控场与日志零泄密复检 |
| `tests/selftest_audit.cpp` | 全量官方 FAQ 深度审计套件（v1.2.14）：判定 LIFO 与闪电传递、国色无懈时机、5 人铁索座次传导、鬼才+天妒、陆逊连营/孙尚香枭姬全路径、濒死求桃座次与 AOE 多濒死、吕蒙克己/张辽突袭/诸葛亮观星/黄忠烈弓/吕布无双/许褚裸衣/袁术庸肆与 `showRuleHelp()` 校准 |
| `tests/selftest_arch.cpp` | **架构专项套件（v1.4.0，`runVerifyArch`）**：`PublicGameView` 防透视与公开数据一致性、`RoleBelief` 缓存一致性与各失效时机、`SkillFlag` 28×37 全量校验、`CardMeta` 41 项全表校验、5 模式 × 3 档难度完整对局不变量、`SGS_SNAPSHOT 5` `aiDifficulty` round-trip/拒绝 v4/v99、`ScopedSilentOutput`/`EventSink` 与静默模拟 |
| `CMakeLists.txt` / `Makefile` / `.gitignore` | CMake 与 Makefile 构建脚本（UTF-8 源码、依赖跟踪、`test`/`fuzz`/`selftest`/`clean` 目标、可选 ASan/UBSan）与忽略规则 |
| `VERSION` / `LICENSE` / `scripts/release_notes.py` / `scripts/check_version.py` | 当前版本号（`1.4.0`）、MIT 开源许可、发布说明生成脚本与版本门禁校验脚本（CI `version_check` job 运行） |
| `HANDOFF.md` | AI 交接文档：现状、架构入口、命令、不变量、全部 P0/P1/P2 闭环记录与扩展配方 |
| `.github/workflows/ci.yml` | GitHub Actions（全 Node 24：`checkout@v7`、`upload-artifact@v7`、`download-artifact@v8`、`setup-msys2@v2`）：`version_check` 版本门禁、Linux GCC/Clang（ASan+UBSan）、macOS、Windows MinGW（含 DLL 零依赖门禁）多平台构建与自动 Release |

## 参与贡献

欢迎提交 Issue / PR！提交前请阅读 [`CONTRIBUTING.md`](CONTRIBUTING.md)（提交信息遵循 Conventional Commits、PR 检查清单、规则依据与测试要求）。

## 构建与运行

源码与文档统一为 UTF-8；Windows 控制台运行时切换到代码页 65001。Windows MinGW 构建默认静态链接 MinGW 运行时库（`Makefile` `SGS_STATIC ?= 1` / `CMake` `SGS_MINGW_STATIC=ON`），产出的 `sgs.exe` 可直接在未安装 MSYS2/MinGW 的 Windows 电脑独立运行，无需额外拷贝 `libgcc_s_seh-1.dll` / `libstdc++-6.dll` / `libwinpthread-1.dll`。

```bash
make                 # MinGW-w64 / Linux：生成 sgs(.exe)
make test            # smoke_test 冒烟回归 + sgs_selftest --verify + 小规模 ai/script fuzz
make fuzz            # 自检 fuzz（默认每模式 20 局 AI 自对弈）
make run             # 编译并运行 ./sgs
make clean           # 清理 build/、可执行文件与测试程序

# 或 CMake（推荐，CI 同款）
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
# Linux/macOS 开启 ASan+UBSan：加 -DSGS_SANITIZE=ON
```

## 自检系统 sgs_selftest

```bash
./sgs_selftest --verify                               # 自检：RNG 确定性、故障注入断言、同种子重放逐字节一致
./sgs_selftest --fuzz --games 500 --mode all --policy ai --seed 1
./sgs_selftest --fuzz --games 500 --mode all --policy script --seed 1
./sgs_selftest --bench --games 200 --mode all --seed 20261300
./sgs_selftest --bench --games 200 --mode identity5 --seed 20261300 --omniscient
./sgs_selftest --bench-ab --games 100 --mode duel --seed 20261400    # 镜像 A/B：TACTICAL vs CASUAL / STANDARD
./sgs_selftest --bench-ab --games 100 --mode team --seed 20261400
./sgs_selftest --replay <gameSeed> --mode duel|barrage|team|identity5|identity8 --policy ai|script --out failures
```

`--verify` 当前共 **1380 项检查**（含五种模式快照变形测试、P0-1/P0-2 实例隔离与快照事务回归、身份局/方天画戟/周瑜技能/官方 FAQ 规则边界矩阵、v1.2.8 反间非透视/身份局公开信念/日志脱敏/快照场景、v1.2.9 方天流离/酒增伤/武器防具组合/周瑜与拼点/5&8 人多人结算与主公技/终局口径回归、v1.2.11 `DamageContextGuard` 嵌套恢复与 `dealSkillDamage` 不误触发【奸雄】回归、v1.2.12 `SGS_SNAPSHOT 4` 键值快照全字段 round-trip/严格键值校验/版本拒绝与 `GeneralRegistry` 0..27 顺序锁定、v1.2.13 AI 装备联动/酒杀/无懈/明牌火攻/内奸控场与日志零泄密专项、v1.2.14 全量官方 FAQ 深度审计与规则速查校准、v1.3.0 华佗急救非透视/安全防弃/多人五谷/延时叠加/吃桃时机/EV 动作评分/精确贝叶斯 3 维身份信念/弃牌协同专项、**v1.4.0 架构专项：`PublicGameView` 防透视、`RoleBelief` 版本号缓存与刷新、`SkillFlag` 28×37、`CardMeta` 41 项、3 档 AI 难度全模式完整对局、`SGS_SNAPSHOT 5` `aiDifficulty` 与拒绝 v4/v99、`ScopedSilentOutput`/`EventSink` 静默输出**、输入录制回放与 delta-debug 合成测试）。自检源码按职责拆分为 `tests/selftest.cpp`（核心/CLI/基准）、`tests/selftest_rules.cpp`、`tests/selftest_rules_faq.cpp`、`tests/selftest_identity.cpp`、`tests/selftest_ai.cpp`、`tests/selftest_audit.cpp`、`tests/selftest_arch.cpp` 与公共头 `tests/selftest_common.h`。

- **确定性**：每局使用 `Game(seed)` 自有 `Rng`（xoshiro256** + 拒绝采样 + 自实现洗牌），洗牌/选将/判定/随机选牌全部可复现。
- **不变量与快速失败**：`Game::validateInvariants()` 在发牌后、每回合结束与终局执行；失败抛 `InvariantViolation`（普通游戏未捕获即快速失败，自检捕获后落盘）。检查项：牌数守恒（按实体牌型）、`uid` 唯一、手牌账本守恒 `totalDrawn+gainedCount-totalUsed==handCards.size()`、`leftByType` 汇总一致、体力范围、座位/队伍/主公、明牌记忆无重复/无过期。
- **探索策略**：`--policy ai`（全 AI 自对弈）与 `--policy script`（`ScriptedInput` 随机菜单编号/快捷键/取消/垃圾输入/EOF，覆盖真人交互路径）。
- **失败制品**：`failures/<mode>-<policy>-<seed>/report.txt`（含错误、masterSeed、复现命令）与 `transcript.txt`（完整对局输出）；`--replay` 单局复现。
- **测试测试器**：`--verify` 对 `validateInvariants` 注入缺牌、重复 uid、账本漂移、体力越界、幽灵/重复明牌记忆等故障，确认必被拦截。
- **快照/恢复变形测试**（`--verify` 内置）：`Game::runLoop()` 在每次完整回合边界调用可选 `turnBoundaryHook`；测试在第 1/2/3 个回合边界保存快照并中断，再用 `Game(0).loadSnapshot()` 恢复到全新对象、`runLoop()` 续跑，断言**中断前缀 + 续跑输出 == 不中断整局输出（逐字节）**、快照 round-trip 稳定、恢复后通过不变量校验。覆盖全部 5 种模式（1v1 / 无限火力 / 2v2 / 5 人身份局 / 8 人身份局），含虚拟【乐不思蜀】、明牌记忆牌主指针、横置/装备/账本等状态；损坏快照（乱码/未来版本/截断/重复 uid）必须被 `loadSnapshot` 拒绝。
- **规则场景矩阵**：`--verify` 覆盖火攻自攻、集智无懈、洛神判定+鬼才改判、制衡白银狮子、急救红装备、奇袭/国色装备转化、武圣装备区红牌（主动/响应/借刀、朱雀扇本体不计武器效果）、流离弃武器后的攻击范围、铁索+藤甲传导、刚烈/反馈对自伤的防递归守卫、AI 装备区评估、方天画戟最后手牌多目标、周瑜【英姿】额外摸牌与【反间】花色判定/明牌记忆/快照等官方 FAQ 场景。
- **输入录制 / 回放 / 自动缩小**：`ScriptedInput` 记录每条动作（菜单选择 / 原始命令词）；`ReplayInput` 可按动作序列重放同一局（`--verify` 断言回放与原始运行逐字节一致）。`script` 策略失败时自动用经典 **delta-debug（ddmin）** 把录制输入缩到 1-minimal，失败制品额外输出 `input.txt`（原始）与 `input_min.txt`（最小复现）并在报告中给出动作数；`shrinkActions` 有合成谓词单测。

- **AI 装备区评估**：`aiEquippedCardKeepValue()` 统一评估装备槽价值——制衡会换掉“手牌有更强同槽装备”的旧武器/旧防具与受伤时的【白银狮子】；奇袭在黑色手牌没有更划算选择时会用装备区黑牌当【过河拆桥】；国色优先用方块手牌，没有时回退到方块装备。
- **身份局场景**：5 人/8 人身份分布与主公体力上限 +1、身份同/敌方判定、四种胜负口径、多人【南蛮入侵】【桃园结义】、方天画戟最后手牌额外目标、5/8 人多种子完整 AI 结算，均已纳入 `--verify`。

## 武将池与选将（标将池随机 5 选 1）

- 具名武将（关羽 / 张飞 / 赵云 / 马超 / 黄忠 / 孙权 / 甘宁 / 黄盖 / 甄姬 / 郭嘉 / 曹操 / 张辽 / 诸葛亮 / 吕布 / 夏侯惇 / 陆逊 / 司马懿 / 许褚 / 大乔 / 袁术 / 刘备 / 黄月英 / 孙尚香 / 吕蒙 / 华佗 / 貂蝉 / 周瑜，注册表下标 1~27）通过 `StandardGeneral::inStandardPool()` 标记进入 **「标将池」**（共 27 名）；占位用的「无名武将」（下标 0）不进池。
- 开局选将时，`Game::chooseGenerals()` 调用 `GeneralPoolRegistry::drawFromPool(standard(), 5)` 用 Fisher-Yates 洗牌**随机抽取 5 名互不重复的候选**，玩家从 5 名中选 1（输入 1~5；输入流结束或无效时默认第 1 个候选），并显示每名候选的体力上限与技能说明。
- 其余角色（1v1 的电脑、2v2 的三个 AI 座位）同样从标将池中随机选取，且**不与已被选走的武将重复**；池子被选空时才退回全体候选。全 AI 的「静默模拟」与压力测试也自动走标将池选将。
- 扩展方式：把新武将改为继承 `StandardGeneral`（覆盖 `inStandardPool()` 返回 true）即自动进入标将池；也可用 `GeneralPoolRegistry::registerPool()` 登记新的自定义武将池。

## 游戏模式（5 种）

| 模式 | 座次与牌堆 | 核心规则 |
| --- | --- | --- |
| 1v1 单挑 | 2 座，先手 3 张 / 后手 4 张；153 张（无坐骑） | 每回合摸 2 张，出【杀】限 1 次，弃牌上限 = 体力（至少 1） |
| 无限火力 | 2 座，先手 2 张 / 后手 4 张；153 张（无坐骑） | 每回合摸 3 张，出【杀】不限次，弃牌上限 = 体力 + 1 |
| 2v2 团队战 | 4 座（1/4 蓝队，2/3 红队），1 号 3 张 / 2、3 号 4 张 / 4 号 5 张；160 张（含 7 坐骑） | 一队全灭则另一队获胜；群体锦囊与救援按队伍与座次结算；AI 具备队友协同意识 |
| 身份局·5 人 | 5 座，每人 4 张；160 张（含 7 坐骑） | 1 主 1 忠 2 反 1 内；主公体力上限 +1；主公身份公开、其余隐藏并在结算面板揭示；AI 默认使用公开信息信念（`lordStance`）决策且日志脱敏 |
| 身份局·8 人 | 8 座，每人 4 张；160 张（含 7 坐骑） | 1 主 2 忠 4 反 1 内；其余口径同 5 人身份局 |

- **距离与座位显示**：按存活座位顺/逆时针较小距离计算，阵亡角色不计入距离；进攻马（`-1`：赤兔/大宛/紫骍）使自己到他人距离 `-1`，防御马（`+1`：绝影/的卢/爪黄飞电/骅骝）使他人到自己距离 `+1`；状态栏顶部实时显示座位环与距离/可杀标记。
- **目标选择与多人结算**：【南蛮入侵】【万箭齐发】【桃园结义】【五谷丰登】【铁索连环】【借刀杀人】【方天画戟】多目标【杀】及濒死求桃均按行动顺序（从当前回合角色开始）结算；身份局主公阵亡立即中止后续结算。

## 铁索连环规则（对齐官方规则集 3.0）

- **使用**：出牌阶段选择 1~2 名角色（可含自己），对每名目标分别「横置 / 重置」；【无懈可击】按目标逐个结算。
- **重铸**：弃置此牌并摸 1 张，**不视为使用**（不触发【集智】、不能也不须被【无懈可击】响应）。
- **属性伤害传导**：处于连环状态的角色受到非连环属性伤害（火焰 / 雷电）时，**先解除自身连环状态**，完成濒死与受伤后技能结算后，从**当前回合角色**开始按座次顺序依次对其他仍处于连环状态的角色传导同等点数、同属性的伤害：
  - 传导基值固定为起点角色实际受到的伤害值；各被传导角色的【藤甲】+1 /【白银狮子】锁 1 仅修正自己，不改变后续传导基值；
  - 即使起点角色阵亡，连环仍继续触发（身份局主公阵亡导致胜负已分时立即中止后续传导）；连环伤害不再二次传导，普通伤害不传导也不解除横置。

## 操作说明（出牌阶段）

- 手牌面板按「基本牌 → 锦囊牌 → 装备牌 → 响应牌」分组编号 `1~N`，**直接输入编号**即可打出对应手牌；不可用牌给出原因且不消耗。
- 通用快捷键：`z` 【丈八蛇矛】两牌当杀、`s` 武将转化（【武圣】/【龙胆】）当杀、`h` 规则速查、`0` 结束出牌。
- 武将主动技能快捷键（按当前武将与主公技自动显示，每回合限一次技能在发动后标注「本回合已发动」）：
  - `c` 孙权【制衡】 · `k` 黄盖【苦肉】 · `q` 甘宁【奇袭】 / 华佗【青囊】 · `g` 大乔【国色】 · `r` 刘备【仁德】 · `j` 孙尚香【结姻】 / 主公技【激将】 · `l` 貂蝉【离间】 · `f` 周瑜【反间】。
- 准备/摸牌/结束阶段触发技能（张辽【突袭】、诸葛亮【观星】、甄姬【洛神】、许褚【裸衣】、周瑜【英姿】、貂蝉【闭月】）在对应时机自动询问玩家，AI 自动决策。
- 【闪】【无懈可击】为响应牌，仅在响应时机询问。

## 武将一览（28 名：0 号占位 + 标将池 27 名具名武将）

| 武将 | 势力 | 体力 | 技能与官方规则口径 |
| --- | --- | --- | --- |
| 无名武将 | 群 | 5 | 无技能（0 号占位/测试用，**不进标将池**） |
| 关羽 | 蜀 | 4 | 【武圣】红色牌（手牌或装备区）当【杀】使用或打出；用掉武器本身时不计其攻击范围与武器效果 |
| 张飞 | 蜀 | 4 | 【咆哮】锁定技：出【杀】无次数限制 |
| 赵云 | 蜀 | 4 | 【龙胆】【杀】与【闪】互相转化使用或打出 |
| 马超 | 蜀 | 4 | 【马术】计算距离 `-1`；【铁骑】出【杀】指定目标后判定，红色则不可被【闪】响应 |
| 黄忠 | 蜀 | 4 | 【烈弓】出【杀】指定目标后，目标手牌数 `≥` 自己体力或 `≤` 自己攻击范围时，可令此【杀】不可被【闪】响应 |
| 诸葛亮 | 蜀 | 3 | 【观星】准备阶段观看牌堆顶 `X` 张（`X = min(存活人数, 5)`，低牌堆自动洗回弃牌堆并按总可用张数安全钳制）并重排牌堆顶/底；【空城】锁定技：无手牌时不能成为【杀】或【决斗】的目标 |
| 刘备 | 蜀 | 4 | 【仁德】出牌阶段将任意张手牌交给其他角色（`r`，输入 `0` 结束），本阶段首次给出达 2 张时回复 1 点体力；主公技【激将】需要使/打出【杀】时可令其他蜀势力角色代出（出牌阶段 `j`） |
| 黄月英 | 蜀 | 3 | 【集智】使用非延时类锦囊牌（含【无懈可击】，不含重铸【铁索连环】）时摸 1 张；【奇才】锁定技：使用锦囊无距离限制（【顺手牵羊】【兵粮寸断】不受距离 1 限制） |
| 孙权 | 吴 | 4 | 【制衡】出牌阶段限一次，弃置任意张牌（手牌或装备区）摸等量牌（`c`）；主公技【救援】其他吴势力角色对你使用【桃】时额外回复 1 点体力 |
| 甘宁 | 吴 | 4 | 【奇袭】黑色牌（手牌或装备区）当【过河拆桥】使用（`q`） |
| 黄盖 | 吴 | 4 | 【苦肉】出牌阶段失去 1 点体力并摸 2 张牌，可多次（`k`；体力归零先结算濒死） |
| 陆逊 | 吴 | 3 | 【谦逊】锁定技：不能成为【顺手牵羊】【乐不思蜀】的目标；【连营】失去最后一张手牌时摸 1 张（覆盖使用/打出/响应/弃置/被顺拆/突袭/拼点/装备上场等全路径，阵亡清牌不触发） |
| 大乔 | 吴 | 3 | 【国色】方块牌（手牌或装备区）当【乐不思蜀】置入目标判定区（`g`，仅在目标判定阶段接受无懈，离场还原实体牌）；【流离】成为【杀】目标时弃 1 牌转移给攻击范围内另一名非此【杀】已指定目标的角色（弃武器/进攻马按弃置后范围重算） |
| 孙尚香 | 吴 | 3 | 【结姻】出牌阶段限一次，弃 2 手牌令一名已受伤男性角色与自己各回 1 血（`j`，自己满血亦可发动仅对方回血）；【枭姬】失去装备区里的牌后摸 2 张（覆盖换装/弃置/顺拆/借刀/寒冰剑/麒麟弓/反馈等全路径） |
| 吕蒙 | 吴 | 4 | 【克己】未于自己的出牌阶段内使用或打出过【杀】（含自己出牌阶段决斗打出杀/转化杀/激将；回合外响应杀不影响），可跳过弃牌阶段 |
| 周瑜 | 吴 | 3 | 【英姿】摸牌阶段额外摸 1 张；【反间】出牌阶段限一次，令他人选花色并获得展示你 1 张手牌，花色不符则造成 1 点无伤害牌技能伤害（`f`；AI 目标仅按公开信息估算花色，不透视手牌） |
| 甄姬 | 魏 | 3 | 【倾国】黑色手牌（不含装备区）当【闪】打出；【洛神】准备阶段正式判定（可被【鬼才】改判），黑色获得并可继续，红色停止 |
| 郭嘉 | 魏 | 3 | 【天妒】判定牌生效后获得最终生效的判定牌（含被【鬼才】改判后的新牌）；【遗计】每受 1 点伤害摸 2 张牌并可将其中任意张交给其他角色 |
| 曹操 | 魏 | 4 | 【奸雄】受到有实体伤害牌的伤害后获得该牌（技能/环境伤害不触发，阵亡不触发）；主公技【护驾】需出【闪】时可令其他魏势力角色代出 |
| 张辽 | 魏 | 4 | 【突袭】摸牌阶段可改为不摸牌，获得至多两名有手牌的其他角色的各一张手牌（无人有手牌时优雅回退正常摸牌） |
| 夏侯惇 | 魏 | 4 | 【刚烈】受到有来源且非自身伤害后可判定，非红桃则伤害来源选弃 2 张手牌或受 1 点无伤害牌技能伤害 |
| 司马懿 | 魏 | 3 | 【反馈】受到有来源且非自身伤害后获得伤害来源的一张手牌或装备；【鬼才】任意角色判定牌生效前打出一张手牌代替之（原牌入弃牌堆，同步清理明牌记忆） |
| 许褚 | 魏 | 4 | 【裸衣】摸牌阶段可少摸 1 张，本回合（至回合结束清理）你使用【杀】与【决斗】造成的伤害 `+1` |
| 吕布 | 群 | 4 | 【无双】锁定技：你使用的【杀】需 2 张【闪】抵消；与你【决斗】（含主动/被动/离间）的角色每次需打出 2 张【杀】 |
| 袁术 | 群 | 4 | 【庸肆】锁定技：摸牌阶段多摸 `X` 张、弃牌阶段开始先弃 `X` 张牌（含手牌与装备区，不足则全弃；`X` 为场上存活势力数）；【伪帝】锁定技：视为拥有当前主公的主公技（复制【激将】/【护驾】/【救援】） |
| 华佗 | 群 | 3 | 【急救】回合外将一张红色牌（手牌或装备区）当【桃】使用；【青囊】出牌阶段限一次，弃 1 手牌令一名已受伤角色回复 1 点体力（`q`） |
| 貂蝉 | 群 | 3 | 【离间】出牌阶段限一次，弃 1 牌令两名男性角色决斗（`l`，不经过无懈可击，空城不可为目标）；【闭月】结束阶段开始时摸 1 张 |

## 主公 / 身份局 / 拼点

- **身份与主公**：`Player::identity`（`ID_NONE / ID_LORD / ID_LOYALIST / ID_REBEL / ID_RENEGADE`）；`Game::setLord()` 使主公体力上限 `+1` 并回复 1 点；`Game::assignIdentities()` 按人数分配身份（5 人 `1主1忠2反1内`、8 人 `1主2忠4反1内`），1v1/2v2 保持 `ID_NONE`。
- **主公技**：`hasJijiangActive / hasHujiaActive / hasJiuyuanActive` 同时覆盖主公本人与袁术【伪帝】复制；`askFactionCard` 按座次询问同势力存活角色。
- **身份胜负四口径**：全员阵亡 → 平局；主公存活且无反贼/内奸存活 → 主忠胜；主公阵亡且仅剩内奸存活 → 内奸胜；主公阵亡其余情况 → 反贼胜。主公阵亡立即终止出牌阶段、AOE、方天多目标杀、铁索传导与判定阶段闪电传导。
- **公开信息 AI 与精确贝叶斯信念**：身份局默认 `Game::omniscientAI = false`，AI 基于公开行为积累的 `Player::lordStance`（`[-100, 100]`）与剩余身份槽位经 `Game::computeRoleBeliefs()` 精确枚举 3 维后验概率 `(loyal, rebel, renegade)`，并经 `aiHostility/aiIsAlly/aiIsFoe` 驱动站边、残局槽位消元与内奸期望控场；结算前日志不含身份/阵营泄露词；`omniscientAI = true`（或 `--bench --omniscient`）可切回全知视角便于量化对比。
- **拼点**：`Game::pindian(initiator, target)` 双方各以一张手牌亮出比点数（严格大于则发起者赢，相等或小于则发起者输，拼点牌入弃牌堆，无手牌返回 `-1`）。

## 工程约定

- **零第三方依赖与确定性**：规则内核仅使用 C++17 标准库；随机统一走 `Game::rng`（`xoshiro256**` + 拒绝采样 + Fisher-Yates 洗牌），禁止 `rand()` / `std::shuffle` / `std::uniform_int_distribution` 等跨库不一致接口；`Game` 遵守 Rule of Five，玩家对象由 `unique_ptr` 管理。
- **实体牌身份与虚拟牌**：每张实体牌在 `Game::initDeck` 分配全局唯一 `Card::uid`；比较统一用 `samePhysicalCard()`；【国色】等虚拟牌通过 `physType` 记录实体牌型并在离场用 `physicalCard()` 同步还原牌型与 `name`。
- **可执行不变量（fail-fast）**：`Game::validateInvariants()` 校验座位/队伍/主公唯一、按实例牌堆统计 `Game::cardNum[]` 的物理牌总数与各牌型守恒、`uid` 唯一、手牌账本 `totalDrawn + gainedCount - totalUsed == handCards.size()`、体力范围及明牌记忆 `knownOppHand/knownOppOwner` 一致性。
- **统一入口与守卫**：入牌 `gainCard`、出牌 `consumeHandCard`、移手牌 `takeHandCardAt`、取己牌 `takeOwnCardAt`、选牌 `playerPickHandCard/OwnCard/TypeCard`、伤害上下文 `DamageContextGuard`（有牌/无牌两重载）与技能/环境伤害 `Game::dealSkillDamage`、快照 `SGS_SNAPSHOT 4`（`g`/`pflags` 为 `key=value`，轻量 `SnapshotStagingTag` 事务加载）。
- **交互解耦**：规则内核经 `ConsoleInput` 读取输入，不直接依赖 `std::cin`，便于 `ScriptedInput`/`ReplayInput` 自动化测试与未来前端接入。

## 官方规则核对记录

依据：游卡三国杀官方标准版规则集 3.0、官方 FAQ 及军争卡牌 FAQ。已全部落地并纳入 `--verify` 自动化回归的核心口径：

- **判定与延时锦囊**：判定区严格后置先判（LIFO）；【闪电】未中或被无懈时顺延传递并跳过已有【闪电】的角色（若其他存活角色全有则绕回自己判定区末尾且本回合不重判）；大乔【国色】置入判定区不提前触发【无懈可击】，仅在目标判定阶段生效前询问无懈，且离场还原实体牌型与牌名；司马懿【鬼才】在判定生效前改判，郭嘉【天妒】获得最终生效的判定牌并清理原持牌者明牌记忆。
- **伤害、连环与濒死**：受到伤害先扣血，若处于连环状态受属性伤害先解除自身横置，随后按序结算濒死（`resolveDyingState` 从 `currentTurnPlayer` 起按座次询问全部存活角色，轮到濒死者本人可用桃/酒/急救自救，回复量钳制于 `maxHp`），存活后才触发【遗计】【奸雄】【刚烈】【反馈】，最后从 `currentTurnPlayer` 起按座次传导连环；技能/环境伤害统一走 `dealSkillDamage` 不触发【奸雄】，自身来源不触发【刚烈】【反馈】；1v1 与身份局全员同归于尽均判平局。
- **装备与【杀】链路**：【方天画戟】最后手牌【杀】（含手牌转化杀，不含装备区武器本身转化与【丈八蛇矛】）多目标传入 `shaTargets` 防止【流离】重复指定，【流离】弃武器或进攻马按弃置后范围重算；【青龙偃月刀】追击支持【武圣】/【龙胆】转化并过滤【仁王盾】/【藤甲】且不继承【酒】；【寒冰剑】防止伤害仅弃手牌/装备（不含判定区）且不触发受伤技能；【贯石斧】严格排除自身；【丈八蛇矛】一红一黑为无色杀穿透【仁王盾】；换装先完成槽位与手牌变更再触发【白银狮子】回血与【枭姬】摸牌。
- **武将技能边界**：【火攻】可自攻（非最后手牌，空手失效）；【集智】含【无懈可击】、不含重铸【铁索连环】；【洛神】走正式判定可被【鬼才】改判；【制衡】【急救】【奇袭】【国色】【武圣】均支持装备区对应牌（【倾国】仅限黑色手牌）；【吕蒙·克己】严格限定自己出牌阶段内使用或打出【杀】；【许褚·裸衣】仅持续到本回合结束；【袁术·庸肆】弃牌覆盖手牌与装备区；【诸葛亮·观星】牌堆不足自动洗回弃牌堆并按总可用张数安全钳制；【张辽·突袭】全场无手牌优雅回退正常摸牌。

## 开源许可

本项目采用 [MIT License](LICENSE) 开源许可发布。
