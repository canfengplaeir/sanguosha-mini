# 三国杀 · 极简版 —— AI 交接文档

> **交接基线**：2026-12-20 · 版本 `v1.4.0`（以根目录 `VERSION` 为准）
> **仓库**：https://github.com/canfengplaeir/sanguosha-mini （public，默认分支 `main`）
> **面向读者**：接手本项目的 AI / 开发者。请先完整阅读本文，再读 `CONTRIBUTING.md` 与 `README.md` 的「更新日志」「工程约定」「官方规则核对记录」。
> **文档状态**：本交接文档自包含（工作区 `.workbuddy/memory/` 不随 git 分发，仅作本机辅助记忆）。

---

## 0. 一句话交接

这是一个 **C++17 控制台版《三国杀》极简实现**：已完成官方标准版 25 将 + 袁术 + 五虎补齐（共 28 名注册武将，27 名具名武将进入标将池）、5 种模式（1v1 / 无限火力 / 2v2 / 5 人、8 人身份局）、官方规则 FAQ 口径修正、确定性 RNG、可执行状态不变量、完整状态快照/恢复、以及自带 fuzz / 回放 / 自动缩小的自检程序 `sgs_selftest`。

**当前不做**：联机 / Web 前端 / 新扩展包武将（这是用户明确的边界：先把单机逻辑和地基做扎实；未来若做联机倾向 Web，但当前不涉及）。**全部 P0/P1/P2 项均已闭环完成**：P0-1/P0-2（`v1.2.7`）、P1-3（`v1.2.8`）、P2-7 官方 FAQ 规则边界矩阵（`v1.2.9`）、Windows MinGW 静态链接热修（`v1.2.10`）、架构第一弹（`v1.2.11`）、架构第二弹（`v1.2.12`，P2-5）、AI 逻辑深度进化 + `ai_play.cpp` 拆分 + 800 局基准（`v1.2.13`，P2-6）以及**全量官方 FAQ 深度审计 + 控制台速查校准 + README 历史清理（P1-4）+ CI Node 24 Actions 升级 & MIT LICENSE（P2-8）+ 5000 局高强度 fuzz 收官（`v1.2.14`）**均已签收闭环。

---

## 1. 当前状态快照

| 项目 | 状态 |
| --- | --- |
| 版本 | `VERSION` = `1.4.0`（核心架构解耦：`PublicGameView` 编译期防透视 + `PlayerController` 3 档难度/镜像 `--bench-ab` + `EventSink`/`ScopedSilentOutput` 静默提速 3~5× + `RoleBelief` 版本号缓存 + `SkillFlag` 位标志 & 声明式 `CardMeta` 表；快照升级 `SGS_SNAPSHOT 5` 持久化 `aiDifficulty`；默认 `AI_TACTICAL` 行为与 v1.3.0 逐字节一致；`v1.3.0` 为 AI EV 评分器/精确贝叶斯/弃牌协同；`v1.2.14` 为全量官方 FAQ 深度审计 + 控制台速查校准 + README 历史清理 P1-4 + CI Node 24 Actions & MIT `LICENSE` P2-8 + 5000 局高强度 fuzz；`v1.2.13` 为 AI 逻辑深度进化 + `ai_play.cpp` 拆分 P2-6；`v1.2.12` 为 `SGS_SNAPSHOT 4` P2-5 + 武将势力拆分） |
| 最近 Release | https://github.com/canfengplaeir/sanguosha-mini/releases/tag/v1.3.0 （`v1.3.0` 由推送触发 CI 自动发布；`v1.4.0` 由本次推送触发 CI 自动发布） |
| 分支 | `main`（已推送，工作区干净） |
| 最近已知 CI | `v1.3.0` 全绿发布；`v1.4.0` 推送触发全平台构建测试与 Release |
| 自动化测试 | `smoke_test`：**212 项检查**；`sgs_selftest --verify`：**1380 项检查**；`--bench --games 200 --mode all`（1000 局）、镜像 `--bench-ab`（duel/team 各 400 局）与 3 档难度全模式对局全过；250×5 `ai`/`script` fuzz（各 1250 局，seed `20261225`）零失败零不变量违例；CTest 4/4 全过 |
| 本地工具链 | Windows + MSYS2 MinGW-w64 `g++ 16.2.0`、`mingw32-make`、CMake 4.4.4、Ninja 1.13.2、Git 2.55、GitHub CLI 2.106（`gh auth` 已登录 `canfengplaeir`） |
| 源码规模 | `src/` 32 个文件、`tests/` 9 个文件（新增 `src/ai_view.h`、`src/controller.h/.cpp`、`tests/selftest_arch.cpp`），全部单文件 < 1400 行 |
| 编码 | 全部源码/文档 **UTF-8（无 BOM）、LF**；Windows 运行时控制台切代码页 65001 |

---

## 2. 项目目标与边界

**目标**
1. 忠实还原官方标准版 + 军争基础牌堆规则（以游卡官方规则/FAQ 为准），有规则争议时先查官方 FAQ 再改。
2. 为后续扩展打地基：新增武将 / 卡牌 / 模式、AI 优化、后续可能的 Web 联机，都应尽量在现有可验证架构上增量推进。
3. 借鉴「Lean 式」思路：能写成可执行不变量的约束就写成断言并 fail-fast；随机可复现；改动可回归。

**当前非目标 / 明确边界**
- 暂不做联机、Web 前端、账号/房间系统（用户说未来倾向 Web，但先不碰）。
- 不引入第三方库到规则内核（核心仅标准库；CI 里 CMake + Actions 属工具链）。
- 不一次性重写全部武将/卡牌；采用渐进拆分、兼容测试。

---

## 3. 快速上手

### 3.1 工作目录与构建

工作区已迁至纯 ASCII 路径（原 Downloads 含空格/括号目录已废弃）：

```bash
cd /d/Dev/CppProjects/sanguosha-mini
```

本机**没有 `make`**，用 `mingw32-make`；CMake + Ninja 也可用：

```bash
mingw32-make clean          # 清理 build/、sgs.exe、smoke_test.exe、sgs_selftest.exe
mingw32-make                # 生成 sgs.exe（Makefile 默认用 g++ C++17 -Wall -Wextra -Wshadow -O2）
mingw32-make test           # smoke_test + sgs_selftest --verify + 小规模 ai/script fuzz（提交前必跑）
mingw32-make fuzz           # 默认每模式 20 局 AI 自对弈

# CMake（CI 同款）
rm -rf build-cmake
cmake -S . -B build-cmake -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-cmake
ctest --test-dir build-cmake --output-on-failure     # 4 个测试：smoke_test + verify + 2 个 fuzz
# Linux/macOS 额外严格档：-DSGS_SANITIZE=ON 开启 ASan+UBSan
# Windows MinGW 默认静态链接运行时库（Makefile: SGS_STATIC ?= 1；CMake: -DSGS_MINGW_STATIC=ON），
# 产出的 sgs.exe / smoke_test.exe / sgs_selftest.exe 无需额外拷贝 libgcc/libstdc++/libwinpthread DLL，
# 也不受本机 PATH 中旧版 libstdc++-6.dll 影响。
```

### 3.2 自检程序 `sgs_selftest`

```bash
./sgs_selftest.exe --verify
# 1380 项检查：RNG 确定性、故障注入（确认不变量必报错）、同种子重放逐字节一致、
# 快照→恢复→续跑逐字节等价（覆盖全部 5 模式）、各模式规则/武将/AI 策略/精确贝叶斯信念/全量官方 FAQ 深度审计/架构专项（PublicGameView 防透视、RoleBelief 缓存、SkillFlag/CardMeta、3 档难度、静默输出）、输入录制回放与 ddmin 缩小

./sgs_selftest.exe --bench --games 200 --mode all --seed 20261300
./sgs_selftest.exe --bench --games 200 --mode identity5 --seed 20261300 --omniscient
./sgs_selftest.exe --bench-ab --games 100 --mode duel --seed 20261400   # 镜像难度 A/B
./sgs_selftest.exe --bench-ab --games 100 --mode team --seed 20261400

./sgs_selftest.exe --fuzz --games 250 --mode all --policy ai     --seed 20261225 --out failures
./sgs_selftest.exe --fuzz --games 250 --mode all --policy script --seed 20261225 --out failures
# --mode all|duel|barrage|team|identity5|identity8   --policy ai|script
./sgs_selftest.exe --replay <gameSeed> --mode duel|barrage|team|identity5|identity8 --policy ai|script --out failures
```

- `--policy ai`：全 AI 自对弈。
- `--policy script`：`ScriptedInput` 模拟真人输入（随机菜单编号、快捷键、取消、乱码、EOF），覆盖控制台交互路径。
- 失败制品：`failures/<mode>-<policy>-<gameSeed>/report.txt + transcript.txt`；`script` 策略失败时还会用 delta-debug（ddmin）自动缩到 1-minimal，生成 `input.txt` 和 `input_min.txt`，`report.txt` 给出复现命令。
- 每局使用独立派生种子 `deriveSeed(masterSeed, modeIdx, gameIdx)`，可单局复现。

### 3.3 运行游戏 / 静默模拟

```bash
./sgs.exe
# 主菜单：1=开始对局（再选模式等）；2=AI 静默模拟 N 局；0=退出

# 无人值守模拟示例（主菜单 2 → 局数 20 → 模式序号 3（2v2）→ 种子 99 → 回到菜单输入 0 退出）
printf '2\n20\n3\n99\n0\n' | ./sgs.exe
```

模式在 `ModeRegistry` 的下标/序号：1=1v1 单挑、2=无限火力、3=2v2 团队战、4=身份局·5人、5=身份局·8人（代码内下标 0~4）。
Windows 下直接看输出时终端需支持 UTF-8；`main.cpp` 已设置 `SetConsoleOutputCP(65001)`。

### 3.4 Git / GitHub 推送注意事项（本机环境特性，不要写进仓库配置）

- 已 `gh auth` 登录并创建公开仓库；`git remote -v` 指向 `origin`。
- 本机网络/代理不稳定：有时需 `git -c http.proxy=http://127.0.0.1:7890 push origin main`，有时需清掉环境代理直连（`env -u HTTPS_PROXY -u HTTP_PROXY -u https_proxy -u http_proxy git push origin main`）；握手失败（schannel/openssl/TLS reset）重试通常即可，**不要**把代理写进 `.git/config` 或提交进仓库。
- `gh` CLI（`gh run list/view/watch`、`gh release view`）可正常用。

---

## 4. 架构地图与关键入口

### 4.1 文件职责

| 文件 | 职责与优先级较高的入口 |
| --- | --- |
| `src/rng.h` | 确定性随机源：`xoshiro256**`、`Rng::below(n)` 拒绝采样、`Rng::shuffle` 自实现 Fisher-Yates、`deriveSeed(master, stream)`。**禁止** `rand()`、`std::random_device`、`std::shuffle`、`std::uniform_int_distribution` 等跨标准库结果不一致接口 |
| `src/card.h` | 牌枚举 `CardType`（41 种）、`Card`、**声明式 `CardCategory`/`CardMeta`/`CARD_META[41]` 表（v1.4.0）**：`cardNameOf`/`cardLabel`、`isBasicCardType/isDelayTrickCard/isWeaponCard/isArmorCard/isOffMountCard/isDefMountCard/isMountCard/isEquipCard/isResponseCardType`、`weaponRangeOf/weaponRank/armorRank`/`Game::trickUseRange` 全部查 `CARD_META`；官方牌堆 `DECK`(153) + `MOUNT_DECK`(7)、`computeCardCounts` / `deckRedCount`、`samePhysicalCard`、`physicalCard/physicalTypeOf` |
| `src/console.h/.cpp` | `ConsoleInput` 接口（`readChoice/readToken`）、`consoleInput()` 注入、`menuReadChoice/commandReadToken`、`ScopedConsoleInput`、`ScopedCoutCapture`（捕获 transcript）、**`EventSink`/`ConsoleEventSink`/`NullEventSink`、`NullStreambuf`、`ScopedSilentOutput`/`isOutputSilent()`（v1.4.0 零开销静默输出）** |
| `src/player.h/.cpp` | `Player` 状态与行为：手牌/判定区/四装备槽（`std::optional<Card>`）；`gainCard`（唯一入牌口）；`takeHandCardAt(idx, consumed)`（唯一移除手牌口，越界报错拒绝）；账本 `totalDrawn/totalUsed/gainedCount/leftByType/consumedByType`；`takeDamage/heal/respondOnce/respondWithCard`；`fanjianUsed` 等标记；`knownOppHand/knownOppOwner` 明牌记忆；手牌展示顺序 `handDisplayOrder` |
| `src/general.h` | 武将接口与注册表公共头：`enum SkillFlag : std::uint64_t`（37 位）+ `General::skillFlags()` 唯一虚函数 + 37 个非虚内联转发器 `isX/hasX/isFemale`（v1.4.0）；`General` 虚接口（牌型转化 `canActAsSha/canConvertFromEquip`、钩子 `onTurnStart/onDrawPhase/onPlayPhase/onDiscardPhase/onDamaged/onLoseLastHandCard/onCardUsed/onEndPhase/onShaTargeted`、`activeSkillKey/activeSkillName/useActiveSkill`）；`StandardGeneral`；27 个具名武将工厂声明 `createGeneralXxx()`；`GeneralRegistry`（`Holder` 构造/`holder()` 声明）；`GeneralPoolRegistry`（标将池，`drawFromPool(rng, pool, k)` 无重复随机抽样，自动纳入所有 `inStandardPool()` 的具名武将） |
| `src/general.cpp` | 武将公共模块（76 行）：`General` 基类默认实现（`onShaTargeted`/`useActiveSkill`）；`GeneralNone`（0 号无名占位）；`GeneralRegistry::Holder`（按固定 0..27 顺序调用各势力工厂注册）与 `holder()`；`GeneralPoolRegistry::drawFromPool` |
| `src/general_shu.cpp` | 蜀势力 8 名武将（关羽/张飞/赵云/马超/黄忠/诸葛亮/刘备/黄月英，下标 1,2,3,4,5,13,21,22）：类定义、技能实现（铁骑/烈弓/观星+`aiGuanxingArrange`/仁德/集智+非延时锦囊清单）与工厂函数（300 行） |
| `src/general_wu.cpp` | 吴势力 8 名武将（孙权/甘宁/黄盖/陆逊/大乔/孙尚香/吕蒙/周瑜，下标 6,7,8,16,19,23,24,27）：类定义、技能实现与工厂函数（222 行） |
| `src/general_wei.cpp` | 魏势力 7 名武将（甄姬/郭嘉/曹操/张辽/夏侯惇/司马懿/许褚，下标 9,10,11,12,15,17,18）：类定义、技能实现（洛神/遗计+`findHandIndexByIdentity`/奸雄/突袭/刚烈/反馈+`simayiTakeCardFrom`/裸衣）与工厂函数（663 行） |
| `src/general_qun.cpp` | 群势力 4 名武将（吕布/袁术/华佗/貂蝉，下标 14,20,25,26）：类定义、技能实现与工厂函数（104 行） |
| `src/mode.h/.cpp` | `GameMode` 接口（`initialHandForSeat/drawCount/handLimitBonus/shaLimit/playerCount/teamMode/identityMode/withMounts`、`isGameOver/pickWinner`）；`ModeRegistry` 注册 5 个模式（下标 0~4）；`ModeIdentity(5/8)` 胜负逻辑 |
| `src/game.h` + `src/game_core.cpp` | `Game` 规则内核主接口与核心：`Game()/Game(seed)`、私有 `SnapshotStagingTag` 轻量构造（`Game staging(SnapshotStagingTag{})`：不建默认 Player、不调 `initDeck` 洗牌，仅空状态初始化，供 `loadSnapshot` 使用）、`run()/runLoop()`、`initDeck`（仅更新本实例 `cardNum[CARD_TYPE_COUNT]` / `cardNumTotal` / `deckWithMounts`）、`shuffleCards`、`chooseMode/chooseGenerals`、`dealInitial`、`startTurn`、`distance/attackRange`、`addSeat/seatAt/seatOrder`、`validateInvariants`、`DamageSourceGuard` / `DamageContextGuard`（伤害来源 + 伤害牌 RAII 上下文，两重载）、`dealSkillDamage`（统一技能/环境伤害入口）、`InvariantViolation`、`seatMapText`、`identityWinner/setLord/assignIdentities` 等；`runLoop` 含 `turnBoundaryHook` 供快照变形测试中断 |
| `src/game_target.cpp` | `resolveWuxie`、`legalTargets`、玩家/AI 选目标、`aiPickTarget/aiPickPrimaryEnemy/aiPickDisruptTarget`、`teamAoeValue`、`aiKeepValue`、`enemyHasSkillFlag`、`kongchengBlocks/qianxunBlocks` 等 |
| `src/game_turn.cpp` | `startTurn`（含每回合状态重置）、`resolveDyingState` 濒死求桃/救援、`askForHelp`、`judgePhase`（延时判定、闪电传递与无来源雷伤 `dealSkillDamage(NULL, ...)`）；`handleDeath` 在 `game_core.cpp`；回合结束清理 |
| `src/game_play.cpp` | 状态面板 `showBothStatus`、规则速查 `showRuleHelp`、`playPhase`（手牌编号直选 + 快捷键）、`tryPlayHandCard`、`playerPickHandCard`/`playerPickTypeCard`/`playerPickOwnCard`/`playerPickTwoHandCards`/`playerPickTargetZone`、`discardPhase`、装备/弃牌/取牌：`equipCard/discardOwnCardAt/takeOwnCardAt/ownCardCount/ownCardAt/attackRangeIfUseOwnCard/takeCardByIndex`、`pickOwnCardMenu` 等 |
| `src/game_sha.cpp` | 【杀】结算链路（v1.2.11 从 `game_cards.cpp` 拆出）：`shaStrike`（流离/雌雄双股剑/贯石斧/青龙偃月刀/古锭刀/寒冰剑/麒麟弓/仁王盾/藤甲等）、`useZhangba`、`collectConvertSha/useShaWithCard/useConvertSha`、`pickExtraShaTargets`（方天画戟多目标）、`useSha` |
| `src/game_cards.cpp` | 基础牌/锦囊牌结算：`consumeHandCard`（出牌统一入口）、`useTao/useJiu/useDuel/duelLoop/useGuohe/useShunshou/useWuzhongshengyou/useNanman/useWanjian/useTaoyuan/useWugu/useJiedao/useHuogong/useDelayJudge/useTiesuo/...`；`duelLoop(src, dst, dmgCard=NULL)` 以 `DamageContextGuard` 统一每次伤害的上下文 |
| `src/game_skills.cpp` | 武将主动技能：`useZhihengSkill/useKurouSkill/useQixiSkill/useQixiAsGuohe/useGuoseSkill/useGuoseAsLebu/useRendeSkill/useJieyinSkill/useQingnangSkill/useLijianSkill/useFanjianSkill`；主公技 `askJijiang/useJijiang/askHujia/askFactionCard`；拼点 `pindian`；身份 `assignIdentities/setLord/identityWinner`；`notifyLoseEquipment`；`aiPickGuoseCard`；剧毒/判定相关 `flipJudgeCardFor` 在 `game_core.cpp` |
| `src/ai_view.h` | **`PublicPlayerView` / `PublicGameView`（v1.4.0 编译期防透视公开视图）**：存活他人 `revealedIdentity` 固定 `ID_NONE`、仅暴露手牌张数、不含隐藏手牌/身份；`estimateRedCardProb`/`aiPickFanjianSuit`/`aiHuogongKnownSuit`/`knownOppCount` 经视图读取公开数据 |
| `src/controller.h` / `controller.cpp` | **`PlayerController` / `HumanConsoleController` / `AiController`（v1.4.0）**：出牌阶段 / 无懈 / 弃牌三类决策按 `Player::aiDifficulty` 分派；`Game::controllerFor(Player*)` 单例分派；3 档枚举 `AiDifficulty` 与 `AiTriedBit` 在 `player.h` |
| `src/ai.h` / `src/ai.cpp` | AI 策略估值、贝叶斯信念与弃牌协同层（`ai.cpp` 约 1334 行）：`RoleBelief`、`computeRoleBeliefs`/`cachedRoleBeliefs`/`computeRoleBeliefsUncached`（精确槽位消元 + 公开 `lordStance` 似然 + `beliefEpoch` 版本号缓存）、`estimateRedCardProb`（华佗急救非透视公开估算）、`aiWuguScore`、`aiCanJiuSha`/`aiTryJiuSha`、`aiDiscardCardValue`/`aiPickDiscardIndex`/`aiPickDiscardIndexBasic`/`aiPickYongsiDiscard`、`buildUnknownPoolAll`/`buildUnknownPoolBySuitAll`、超几何概率、`weaponScoreForAI`、`aiShouldUseWuxie`（三档分派 `Tactical/Standard/Casual`）、`aiHuogongKnownSuit` |
| `src/ai_play.cpp` | AI 出牌阶段与主动技能决策（约 1077 行）：`aiShouldDuel`、`aiShouldKurou`、`aiPickZhihengCards`、`aiPickQixiCard`、`aiPlayPhase`（v1.4.0 按难度分派：`AI_CASUAL` → `aiPlayPhaseCasual` 基础出牌；标准/高手 → `aiPlayPhaseCore(current, opponent, tactical)` 候选动作 EV 评分器，tactical=false 关闭酒杀连招/明牌火攻/枭姬白银连营连弩联动/留桃救人） |
| `src/snapshot.cpp` | `Game::saveSnapshot()` / `loadSnapshot(text, &error)`：文本格式 **`SGS_SNAPSHOT 5`**（`g` 18 键 / `pflags` 26 键，新增 `aiDifficulty` 校验 ∈ {0,1,2}；`KvOut`/`KvIn` 严格校验；拒绝旧版 1/2/3/4 与未来版本）；轻量 `Game staging(SnapshotStagingTag{})` 构建校验后整体提交（失败不改原对象/`turnBoundaryHook`，成功清旧钩子并调用 `invalidateRoleBeliefCache()`）（详见第 5.4 节） |
| `src/main.cpp` | 主菜单循环、Windows UTF-8 代码页设置、`runAiSelfPlaySimulation` 调用 |
| `src/simulation.h/.cpp` | AI vs AI 静默模拟（`ScopedSilentOutput`），按局派生种子；支持身份局按阵营统计胜场 |
| `tests/smoke_test.cpp` | 轻量冒烟回归（212 checks）：牌堆 153/160、同归于尽平局、实体牌 uid、明牌记忆、边界防护、不变量自检、反馈白银狮子等；纯 ASCII/UTF-8 单文件 |
| `tests/selftest_common.h` | `sgs_selftest` 公共夹具头：`InputAction`、`ScriptedInput/ReplayInput/ScopedConsoleInput`、`VerifyResult`、`runGameWithInput/runGameCaptured/runGameSilent`、快照探针 `runAndSnapshotAtTurn/resumeFromSnapshot` 与 `SGS_SNAPSHOT 4` 键值行损坏辅助（`snapshotSplitLines/JoinLines/ReplaceField/RemoveField/AppendField/SetVersion`、`corruptSnapshotDuplicateUid/FirstPlayerHp/DeckFlag`）、`takeCardMatching/findGeneral/predXxx/containsPlayer/discardHas/setupIdentity5/8`、`shrinkActions` 等（自由函数全部 `inline`）；声明 `runVerifyRules/runVerifyFaqRules/runVerifyIdentity/runVerifyAi` |
| `tests/selftest.cpp` | `sgs_selftest` 主入口（约 816 行）：CLI（新增 `--bench-ab` 镜像难度 A/B 评测）、RNG、不变量故障注入、快照变形与 P0 事务回归、`SGS_SNAPSHOT 5` 键值快照专项（含 `aiDifficulty`）、输入录制回放与 ddmin、`runFuzz()`（静默主路径 + 失败捕获）、`runBench`/`runBenchAb`、失败制品写入，并调用六个子套件 |
| `tests/selftest_rules.cpp` | 规则子套件（一，约 1240 行）：基础规则/武将/方天画戟/周瑜/v1.2.8 公开信息视角/v1.2.11 `DamageContextGuard` 与 `dealSkillDamage` 回归/v1.2.12 `GeneralRegistry` 0..27 顺序锁定（`runVerifyRules`） |
| `tests/selftest_rules_faq.cpp` | 规则子套件（二，约 1319 行）：v1.2.9 官方 FAQ 扩展（杀链路、武器/防具/技能矩阵、周瑜全边界与拼点，`runVerifyFaqRules`） |
| `tests/selftest_identity.cpp` | 身份局子套件（约 420 行）：5/8 人身份/胜负/群体锦囊/主公技/终局口径（`runVerifyIdentity`） |
| `tests/selftest_ai.cpp` | AI 策略子套件（v1.2.13，约 488 行，`runVerifyAi`）：方天多人估值、白银狮子/枭姬/连营/连弩换装联动、酒杀不浪费与斩杀线、无懈留牌自保/判定自保/濒死救友/反无懈、明牌火攻必中、身份局内奸三阶段控场与日志零泄密复检 |
| `tests/selftest_audit.cpp` | 全量官方 FAQ 深度审计子套件（v1.2.14 新增，`runVerifyAudit`，+151 checks）：判定 LIFO/闪电跳过与绕回、国色无懈时机、5 人铁索座次传导、鬼才+天妒、陆逊连营/孙尚香枭姬全路径、濒死求桃座次与 AOE 多濒死、吕蒙克己/张辽突袭/诸葛亮观星/黄忠烈弓/吕布无双/黄月英集智奇才/甄姬倾国/许褚裸衣/袁术庸肆与 `showRuleHelp()` 校准 |
| `tests/selftest_arch.cpp` | **架构专项子套件（v1.4.0 新增，`runVerifyArch`，+90 checks）**：`PublicGameView` 防透视与公开数据/距离/牌堆元数据一致性、`RoleBelief` 缓存与 `recordPublicAction`/阵亡/身份重分配/`loadSnapshot` 失效刷新、`SkillFlag` 28 名武将 × 37 转发器、`CardMeta` 41 项分类/名称/射程/评分/距离全表、5 模式 × 3 档难度完整对局不变量、`SGS_SNAPSHOT 5` `aiDifficulty` round-trip 与拒绝 v4/v99、`ScopedSilentOutput`/`EventSink`/静默 5 模式模拟 |
| `scripts/release_notes.py` / `scripts/check_version.py` | 发布说明提取（`python3 scripts/release_notes.py 1.4.0`）与版本门禁（校验 `VERSION` 单行语义化版本、README「更新日志」顶部 `### v<version>` 与 `VERSION` 一致、`extract_notes` 正文非空；支持 `--check-self` 13 例自测与路径参数；CI `version_check` job 运行） |
| `VERSION` / `LICENSE` / `README.md` / `CONTRIBUTING.md` / `build-guide.txt` | 版本号、MIT 开源许可、主文档与更新日志、贡献/提交/版本/PR 规范、构建说明 |
| `.github/workflows/ci.yml` | CI + 自动 Release（第 7 节） |
| `CMakeLists.txt` / `Makefile` | CMake：`sgs_core` 静态库 + `sgs`/`smoke_test`/`sgs_selftest`；Makefile 等价无 CMake 构建（Windows 用 `mingw32-make`） |

### 4.2 一局执行流程（理解调用链）

1. `main()` 打印主菜单 → `Game game;`（`Game(seed)`，默认时间种子；自检/模拟显式传 seed）→ `game.run()` / `runLoop()`。
2. `Game::run()`：打印横幅 → `chooseMode()`（除非 `modePreset=true`）→ `setupTeamSeats()` 或 `setupIdentitySeats()`（多人）→ `chooseGenerals()`（每名角色随机标将候选；玩家五选一）→ 身份局 `assignIdentities(n,1)` → `mode->onGameStart` → `dealInitial()` → `enforceInvariants("dealInitial")` → 进入 `runLoop()`。
3. `runLoop()`：按 `loopIdx` 轮转座位；每个存活角色执行 `startTurn(cur, opp)`；每回合结束（`startTurn` 返回后）`enforceInvariants("startTurn")`，检查 `mode->isGameOver`，然后调用 `turnBoundaryHook(*this)`（可能抛 `StopRun` 中断测试）；终局 `enforceInvariants("runEnd")`、`mode->onGameEnd`、`showGameSummary` 返回 winner。
4. `startTurn`：重置回合状态（`hasUsedJiu/isJiuActive/shaUsedCount/luoyiActive/usedShaThisTurn/rendenGiven/rendenHealed/jieyinUsed/qingnangUsed/lijianUsed/fanjianUsed/jijiangTried/aiTriedMask`）→ `general->onTurnStart`（如 甄姬洛神）→ `judgePhase` → 摸牌阶段（`onDrawPhase` 可接管，如裸衣/英姿；袁术庸肆附加）→ 出牌阶段（`onPlayPhase` 钩子；AI→`aiPlayPhase`；玩家→`playPhase`）→ 弃牌阶段（`discardPhase`，含克己/庸肆/`onDiscardPhase`）→ 结束阶段 `onEndPhase`（闭月）→ 清理回合状态。身份局主公阵亡后出牌阶段/回合会提前终止。
5. 输入输出：规则内核虽直接 `cout`，但输入统一经 `ConsoleInput` 抽象（`menuReadChoice/commandReadToken` 或 `Player::pickResponseCard` 等内部调用）；自检通过 `ScopedConsoleInput` 注入 `ScriptedInput/ReplayInput`，通过 `ScopedCoutCapture` 捕获整局输出做逐字节比对。**新增代码不要直接读 `std::cin`。**

### 4.3 统一的“边界 / 单一入口”约定（新增代码必须复用）

| 操作 | 入口 / 规则 |
| --- | --- |
| 移出手牌 | `Player::takeHandCardAt(idx, consumed)`（越界打印错误并返回空 `Card()`；更新账本 + `pruneKnownAfterLeave` + 连营；`consumed=true` 时进弃牌堆） |
| 取走自己的牌（手牌或装备区） | `Game::takeOwnCardAt(p, r, consumed, announce=true)`；`r` 编号：`0..hs-1` 手牌，其后按存在的装备槽顺序 武器→防具→进攻马→防御马（`equipZoneIndex` 帮助函数） |
| 查看自己的牌 | `Game::ownCardAt(p, r, out)` / `Game::ownCardCount(p)` / `Game::attackRangeIfUseOwnCard(p, r)` |
| 入牌 | `Player::gainCard(c, fromDraw)`（唯一入口；`fromDraw=true` 计入 `totalDrawn`，否则 `gainedCount`） |
| 玩家选牌 | `Game::playerPickHandCard` / `Game::playerPickOwnCard` / `Game::playerPickTypeCard`（均做越界/重复过滤，支持 `forcedPickIdx` 直选） |
| 装备/弃牌/取牌 | `Game::equipCard` / `discardOwnCardAt` / `takeCardByIndex`（先校验空指针和编号；`discardOwnCardAt` 越界报错拒绝） |
| 出牌统一入口 | `consumeHandCard(user, type, target, outCard, announceTarget)`（先移手牌再 `noteCardUsed`，避免黄月英集智摸牌打乱下标）；`noteCardUsed` 触发【集智】 |
| 实体牌身份 | `samePhysicalCard(a, b)` 优先按 `uid`（牌堆有同名同花色两张【杀】）；`physicalTypeOf(c)`；虚拟牌（如【国色】）设置 `physType` 并在离场用 `physicalCard(c)` 还原（同步 `name`） |
| 伤害上下文 | 统一使用 `DamageContextGuard`（`game.h/game_core.cpp`，两重载：`(Game*, Player* src)` 无伤害牌 / `(Game*, Player*, const Card&)` 带实体伤害牌；构造保存旧 `currentDamageSource/hasDamageCard/currentDamageCard` 并设置，析构原样恢复）；技能/环境伤害走 `Game::dealSkillDamage(source, target, dmg, elem=ELEM_NONE)`（`source` 可为 NULL，内部无牌上下文守卫，不触发【奸雄】）。**不要再手工改写 `hasDamageCard/currentDamageCard`**；若来源为自身，刚烈/反馈自行 return 防递归。旧 `DamageSourceGuard` 仍保留仅维护来源 |
| 明牌记忆 | `noteKnownCard(observer, owner, c)`（同牌去重）；牌离开手牌时 `pruneKnownAfterLeave` 自动清理；`knownOppHand/knownOppOwner` 长度必须一致 |
| 判定 | `flipJudgeCardFor(who, judgeKind)`（支持司马懿鬼才改判、郭嘉天妒获得）；判定类型常量见 `game.h` `JUDGE_*`；`JudgeKind` 可扩展 |
| 快照持久化字段 | `g` 行 / `pflags` 行为自描述 `key=value`（`src/snapshot.cpp` 的 `KvOut`/`KvIn` 集中读写）：新增 `Game`/`Player` 持久化字段时在 save 与 load 各加一行命名读写，并提升 `SGS_SNAPSHOT` 版本（当前 `5`） |
| AI 难度与控制器 | `Player::aiDifficulty`（0 休闲 / 1 标准 / 2 高手，默认 `AI_TACTICAL`）；`Game::controllerFor(Player*)` 返回 `PlayerController&` 分发 `runPlayPhase/decideWuxie/decideDiscard`；`Game::defaultAiDifficulty` / `seatDifficultyPreset` 控制开局继承；`aiPlayPhase` / `aiShouldUseWuxie` / `discardPhase` 按难度分派 |
| 公开信息估算（防透视） | 新 AI 公开估算一律经 `PublicGameView`（`src/ai_view.h`）读取 `selfHand/knownOppHand/allPlayers/discardPile/cardNumOf/roleBeliefs` 等公开接口，不要直接遍历其他存活角色的 `handCards` 或读取 `identity` |
| 技能位标志 | `General::skillFlags()` 覆写一行返回 `SKILL_*` 位组合（`enum SkillFlag` 位于 `general.h`）；旧 `isX()/hasX()` 为内联转发器，新增技能加一枚 `SkillFlag` 位并加转发器即可 |
| AI 主动技能尝试位 | `aiTriedMask` 使用 `AiTriedBit` 枚举（`AI_TRIED_RENDE/JIEYIN/QINGNANG/LIJIAN/FANJIAN`），不要写字面量 1/2/4/8/16 |

---

## 5. 必须维护的不变量与确定性基础

### 5.1 可执行不变量（`Game::validateInvariants`，fail-fast）

`validateInvariants(std::string* error)` 返回 bool；运行期 `enforceInvariants` 失败抛 `InvariantViolation`（正常游戏未捕获直接终止；自检捕获后落盘出错局）。检查点：发牌后 `dealInitial`、每回合结束 `startTurn`、终局 `runEnd`（快照加载成功后也立即校验）。检查内容：

1. 座位表：非空指针、不重复、`seat` 与下标对应；非身份局队伍符合 `1/4=0, 2/3=1`（多人自定义需同步改）；`p1` 是 1 号位、`p2` 是 2 号位；主公最多一个且 `lordPlayer` 与其 `isLord` 一致；身份值合法。
2. 物理牌守恒：所有区域（`drawPile/discardPile/手牌/四装备槽/判定区`）实体牌按 `physicalTypeOf(c)` 统计数量严格等于本实例 `Game::cardNum[]`，总数等于 `Game::cardNumTotal`；每张牌 `uid > 0` 且全局唯一（`v1.2.7` 起牌堆计数为 `Game` 实例字段，无全局牌堆状态）。
3. 体力：存活 `1 ≤ hp ≤ maxHp`；阵亡 `hp ≤ 0`；`maxHp ≥ 1`。
4. 手牌账本：`totalDrawn + gainedCount - totalUsed == handCards.size()`；`sum(leftByType) == totalUsed`；`leftByType/consumedByType` 非负（不要求 `consumedByType <= leftByType`，因为国色等会把本角色牌放到他人区域）。
5. 明牌记忆：`knownOppHand.size() == knownOppOwner.size()`；owner 在座位表中且存活；对应牌确实在 owner 手牌中（按 `samePhysicalCard`）；同 owner+同牌不重复。牌离开手牌会由 `takeHandCardAt` → `pruneKnownAfterLeave` 清理，阵亡清牌也走该路径。
6. 快照加载事务化：在临时 `Game` 中构建完整状态并校验，全部通过后才整体提交；失败必须返回 false 且原 `Game` 状态（`saveSnapshot()` 逐字节）与 `turnBoundaryHook` 不变；成功加载清空旧 `turnBoundaryHook`。

**新增状态字段/新技能时请同时更新 `validateInvariants` 或补对应测试。**

### 5.2 确定性 RNG

- `src/rng.h`：`Rng` 持有 `uint64_t s[4]`（xoshiro256**）；`nextU64/below(n)`（拒绝采样无模偏差）、`shuffle(vector)`（Fisher-Yates）、`deriveSeed(master, stream)`；默认种子 `timeBasedSeed()` 仅交互游戏默认构造用。
- `Game` 持有 `Rng rng`；外部唯一的随机接口是 `Game::randomInt(n)` / 直接 `rng.below`（多处直接 `rng.below`）；**禁止**全局/标准库分布。
- 洗牌 `shuffleCards` 调用 `rng.shuffle`；选将 `GeneralPoolRegistry::drawFromPool(rng, ...)`；各随机选牌（反馈、遗计、乱武等）均用 `rng.below`。
- `simulation.cpp` 和 `tests/selftest.cpp` 每局用 `deriveSeed` 派生种子；同种子同策略应逐字节复现输出。

### 5.3 状态与可测试性契约

- 所有状态修改都应在少数入口内完成，且顺序满足不变量（例如先 `takeHandCardAt` 再 `noteCardUsed` 以免摸牌改变下标；`takeOwnCardAt` 自动处理白银狮子回血、枭姬通知、弃牌堆）。
- 玩家/AI 两套路径必须走同一合法性判断（例如 `legalTargets`、`inShaRange`、`kongchengBlocks/qianxunBlocks`、`canUseShaCount`、`shaStrike` 等）；新增规则不要只改 AI 分支或只改玩家分支。
- 多目标（AOE/桃园/五谷/铁索/借刀/方天/身份局多人）使用 `isMultiPlayerMode()` 与 `alivePlayersInOrder`，不要再硬编码 `teamMode` 或 `p1/p2`（除单挑兼容逻辑）。

### 5.4 状态快照 `SGS_SNAPSHOT 5`

`src/snapshot.cpp` 是版本化文本格式（每行一条记录，`std::quoted` 处理名字）。`g` 行与 `pflags` 行采用自描述 **`key=value`** 字段（v1.2.12 起，替代旧位置下标数组 `int b[20]`）：
- 头部 `SGS_SNAPSHOT 5`（v1.4.0 新增 `pflags.aiDifficulty`）；拒绝旧版 `1/2/3/4` 与未来版本（`unsupported snapshot version: N`）。
- `rng` 行：`rng s0 s1 s2 s3`；
- `g` 行（18 个必填键）：`turnNo= loopIdx= loopRounds= skipDrawPhase= skipPlayPhase= chainLock= teamMode= deckWithMounts= forceAllAI= modePreset= forcedPickIdx= nextCardUid= modeIdx= hasDamageCard= currentTurnSeat= currentDamageSourceSeat= lordSeat= omniscientAI=`（写入经 `KvOut`，读取经 `KvIn`；`current*Seat` 以 seat 号存，0 表示 NULL）；
- `damagecard`（7 字段）；`drawpile`/`discardpile`（数量 + `card` 行，每张牌 `type/suit/point/attr/physType/uid/red`）；
- `seats N`，每座位：`player "<name>"`（quoted）、`pattr`（位置字段：`generalIdx isAI hp maxHp seat team distMod defDistMod`）；`pflags` 行（26 个必填键：`identity isLord hasUsedJiu isJiuActive luoyiActive usedShaThisTurn rendenGiven rendenHealed jieyinUsed qingnangUsed lijianUsed fanjianUsed jijiangTried aiTriedMask shaUsedCount zhihengUsed chained ignoreArmorNow isDead handFresh shownCount totalDrawn totalUsed gainedCount lordStance aiDifficulty`）；`pcounts` 两行（leftByType/consumedByType 各 41 个）；4 个 `equip` 槽；`hand/judge/known` 牌块（known 每张带 owner seat）。
- **严格键值解析（`KvIn`）**：每个 token 必须为 `key=value`（键/值非空、值不含 `=`）；同一键重复→`duplicate field`；必填键缺失→`missing field`；未消费的键→`unknown field`；布尔严格 `0`/`1`；整型严格十进制（拒绝非数字/溢出）并按范围校验（`lordStance ∈ [-100,100]`、`aiDifficulty ∈ {0,1,2}`、`modeIdx ∈ [0,ModeRegistry::count())`、`nextCardUid >= 1`、`turnNo/loopIdx/loopRounds >= 0`、`forcedPickIdx >= -1`、`identity ∈ 0..ID_RENEGADE`、账本/`pcounts` 非负等）。
- **轻量 staging 构造**：`Game staging(SnapshotStagingTag{})` 仅空状态初始化（不创建默认 Player、不调用 `initDeck` 构建/洗牌 153 张牌），随后填充完整快照状态并 `validateInvariants()`；全部通过才整体提交。
- **不保存**：`turnBoundaryHook`（测试钩子）；`handFresh/shownCount` 等其余字段均保存。
- **加载钩子语义**：`loadSnapshot` 成功后清空目标对象旧 `turnBoundaryHook`；加载失败时目标对象 `saveSnapshot()` 逐字节与 `turnBoundaryHook` 保持不变。

**新增状态字段的流程**：`Player`/`Game` 加字段 → 构造函数初始化（注意成员声明顺序）→ `snapshot.cpp` 的 `SnapPlayerData`/`SnapGameData` 增加成员，`saveSnapshot` 用 `KvOut` 加一行 `pv.b/i("字段名", 字段)`（或 `gv`），`loadSnapshot` 用 `KvIn` 加一行 `readBool/readInt` 并做范围校验 → 提升 `SGS_SNAPSHOT` 版本号（当前 5；旧版本会被拒绝）→ README/CONTRIBUTING 说明 → 跑 `--verify`（`SGS_SNAPSHOT 5` 专项 round-trip/缺失/重复/未知/非法值/版本拒绝、5 模式续跑等价、P0-2 事务性）与 fuzz。

---

## 6. 规则与内容现状（v1.4.0）

### 6.1 模式（5 个）

| 模式 | 人数/座位 | 牌堆 | 特殊规则 |
| --- | --- | --- | --- |
| 1v1 单挑 | 2（玩家1 vs 电脑），先手 3 张/后手 4 张 | 153 张（无坐骑） | 摸 2、弃牌上限=体力、杀次数 1 |
| 无限火力 | 2，先手 2 张/后手 4 张 | 153 | 摸 3、弃牌上限=体力+1、杀不限次（`shaLimit=99`） |
| 2v2 团队战 | 4 座（1/4 蓝队，2/3 红队），1 号 3 张 / 4 号 5 张 / 2、3 号 4 张 | 160 张（含 7 坐骑） | 队伍胜负；AOE/桃园/五谷/铁索/借刀/救援按队伍与座次；AI 队伍期望评估 |
| 身份局·5人 | 5 座，每人 4 张，军争 160 张 | 160 | 1 主 1 忠 2 反 1 内；主公体力上限+1；身份隐藏，结算揭示；胜负：主忠/反贼/内奸/全员阵亡平局 |
| 身份局·8人 | 8 座，每人 4 张，军争 160 张 | 160 | 1 主 2 忠 4 反 1 内；同上 |

身份局说明：`sameTeam` 按身份阵营判定（主忠同营、反贼同营、内奸独营），仅用于胜负/结算等规则层；`ModeIdentity::pickWinner` 返回代表胜者（结算面板显示全部身份）。**AI 决策默认使用公开信息视角**（`Game::omniscientAI=false`）：新增 `Player::lordStance`（[-100,100]，只由公开行为经 `Game::recordPublicAction()` 更新：伤害/杀/决斗/延时锦囊/火攻/拆/顺/借刀/奇袭/离间计负，桃/急救/仁德/结姻/青囊/主公技响应/遗计交牌计正）与 `Game::aiHostility/aiIsAlly/aiIsFoe`（主公/忠臣：主公与已表忠者为友、已跳反者为敌、未明者为 0；反贼：主公与已表忠者为敌、已跳反者为友、未明者为 0；内奸：尚有第三方时保主公、仅剩主公与自己时反攻，压制已跳反者，反贼势大时暂缓打已表忠者）；`omniscientAI=true` 可切回全知视角（真实阵营）。v1.4.0 起 `computeRoleBeliefs` 结果按 `beliefEpoch` + 公开状态指纹缓存（公开立场/阵亡/身份分配/快照提交自动失效）；默认 `AI_TACTICAL` 保持完整公开贝叶斯策略，`AI_STANDARD` 关闭最后无懈留防与连招/明牌火攻/协同弃牌，`AI_CASUAL` 采用简化基础出牌与主公粗判敌友（无贝叶斯消元，始终保证有可攻击目标防僵局）。反间目标 AI 的 `aiPickFanjianSuit(observer, source)` 经 `PublicGameView` 只读公开信息，不读周瑜真实手牌。身份局 AI 日志已脱敏（结算前不含身份/阵营判断词）。

### 6.2 武将（注册表 28 名 = 0 号无名占位 + 27 名具名；标将池 27 名）

具名列表（注册表下标 1~27）：关羽、张飞、赵云、马超、黄忠、孙权、甘宁、黄盖、甄姬、郭嘉、曹操、张辽、诸葛亮、吕布、夏侯惇、陆逊、司马懿、许褚、大乔、袁术、刘备、黄月英、孙尚香、吕蒙、华佗、貂蝉、周瑜。均继承 `StandardGeneral`（`inStandardPool()==true`）；`GeneralNone`（0 号，5 血无技能，不进池）。

主动技能快捷键（`playPhase` 输入；`s` 转化杀、`z` 丈八蛇矛、`h` 速查、`0` 结束）：

| 武将 | 技能 | 键 | 备注 |
| --- | --- | --- | --- |
| 孙权 | 制衡 | `c` | 弃任意张手牌或装备区牌，摸等量；`takeOwnCardAt`；AI 装备评估 `aiPickZhihengCards` |
| 黄盖 | 苦肉 | `k` | 失 1 体力摸 2 张，可多次；濒死结算 |
| 甘宁 | 奇袭 | `q` | 黑色牌（手牌/装备区）当【过河拆桥】；AI `aiPickQixiCard` |
| 华佗 | 青囊 | `q` | 弃 1 手牌令已受伤角色回 1；另【急救】回合外红牌当桃（手牌/装备区） |
| 大乔 | 国色 | `g` | 方块牌（手牌/装备区）当【乐不思蜀】；另【流离】`shaStrike` 转移；AI `aiPickGuoseCard` |
| 刘备 | 仁德 | `r` | 交任意张手牌，首次达 2 张回 1；主公技【激将】按 `j`（所有主公技持者） |
| 孙尚香 | 结姻 | `j` | 弃 2 手牌令一名已受伤男性角色与自己各回 1；另【枭姬】装备离场摸 2 |
| 貂蝉 | 离间 | `l` | 弃 1 牌令两名男性决斗（`duelLoop`，不走无懈）；另【闭月】结束阶段摸 1 |
| 周瑜 | 反间 | `f` | 目标选花色→获得并展示周瑜 1 张手牌；花色不吻合 1 伤害；另【英姿】摸牌阶段 +1（`GeneralZhouYu::onDrawPhase`） |
| 其他 | — | — | 转化/锁定/触发类：武圣（关羽，红牌含装备区当杀）、龙胆（赵云，杀闪互换）、咆哮（张飞）、马术/铁骑（马超）、烈弓（黄忠）、倾国/洛神（甄姬，洛神走 `flipJudgeCardFor(JUDGE_LUOSHEN)` 可被鬼才改判）、遗计/天妒（郭嘉）、奸雄（曹操）、突袭（张辽，摸牌阶段）、观星/空城（诸葛亮）、无双（吕布）、刚烈（夏侯惇，来源为自身不触发）、谦逊/连营（陆逊）、反馈/鬼才（司马懿）、裸衣（许褚）、庸肆/伪帝（袁术）、克己（吕蒙）、急救/青囊（华佗）、离间/闭月（貂蝉） |

规则细节都写在 `README.md` 的武将规则章节（注意其中有历史章节/旧测试名，见第 8 节文档漂移）+ `README.md`「官方规则核对记录」；改动规则先查官方 FAQ 并补测试。

### 6.3 牌堆与关键规则实现

- 153 张基础（`DECK`）+7 张官方坐骑（`MOUNT_DECK`：赤兔/大宛/紫骍（-1 距离，分别红桃5/黑桃K/方块K）；绝影/的卢/爪黄飞电/骅骝（+1 距离，黑桃5/梅花5/红桃K/方块K））。`initDeck(withMounts)` 分配 `uid` 并（有坐骑时）洗牌；`drawOneCard` 牌堆空时用弃牌堆洗回；`discardPile` 循环。
- 武器/防具效果已实现：诸葛连弩、雌雄双股剑、青釭剑（`ignoreArmorNow`）、青龙偃月刀、丈八蛇矛、贯石斧（`totalDiscardable` 排除贯石斧自身，符合 FAQ；弃 2 牌强制命中）、方天画戟（最后一张手牌【杀】额外至多 2 目标，含武圣/龙胆手牌转化；不含丈八/装备区武器本身转化）、麒麟弓、寒冰剑（防止伤害弃目标两张牌）、古锭刀（目标空手 +1）、朱雀羽扇（普通杀转火杀）、八卦阵（判定红生效）、仁王盾（黑杀无效）、藤甲（普通杀/南蛮/万箭无效，火伤+1）、白银狮子（伤害上限 1、失去装备区回 1 血）。
- 规则 FAQ 修正（历史累计）：1v1 同归于尽平局；【国色】等虚拟牌离场还原实体牌型/牌名；【白银狮子】反馈/制衡/替换/弃置等离场回血；【离间】AI 过滤空城、目标空城不可决斗；【刚烈】伤害清空伤害牌避免奸雄误拿；【火攻】可自攻（非最后手牌；无手牌失效）；【集智】含【无懈可击】；【洛神】真正判定、鬼才可改判；【制衡/急救/奇袭/国色】可用装备区对应牌；【武圣】装备区红牌当杀（主动/响应/借刀；用掉武器本身不计其范围效果）；【流离】弃武器按弃置后攻击范围；【方天画戟】多目标；周瑜【反间】无伤害牌不触发奸雄；刚烈/反馈来源自身守卫。
- 已记录的官方口径/边缘均已在 `v1.2.8`（反间非透视 + 身份局公开信息信念）、`v1.2.9`（方天+流离防重复与弃马范围、青龙转化追击、寒冰剑不含判定区、贯石斧枭姬下标、反间玩家目标菜单、身份局主公阵亡立即终止与全员平局 `isGameOver`）完成修复并覆盖回归测试；`v1.2.11`（伤害上下文收口 + 模块拆分 + 版本门禁）与 `v1.2.12`（快照 `SGS_SNAPSHOT 4` 键值结构化 + 轻量 staging 构造 + 28 武将按势力拆分）均为纯架构重构，**规则行为零变化**（5 模式固定种子输出逐字节一致）；详见 README「官方规则核对记录」。

---

## 7. 测试、自检与 CI/发布

### 7.1 测试层次

1. `tests/smoke_test.cpp`：212 checks，覆盖牌堆 153/160、同归于尽平局、实体牌 uid/同牌面精确匹配、明牌记忆去重/清理、边界防护（越界选牌/装备/弃牌/取牌）、不变量注入自检、反馈白银狮子回血、国色虚拟牌还原等；专注核心不变量与回归，不依赖外部输入。
2. `tests/selftest*.cpp`（`selftest.cpp` + `selftest_rules.cpp` + `selftest_rules_faq.cpp` + `selftest_identity.cpp` + `selftest_ai.cpp` + `selftest_audit.cpp` + `selftest_arch.cpp`，公共夹具 `selftest_common.h`）`--verify`：1380 checks（v1.4.0 新增 90 项架构专项见 `selftest_arch.cpp` 行）：
   - RNG 同种子/不同种子/range；`deriveSeed` 独立；
   - 对 `validateInvariants` 故障注入（缺牌、重复 uid、账本漂移、体力越界、幽灵/重复明牌记忆）确认必报；
   - 三/五模式同种子重放逐字节一致；`script` 录制→`ReplayInput` 回放逐字节一致；
   - 快照变形测试：在全部 5 模式第 1/2/3 回合边界通过 `turnBoundaryHook` 抛 `StopRun` 取快照，恢复到全新 `Game(0)` 后 `runLoop()` 续跑，断言「中断前缀 + 续跑输出 == 不中断整局输出（逐字节）」、快照 round-trip、恢复后不变量；复杂状态快照（虚拟乐不思蜀/明牌 memory/横置/装备）；损坏快照拒绝（garbage/未来版本/截断/重复 uid）；P0-1 并存 153/160 牌堆实例隔离、P0-2 损坏快照拒绝后原对象逐字节不变与 `turnBoundaryHook` 不变回归；
   - 官方规则场景矩阵（`selftest_rules.cpp` / `selftest_rules_faq.cpp` / `selftest_identity.cpp`）：火攻自攻、集智无懈、洛神+鬼才、制衡白银狮子、急救红装备、奇袭/国色装备、武圣装备红牌（主动/响应/借刀/朱雀）、流离武器范围、铁索+藤甲传导、刚烈/反馈自伤守卫、AI 装备评估、方天画戟多目标/非最后手牌、身份局 5/8 人（座位/主公+1/分布/同阵营/胜负四口径/南蛮/桃园/多种子完整结算）、周瑜（注册与标池/英姿摸 3/反间非透视 AI 伤害+明牌记忆+快照+每回合限一次/玩家驱动花色吻合与不吻合/无手牌）、v1.2.8 公开信息视角（反间非透视/身份局 `lordStance`/日志脱敏/快照）、v1.2.9 官方 FAQ 回归矩阵（+331 项）、v1.2.11 伤害上下文回归（+32 项：`DamageContextGuard` 三层嵌套逐层恢复；`dealSkillDamage` 含 `source=NULL` 与空目标/非正伤害边界对曹操不触发【奸雄】且外层 `currentDamageCard/currentDamageSource` 不被破坏；【反间】对曹操不触发奸雄且外层上下文原样恢复；【反间】→【刚烈】技能伤害嵌套后上下文干净）、**v1.2.12 快照与注册表回归（+105 项：`SGS_SNAPSHOT 4` 全持久化字段 round-trip 与字段还原；缺失/重复/未知/非 key=value/非法布尔 `isLord=2`/`skipDrawPhase=2`/`omniscientAI=2`/越界 `lordStance=±101`/`identity=99`/`modeIdx=99`/`nextCardUid=0`/非整数/负账本/溢出整型全部拒绝且目标逐字节不变；拒绝 `SGS_SNAPSHOT 1/2/3/99`；5 模式回合边界快照头部均为 v4 且续跑逐字节等价；`GeneralRegistry` 0..27 名称/势力/体力/标将池顺序锁定与关键技能标签抽查）**、`shrinkActions` 合成 ddmin 单测。
3. `--fuzz`：`ai` 全 AI 与 `script` 随机玩家输入；覆盖全部 5 模式；失败制品见第 3.2 节。
4. `--replay <gameSeed>`：单局复现（可 `--policy script` 同时触发失败缩小）。
5. `--verify` 的检查计数在 README 中随修改更新（当前 1380；新增测试请同步 README 数字）。

### 7.2 GitHub Actions（`.github/workflows/ci.yml`）

触发：push 到 `main`、push tag `v*`、任意 PR、`workflow_dispatch`；顶层 `permissions: contents: read`。

| Job | 内容 |
| --- | --- |
| `version_check` | 轻量版本门禁（ubuntu-latest）：`python3 scripts/check_version.py --check-self`（13 例正反自测）与 `python3 scripts/check_version.py`（`VERSION` 语义化格式 + README 更新日志顶部版本一致 + 对应正文非空） |
| `linux` | matrix `[gcc, clang]`，Ubuntu：CMake `build` + `-DSGS_SANITIZE=ON`（ASan+UBSan）+ ctest；gcc 额外用 `build-release`（无 sanitizer）Release 构建+ctest，并把 `sgs/sgs_selftest/smoke_test` 与 README/build-guide/CONTRIBUTING 复制到 `dist/stage` 打包 `sanguosha-mini-linux-x86_64.tar.gz` 上传 artifact |
| `macos` | `macos-latest`：CMake Release 构建+ctest，按 `uname -m` 打包 `sanguosha-mini-macos-${ARCH}.tar.gz` 上传 artifact（**runner 可能排队 15 分钟被取消**） |
| `windows-mingw` | `windows-latest` + msys2 UCRT64（安装 gcc/cmake/ninja/zip）：CMake Ninja Release（默认 `-DSGS_MINGW_STATIC=ON` 静态链接运行时）+ ctest + `objdump -p` 依赖防回归门禁（断言零 `libgcc`/`libstdc++`/`libwinpthread` 依赖），打包 `sanguosha-mini-windows-x64.zip`（exe+文档到归档根）上传 artifact |
| `release` | **needs `[linux, windows-mingw, version_check]`**（不等待 macOS）；条件 `always() && event != pull_request && (ref==main || ref refs/tags/v*) && needs.linux.result==success && needs.windows-mingw.result==success && needs.version_check.result==success`；`contents: write`；下载全部 artifact；tag 生成规则：tag push 用 `GITHUB_REF_NAME`，否则 `v$(cat VERSION)`；`python3 scripts/release_notes.py <version> README.md` 生成 notes；`gh release create "$TAG" dist/sanguosha-mini-* --title "三国杀·极简版 $TAG" --notes-file`，若 release 已存在则 `gh release upload --clobber` + `gh release edit` 更新标题/notes |
| `attach-macos` | needs `[macos, release]`；仅当 macos 成功且 release 成功时，下载 `sanguosha-mini-macos` artifact 并 `gh release upload "$TAG" ... --clobber` 补传 macOS 产物（即使 release 先发布，macos 后成功也会补传） |

**重要约定**：
- 每次功能/修复/文档实质更新都必须按第 11 节版本流程 bump `VERSION` 并在 README 更新日志顶部写对应 `### vX.Y.Z（日期）`；推送 main 后 CI 自动以 `vVERSION` 发布/更新 Release。**不要手动改已发布 tag 或删除 release**（除非明确回滚流程）。
- **已知 CI 现象**：v1.2.14 已升级全部 Actions 至原生支持 Node 24 的最新版本（`actions/checkout@v7`、`actions/upload-artifact@v7`、`actions/download-artifact@v8`、`msys2/setup-msys2@v2`），消除 Node 20 deprecation 警告。`macos-latest` 曾多次排队 15 分钟被取消，所以 release 不依赖它（Windows/Linux 产物仍会发布）。
- 版本一致性由 `version_check` job 门禁（`scripts/check_version.py`，v1.2.11 起）；`release` 依赖它，版本或更新日志错配将阻断发布。

---

## 8. 已知问题与待办（v1.2.14 全部闭环）

> **全部 P0 / P1 / P2 事项均已闭环完成**：P0-1 / P0-2（`v1.2.7`）、P1-3（`v1.2.8`）、P2-7（`v1.2.9`）、Windows MinGW 静态链接热修（`v1.2.10`）、架构第一弹 + 版本门禁（`v1.2.11`）、架构第二弹 P2-5（`v1.2.12`）、AI 逻辑深度进化 + P2-6 收口（`v1.2.13`）、P1-4 + P2-8 + 全量官方 FAQ 深度审计与 5000 局高强度 fuzz（`v1.2.14`）、AI 算法跃升（`v1.3.0`），以及 **`v1.4.0` 核心架构解耦（`PublicGameView` 编译期防透视、`PlayerController` 3 档难度与镜像 `--bench-ab`、`EventSink`/`ScopedSilentOutput` 静默提速、`RoleBelief` 版本号缓存、`SkillFlag` 与 `CardMeta` 声明式表、`SGS_SNAPSHOT 5`）**均已验收关闭。

### P0-1 全局牌堆数量状态：多个 `Game` 实例互相污染（已于 v1.2.7 修复）

- **状态**：已于 `v1.2.7` 修复——全局 `g_deckWithMounts` / `CARD_NUM[]` / `CARD_NUM_TOTAL` / `initCardCounts` 已移除，改为 `Game` 实例字段 `cardNum[CARD_TYPE_COUNT]` / `cardNumTotal` / `deckWithMounts`；`initDeck()` 与 `loadSnapshot()` 仅维护本实例；AI 未知牌池辅助函数显式接收 `cardNum` / `withMounts`；`smoke_test` 与 `selftest` 均已同步并新增并存实例回归。

- **位置**：`src/card.h`（`inline bool g_deckWithMounts`、`inline int CARD_NUM[]`、`CARD_NUM_TOTAL`、`initCardCounts`）；`Game::initDeck()`（`src/game_core.cpp`）与 `snapshot.cpp` 的 `loadSnapshot()` 会重写这些全局量；`src/ai.h` 的未知牌池构造/统计直接读取 `CARD_NUM`/`g_deckWithMounts`。
- **问题**：两个 `Game` 同时存在且牌堆配置不同（153 vs 160）时，后者初始化会污染前者；`validateInvariants()` 误报。实测：
  ```
  Game a(1); a.initDeck(false); Game b(2); b.initDeck(true);
  a.validateInvariants() -> FAIL: card count mismatch for type 34: actual 0 expected 1
  ```
- **影响**：未来并行自检 / 多房间服务端 / 同进程多局并存必然出错；当前自检串行未覆盖。
- **修复方案（v1.2.7 已实施）**：把牌数配置改为 `Game` 实例字段 `int cardNum[CARD_TYPE_COUNT]`、`int cardNumTotal`、`deckWithMounts`，`initDeck` 填充实例数组；AI 估计/记牌函数（`ai.h/ai.cpp`）显式传入当前实例的 `cardNum` / `withMounts`（`game_target.cpp` 原本未直接引用全局量）；`smoke_test` 断言同步；`snapshot.cpp` 删除对全局 `initCardCounts` 的依赖；新增 `verify` 测试：两个不同牌堆配置的 `Game` 并存（含反向初始化顺序）均通过 `validateInvariants`。

### P0-2 `Game::loadSnapshot()` 非事务：加载被拒绝时会破坏目标 `Game`（已于 v1.2.7 修复）

- **状态**：已于 `v1.2.7` 修复——解析后在临时 `Game staging` 中构建全部 Player、计算实例牌堆计数并调用 `validateInvariants()`，全部通过后才整体提交；任何失败路径不触碰目标对象，原 `saveSnapshot()` 逐字节与 `turnBoundaryHook` 不变；成功后清空旧 `turnBoundaryHook`；`SGS_SNAPSHOT 2` 格式不变。

- **位置**：`src/snapshot.cpp` 的 `Game::loadSnapshot`。解析到 `SnapGameData` 后，在调用 `validateInvariants()` **之前**就 `seatOrder.clear()`、重建 `Player`、覆盖 `rng/turnNo/.../drawPile`、`initCardCounts(deckWithMounts)`。
- **问题**：重复 uid 等导致 `loadSnapshot` 返回 false 时，`target` 已被改写成损坏状态；此外失败路径不清 `turnBoundaryHook`，且改动全局 `CARD_NUM`。实测：对合法 Game 加载重复 uid 快照 → `loadSnapshot=false (snapshot invariants: duplicate card uid=208 in drawPile)`，随后 `target.validateInvariants()` 返回 false（同错误）。
- **修复方案（v1.2.7 已实施）**：在临时 `Game` 中完成 Player 构造、实例牌堆计数计算与不变量校验，成功后再整体提交（移动所有权/字段并重绑 `Player::game`）；失败保持原对象逐字节不变；成功后清空旧 `turnBoundaryHook`；补 `--verify` 测试覆盖拒绝损坏快照后 `target.saveSnapshot()` 与加载前一致。

### P1-3 AI 隐藏信息 / 日志泄漏（已于 v1.2.8 修复）

- **状态**：已于 `v1.2.8` 修复——(1) `Game::aiPickFanjianSuit(observer, source)` 改为只读观察者明牌记忆（`knownOppHand/knownOppOwner`，区分确知在源手里与确知在别人手里）、`buildUnknownPoolBySuitAll` 未知牌池花色分布与公开的源手牌张数，按 `expected[s] = knownSuit[s] + unknownH * remSuit[s] / remTotal` 估算，不再读取 `source->handCards`；(2) 身份局新增 `Player::lordStance` 站边信念（由公开行为经 `Game::recordPublicAction()` 更新）与 `Game::aiHostility/aiIsAlly/aiIsFoe`，AI 决策（目标评分、群体锦囊/桃园期望、救援、无懈、仁德/结姻/青囊/离间/激将/突袭/遗计/观星/裸衣/流离/借刀/铁索/奇袭/解控/反间目标等）统一改走公开信念，`Game::omniscientAI`（默认 `false`）可切回全知视角；非身份局退化为 `sameTeam`，输出逐字节不变；(3) 身份局 AI 日志全部中性化（结算前不含 队友/敌方/敌人/忠臣/反贼/内奸/同阵营/盟友/己方）；(4) `SGS_SNAPSHOT 3` 持久化 `lordStance` 与 `omniscientAI` 并校验范围/标志；(5) `--verify` 新增对应场景（462 → 532 项），5/8 人 AI 对局结算前日志零身份词扫描。

- **原始问题（保留供回溯）**：`src/game_skills.cpp` 的 `aiPickFanjianSuit(const Player* source)` 直接统计 `source->handCards` 真实花色数量 —— 目标 AI 偷看了周瑜手牌；身份局 `sameTeam`/AI 使用**真实身份**决策且 AI 日志输出“队友/敌方”，人类玩家可从日志反推隐藏身份。
- **原建议**：复用未知牌池概率估计最大概率花色；引入轻量 `PlayerView`/信念接口或 `omniscientAI` 开关；补测试：反间选花色不读取源真实手牌、身份局人类视角下 AI 日志不出现身份/队友/敌方字样。

### P1-4 README 过期/历史内容（已于 v1.2.11 + v1.2.14 彻底闭环）

- **状态**：已全部完成——`v1.2.11` 落地 `scripts/check_version.py` 与 CI `version_check` 门禁；`v1.2.14` 彻底清理 `README.md` 与 `build-guide.txt` 中的旧测试文件名（`test_round26`、`test_round20~25`、`test_general19`、`test_ai18`、`test_fix17`、`test_extra14`、`test_2v2` 等）与过时规则段落，整合为与现行代码逐项一致的权威文档，同时完整保留「更新日志」各 `### vX.Y.Z` 章节。

### P2-5 快照格式与维护性（已完成：v1.2.12）

- **状态**：已于 `v1.2.12` 完成，并在 `v1.4.0` 升级为 `SGS_SNAPSHOT 5`（`pflags` 新增 `aiDifficulty`）——`SGS_SNAPSHOT 4` 将 `g` 行（18 键）与 `pflags` 行（25 键）升级为自描述 `key=value`，经 `KvOut`/`KvIn` 集中读写并严格校验（必填键恰好一次、拒绝缺失/重复/未知键/非 key=value/非法布尔/整型越界；`lordStance ∈ [-100,100]`、`modeIdx`、`nextCardUid >= 1`、非负账本等）；拒绝旧版 1/2/3 与未来版本；`pattr`/`pcounts`/`equip`/牌块保持原格式（`pattr` 仍为位置字段，`corruptSnapshotFirstPlayerHp` 继续适用）。
- **轻量 staging 构造**：`Game` 新增私有 `SnapshotStagingTag` 轻量构造（`Game staging(SnapshotStagingTag{})`），不创建默认 Player、不调用 `initDeck` 构建/洗牌，消除每次加载快照的冗余洗牌；事务性（staging → `validateInvariants` → 整体提交）不变。
- **测试**：`tests/selftest_common.h` 新增 `snapshotReplaceField/RemoveField/AppendField/SetVersion` 键值行辅助；`--verify` 新增 `SGS_SNAPSHOT 4` 专项（全字段 round-trip、20 类损坏快照拒绝且目标逐字节不变、版本 1/2/3/99 拒绝、5 模式边界续跑等价），`--verify` 895 → 1000。

### P2-6 代码规模与可扩展性（已完成：v1.2.11 + v1.2.12 + v1.2.13；v1.4.0 进一步完成 PublicGameView / PlayerController / EventSink / SkillFlag / CardMeta 解耦）

- 已完成（v1.2.11，行为零变化）：新增 `DamageContextGuard`（两重载）与 `Game::dealSkillDamage`，收口 `shaStrike`/`duelLoop`/`useDuel`/`useNanman`/`useWanjian`/`useHuogong`/`useLijianSkill`/`useFanjianSkill`/`刚烈`/`闪电` 全部伤害上下文，`src/` 无守卫外手工改写；`game_cards.cpp` 拆出 `game_sha.cpp`（1640 → 857 行 + 789 行）；`tests/selftest.cpp` 拆为 `selftest_common.h` + `selftest.cpp`（417）+ `selftest_rules.cpp`（1196）+ `selftest_rules_faq.cpp`（1319）+ `selftest_identity.cpp`（420），单文件均 < 1500 行；5 模式固定种子（`seed=20261219`）重构前后输出逐字节一致。
- 已完成（v1.2.12，行为零变化）：`general.h`/`general.cpp` 拆为公共头 `general.h`（203 行）+ `general.cpp`（76 行）+ `general_shu.cpp`（300）+ `general_wu.cpp`（222）+ `general_wei.cpp`（663）+ `general_qun.cpp`（104）；外部无任何具体武将类引用，`GeneralRegistry::count()==28` 与下标 0..27 完全锁定；5 模式固定种子输出与 v1.2.11 逐字节一致。
- 已完成（v1.2.13，P2-6 收口）：`src/ai.cpp` 拆分为 `src/ai.cpp`（856 行：牌池/概率估计、无懈极性决策、酒杀连招、拆牵/明牌火攻/威胁/群体锦囊评估）与 `src/ai_play.cpp`（880 行：决斗/苦肉/制衡/奇袭与 `aiPlayPhase` 出牌阶段主循环），单文件均 < 900 行；新增 `tests/selftest_ai.cpp`（`runVerifyAi`，+66 checks）。余下 `game_skills.cpp`（1175 行）、`game_play.cpp`（1011 行）处于合理规模；后续按需整理。

### P2-7 规则边界场景待补（已于 v1.2.9 完成）

- **状态**：已于 `v1.2.9` 全部核查、修复并补齐 `--verify` 回归矩阵（532 → 863 项）：
  - **方天画戟 + 大乔【流离】**（已修）：`shaStrike` 传入 `shaTargets` 排除同一张【杀】已指定目标并追加新转移目标，`liuliTargetsAfter` 同时重算弃置武器与进攻马（`-1` 马）后的攻击范围；
  - **方天+【酒】/铁索连环/装备转化边界**（已验证并补测）：单张【杀】统一消耗 `isJiuActive` 全目标增伤，青龙追杀不继承【酒】，装备区红牌/武器本体【武圣】与【丈八蛇矛】不误触发方天；
  - **武器/防具 FAQ 矩阵**（已修+补测）：【贯石斧】排除自身并修复孙尚香 AI 弃双装备【枭姬】下标偏移；【青龙偃月刀】追击支持【武圣】/【龙胆】转化并过滤【仁王盾】/【藤甲】；【寒冰剑】改为仅弃手牌/装备（不含判定区）且防止伤害不触发【奸雄】【遗计】【刚烈】【反馈】；补齐【古锭刀】+【白银狮子】、【朱雀羽扇】+【藤甲】+【铁索】、【麒麟弓】+【枭姬】、【仁王盾】矩阵；
  - **周瑜全边界与拼点 `Game::pindian`**（已修+补测）：修复 AI 周瑜对玩家目标发动【反间】时绕过花色菜单的问题；验证无限火力【英姿】摸 4、【反间】对曹操/夏侯惇/空城诸葛亮/藤甲/濒死/回合重置/玩家目标花色菜单、以及 `Game::pindian` 返回值/连营/不变量；
  - **身份局 5/8 人多人结算、主公技与终局**（已修+补测）：补齐 5/8 人【五谷】【桃园】【铁索】【无懈】与【激将】【护驾】【救援】【伪帝】；修复南蛮/万箭/方天/铁索传导/判定闪电传导击杀主公后立即中止结算，以及全员阵亡平局 `ModeIdentity::isGameOver` 返回 `true`。

### P2-8 CI / 工具链改进（已于 v1.2.11 + v1.2.14 彻底闭环）

- 已完成（v1.2.11）：`scripts/check_version.py`（`--check-self` 13 例 + 仓库校验）接入 CI `version_check` job，`release` 依赖它；
- 已完成（v1.2.14）：升级 `.github/workflows/ci.yml` 全部 Actions 至原生 Node 24 最新主版本（`actions/checkout@v7`、`actions/upload-artifact@v7`、`actions/download-artifact@v8`、`msys2/setup-msys2@v2`），彻底消除 Node 20 deprecation 警告；
- 已完成（v1.2.14）：补充根目录标准 MIT `LICENSE`（2026，UTF-8 无 BOM + LF），同步更新 `README.md` 开源许可说明并纳入三平台 Release 归档包。

---

## 9. 推荐下一步路线

| 阶段 | 内容 | 关键文件 | 验收 |
| --- | --- | --- | --- |
| Step 1（已完成，v1.2.7） | 修复 P0-1 全局牌堆计数 + P0-2 快照事务化；补回归测试；升版本并写更新日志 | `card.h`、`game_core.cpp`、`ai.h/ai.cpp`、`game_target.cpp`、`snapshot.cpp`、`tests/selftest.cpp`、`README.md`、`VERSION` | 两个不同牌堆 `Game` 并存通过不变量；损坏快照被拒后原对象 `saveSnapshot()` 逐字节不变；`make test` + `--verify`（新增检查）全绿；fuzz 全模式通过 |
| Step 2（部分完成，v1.2.11） | README 文档清理 + `scripts/check_version.py` + CI 接入（VERSION/日志一致性） | `README.md`、`scripts/check_version.py`、`.github/workflows/ci.yml`、`CONTRIBUTING.md` | `check_version.py` 正反自测 + CI `version_check` 门禁已在 v1.2.11 完成；README 历史章节清理待续 |
| Step 3（已完成，v1.2.8） | AI 公开信息整改：反间目标用记牌+未知池花色概率；身份局 `lordStance` 公开信念 + `aiHostility/aiIsAlly/aiIsFoe` + `omniscientAI` 开关；日志脱敏；`SGS_SNAPSHOT 3` | `player.h/.cpp`、`game.h`、`game_core.cpp`、`game_skills.cpp`、`game_turn.cpp`、`game_cards.cpp`、`game_target.cpp`、`ai.cpp/ai.h`、`general.cpp`、`snapshot.cpp`、`tests/selftest.cpp`、`README.md`、`HANDOFF.md`、`VERSION` | 反间不再读真实手牌（同公开状态不同真实手牌结果相同）；身份局结算前日志零身份词；`--verify` 532 项 + fuzz 全模式通过；非身份局输出逐字节不变 |
| Step 4（已完成，v1.2.9） | 官方 FAQ 规则边界修复与回归矩阵（第 8 节 P2-7 清单） | `game.h`、`game_cards.cpp`、`game_skills.cpp`、`game_turn.cpp`、`game_play.cpp`、`ai.cpp`、`player.cpp`、`mode.cpp`、`tests/selftest.cpp` | `--verify` 863 项（+331）、`smoke_test` 212 项、CTest 4/4、全模式 `ai`/`script` fuzz 各 1250 局全过 |
| Step 5（已完成，v1.2.11） | 架构第一弹：`DamageContextGuard`/`dealSkillDamage` 伤害上下文收口；拆分 `src/game_sha.cpp` 与 `tests/selftest_common.h`+`selftest_rules*.cpp`/`selftest_identity.cpp`；`scripts/check_version.py` + CI `version_check` | `game.h`、`game_core.cpp`、`game_sha.cpp`、`game_cards.cpp`、`game_skills.cpp`、`game_turn.cpp`、`general.cpp`、`tests/*`、`scripts/check_version.py`、`.github/workflows/ci.yml`、`Makefile`、`CMakeLists.txt` | 5 模式固定种子（`seed=20261219`）重构前后输出逐字节一致；`--verify` 895 项（+32）、`smoke_test` 212、CTest 4/4、`check_version --check-self` 13 例、fuzz 各 1250 局全过 |
| Step 6（已完成，v1.2.12） | 架构第二弹：快照键值结构化 `SGS_SNAPSHOT 4` + 轻量 `SnapshotStagingTag` 构造 + 28 武将按势力拆分（`general_{shu,wu,wei,qun}.cpp`） | `game.h`、`game_core.cpp`、`snapshot.cpp`、`general.h`、`general.cpp`、`general_shu/wu/wei/qun.cpp`、`tests/selftest*.cpp/.h` | 行为零变化（5 模式 `seed=20261219` 输出 SHA-256 5/5 与 v1.2.11 一致）；`--verify` 1000 项（+105）、`smoke_test` 212、CTest 4/4、fuzz 各 1250 局、objdump 零 MinGW DLL 全过 |
| Step 7（已完成，v1.2.13） | AI 逻辑深度进化（方天多人估值、装备技能联动、酒杀、无懈极性重构、明牌火攻、内奸三阶段控场）+ `src/ai_play.cpp` 拆分 + 800 局跨模式基准 | `ai.h/ai.cpp/ai_play.cpp`、`game.h`、`game_core.cpp`、`game_cards.cpp`、`game_target.cpp`、`tests/selftest_ai.cpp` | `--verify` 1066 项（+66）、`smoke_test` 212、CTest 4/4、250×5 `ai`/`script` fuzz、800 局跨模式基准、objdump 零 MinGW DLL 全过 |
| Step 8（已完成，v1.2.14） | 全量官方 FAQ 深度审计 + 控制台速查校准 + README 历史清理（P1-4）+ CI Node 24 Actions 升级 & MIT `LICENSE`（P2-8）+ 5000 局高强度 fuzz 收官 | `game.h`、`game_core.cpp`、`game_turn.cpp`、`game_play.cpp`、`game_sha.cpp`、`game_skills.cpp`、`player.h/.cpp`、`general_{shu,wu,qun}.cpp`、`tests/selftest_audit.cpp`、`.github/workflows/ci.yml`、`LICENSE`、`README.md`、`HANDOFF.md`、`build-guide.txt`、`CONTRIBUTING.md` | `--verify` 1217 项（+151）、`smoke_test` 212、CTest 4/4、5000 局全模式高强度 fuzz（2500 `ai` + 2500 `script`）、`objdump` 零 MinGW DLL + 纯净 `System32` PATH 复核、`check_version.py` 全过 |
| Step 9（已完成，v1.3.0） | AI 算法跃升：5 处 AI 瑕疵修复 + 精确贝叶斯 3 维身份信念 + 候选动作 EV 评分器 + 弃牌协同 + `--bench` 量化评测 | `ai.h/ai.cpp/ai_play.cpp`、`game_core.cpp`、`game_target.cpp`、`player.cpp`、`tests/selftest_ai.cpp`、`tests/selftest.cpp` | `--verify` 1290 项（+73）、`smoke_test` 212、CTest 4/4、250×5 fuzz、1400 局 `--bench` 全过 |
| Step 10（已完成，v1.4.0） | 核心架构解耦：`PublicGameView` 编译期防透视、`PlayerController` 3 档难度与镜像 `--bench-ab`、`EventSink`/`ScopedSilentOutput` 静默提速、`RoleBelief` 版本号缓存、`SkillFlag` 位标志、声明式 `CardMeta`、`SGS_SNAPSHOT 5` | `ai_view.h`、`controller.h/.cpp`、`ai.h/ai.cpp/ai_play.cpp`、`game_core.cpp`、`game_play.cpp`、`game_target.cpp`、`game_turn.cpp`、`general.h`、`general_{shu,wu,wei,qun}.cpp`、`card.h`、`console.h/.cpp`、`player.h`、`snapshot.cpp`、`tests/selftest_arch.cpp`、`tests/selftest*.cpp/.h` | 默认 `AI_TACTICAL` 5 模式输出与 v1.3.0 逐字节一致；`--verify` 1380 项（+90）、`smoke_test` 212、CTest 4/4、250×5 fuzz、`--bench-ab` 镜像胜率梯度显著、`identity8` 200 局 2238→416 ms、objdump 零 MinGW DLL 全过 |

**每次完成一个阶段**：按第 11 节流程 `VERSION` 递增（语义化：功能新增升 MINOR，修复/重构/文档升 PATCH）→ README 更新日志顶部写 `### vX.Y.Z（YYYY-MM-DD）` → 中文 Conventional Commits 提交 → 推送 `main` → 等待 CI/Release 成功 → 在本机 `.workbuddy/memory/YYYY-MM-DD.md` 追加工作日志。

---

## 10. 扩展配方（给后续开发/新增内容）

### 10.1 新增武将

1. 在对应势力实现文件（`src/general_shu.cpp`/`general_wu.cpp`/`general_wei.cpp`/`general_qun.cpp`）中新增 `class GeneralXxx : public StandardGeneral`（声明 `name/faction/maxHp/skillNames/desc/aiThreatMod/isFemale` 等；技能标识按需覆盖 `isX/hasX`；主动技能覆盖 `activeSkillKey/activeSkillName/useActiveSkill`；触发型覆盖 `onTurnStart/onDrawPhase/onPlayPhase/onDiscardPhase/onDamaged/onLoseLastHandCard/onCardUsed/onEndPhase/onShaTargeted` 等），并在该文件底部新增工厂函数 `std::unique_ptr<General> createGeneralXxx() { return std::unique_ptr<General>(new GeneralXxx()); }`。
2. `src/general.h` 的工厂声明区添加 `std::unique_ptr<General> createGeneralXxx();`；在 `src/general.cpp` 的 `GeneralRegistry::Holder::Holder()` 末尾追加 `list.push_back(createGeneralXxx());`（**追加而不是插入中间**，保持既有下标 0..27 稳定；`inStandardPool()` 自动进池）。不要依赖跨翻译单元静态对象构造顺序。
3. 若主动技能需要新状态：`Player` 增加 `xxxUsed` 等字段（构造初始化顺序匹配声明顺序）→ `game_turn.cpp` 的 `startTurn` 重置 → `snapshot.cpp` 的 `SnapPlayerData` + save `KvOut` 加一行 + load `KvIn::readBool/readInt` 加一行（并提升 `SGS_SNAPSHOT` 版本，当前 4）。主动技能实现放 `src/game_skills.cpp`（声明放 `game.h`），参照 `useZhihengSkill/useFanjianSkill`；在 `game_play.cpp` 的 `playPhase` 提示/快捷键（自动读 `activeSkillKey`，但文本列表/帮助手写处要加）和 `showRuleHelp` 中补说明；AI 主动技能通常需要 `ai.cpp` 的 `aiTriedMask` 新位（当前已用 1/2/4/8/16）与肢体判断、`aiThreatMod/对手 AI 应对`。
4. 规则实现优先复用 `takeHandCardAt/takeOwnCardAt/gainCard/consumeHandCard/noteCardUsed/noteKnownCard`；新技能伤害走统一入口 `g->dealSkillDamage(source, target, amount, elem)`（无伤害牌 `DamageContextGuard`，不再手工清 `hasDamageCard`）；不要按牌面字段手工比较身份，用 `samePhysicalCard`；技能标识覆写 `skillFlags()` 一行并新增对应 `SKILL_*` 位（不再写 `virtual bool isX()`）；AI 公开信息估算经 `PublicGameView`（`src/ai_view.h`）；`aiTriedMask` 使用 `AiTriedBit` 枚举。
5. 测试：在 `tests/selftest_rules.cpp`（或 `selftest_identity.cpp`）的 `runVerifyRules` 中找一个 `predXxx` + 场景（注册/标池/元数据、技能正例/反例/边界/快照），公共夹具在 `selftest_common.h`；`smoke_test` 若涉及核心不变量可加。文档：README 武将一览表、规则章节、–verify 计数、更新日志 + `VERSION`。运行 `mingw32-make test` + 大 fuzz。

### 10.2 新增卡牌

1. `src/card.h`：在 `CardType` 枚举中加牌名（注意 `CARD_TYPE_COUNT` 自动变化，所有 `[CARD_TYPE_COUNT]` 数组自动适配）、`DECK`/`MOUNT_DECK` 增加花色点数条目、在声明式 `CARD_META[]` 按枚举顺序补一行（名称/分类/射程/评分/锦囊距离/响应牌；`static_assert(CARD_META_COUNT == CARD_TYPE_COUNT)` 会强制同步，分类/射程/评分函数自动适配）、必要时更新 `cardNameOf` 的【杀】属性特判与 `cardLabel` 文案。
2. `src/game_cards.cpp`（【杀】与武器/防具相关放 `src/game_sha.cpp`）：新增 `useXxx`；在 `Game::use...` 调用处（AI 出牌阶段 `aiPlayPhase`、玩家直选 `tryPlayHandCard`、`legalTargets`、目标选择、无懈/距离/次数、响应处理）接入；状态影响若新则更新 `validateInvariants` 与 snapshot；`showRuleHelp` 更新。若牌数是新的 153/160 计数，同步 `smoke_test`/README。
3. `tests/selftest_rules.cpp` 增加正例/边界/非法目标场景；需要时更新 `README` 和版本日志。

### 10.3 新增模式

1. `src/mode.h`：继承 `GameMode` 实现参数和钩子；`ModeRegistry::Holder()` 末尾 `registerMode` 风格 `List.push_back(unique_ptr<GameMode>(new ModeXxx(...)))`（追加）。
2. 若人数 >2：`main` 菜单/`Game::setMode` 流程在 `game.h/game_core.cpp` 的 `run()` 中按 `mode` 类型调用座位初始化（如 `setupTeamSeats/setupIdentitySeats` 或新 `setupXxxSeats`），`ModeRegistry` 序号变化会反映到 README/测试自动循环（`ModeRegistry::count()` 已用于 selftest 的快照/回放/重放、fuzz `--mode all`、simulation 列表）。
3. 队伍/身份/胜负：更新 `sameTeam/enemiesOf/alliesOf/firstAliveEnemy/seatMapText` 等；`assignIdentities` 如涉及身份。快照 `modeIdx` 与 `seatOrder` 会自动保存，但仍需验证。
4. 更新 `showRuleHelp`/README/菜单文案；`tests/selftest.cpp` 的 `runVerify()` 自动覆盖新模式的快照/回放/重放（循环 `ModeRegistry::count()`），另加模式专属规则场景到 `tests/selftest_rules.cpp` / `selftest_identity.cpp`。

### 10.4 新增自检场景 / 修改快照

- 新场景加在 `tests/selftest_rules.cpp`（`runVerifyRules`）、`tests/selftest_rules_faq.cpp`（`runVerifyFaqRules`）或 `tests/selftest_identity.cpp`（`runVerifyIdentity`）中，用 `vr.check(...)`；公共夹具（`takeCardMatching/findGeneral/predXxx/ScopedConsoleInput/ReplayInput/setupIdentity5/8` 等）见 `tests/selftest_common.h`；核心/快照/回放类加到 `tests/selftest.cpp` 的 `runVerify()`。每个场景用固定 seed 的 `Game g(0x....);`，必要时先用 `takeCardMatching`/`gainCard` 构造手牌并用 `ScopedCoutCapture` 吞输出；修改状态后用 `g.validateInvariants(&err)` 断言；快照变形测试需 `turnBoundaryHook` + `StopRun`（参考已有 `runAndSnapshotAtTurn`）。计数更新到 README 的 `--verify` 数字。
- 修改快照字段：见第 5.4 节；`SGS_SNAPSHOT` 版本号递增并在 `snapshot.cpp` 顶部注释、README/CONTRIBUTING 说明；`g`/`pflags` 为 `key=value`（`KvOut`/`KvIn`），新增字段在 save/load 各加一行命名读写并在 `KvIn` 之后做范围校验，同步 `SnapGameData`/`SnapPlayerData`；`tests/selftest.cpp` 里旧的 `"SGS_SNAPSHOT 99\n"` 测试保留用于拒绝未来版本；`snapshot round-trip` 测试会覆盖；`corruptSnapshotDeckFlag` 使用 `snapshotReplaceField(snap, "g", "deckWithMounts", ...)`，键值行操作辅助在 `tests/selftest_common.h`。

---

## 11. 提交、版本与发布规范（强制，详见 `CONTRIBUTING.md`）

1. **编码与行尾**：UTF-8（无 BOM）、LF；`.gitattributes` 已设 `* text=auto eol=lf`；不要提交 `build/`、`build-cmake/`、`*.exe`、`*.o`、`failures/`（`.gitignore` 已覆盖，`dist/` 也忽略）。
2. **每次更新必做版本记录**（用户明确要求）：递增 `VERSION`（语义化 `MAJOR.MINOR.PATCH`：新功能/模式/武将升 MINOR；修复/重构/文档升 PATCH；不兼容升 MAJOR 且 footer `BREAKING CHANGE:`）→ 在 `README.md` 的「更新日志」顶部加 `### vX.Y.Z（YYYY-MM-DD）`，写清新增/修复/改进/测试 → 与代码在同一个 PR/提交组内。
3. **Conventional Commits**（中文正文可）：`feat(scope): ...`、`fix(core): ...`、`test(selftest): ...`、`docs: ...`、`refactor(...)`、`chore(...)`；scope 常用 `core/cards/skills/general/ai/snapshot/rng/selftest/ui/build/ci/docs`；一个提交只做一件逻辑事；每个提交尽量可编译。
4. **测试门禁**：`mingw32-make test`（或 `ctest` 4 项）→ Linux/macOS 建议 `-DSGS_SANITIZE=ON` 跑一遍（本地无 sanitizer 可用 Windows MinGW 验证基本路径；CI 会跑 ASan/UBSan）→ 大 fuzz 至少 `--fuzz --games 250 --mode all --policy ai/script` 或更多。
5. **推送与发布**：分支 `main`；推送后 GitHub Actions 自动构建测试并按 `VERSION` 发布 `v<version>` Release（Linux+Windows 成功即发布；macOS 成功由 `attach-macos` 补传）；`PR` 运行完整测试但不发布。不要手动修改已发布 Release/tag（除非明确回滚并在 README 记录）。
6. **不要破坏**：`rng.h` 跨平台算法、快照版本说明、既有不变量、已有测试期望的字节/行为（重构要求同种子三模式输出逐字节一致）；不要 `git push --force`；不要把本机代理写进仓库配置；不要引入第三方依赖到 `src/`。

---

## 12. 交接自检清单（接手后 30 分钟内）

- [ ] 读本文 + `CONTRIBUTING.md` + `README.md` 的更新日志/工程约定/官方规则核对记录。
- [ ] 在项目根目录（`D:/Dev/CppProjects/sanguosha-mini`）运行 `mingw32-make test`（或 CMake/CTest），确认 smoke 212 / verify 1380 / fuzz 小规模通过；确认 `git status` 干净、分支 `main` 与 `origin/main` 同步。
- [ ] 用 `python3 scripts/release_notes.py 1.4.0` 与 `python3 scripts/check_version.py`（含 `--check-self`）验证版本说明与更新日志一致；看 `gh release list` 最近 Release 与三平台产物。
- [ ] 第 8 节全部 P0/P1/P2 项（`v1.2.7`~`v1.4.0`）均已闭环完成；后续可按用户新需求规划下一阶段演进。
- [ ] 若继续改代码：先建任务列表，按第 11 节先改 `VERSION` + README 更新日志，再提交、推送、观察 CI Release。
- [ ] 每次完成后把摘要追加到 `.workbuddy/memory/YYYY-MM-DD.md`（工作区记忆，不提交）。

---

## 13. 关键符号 / 文件速查

- 游戏构造与主循环：`src/game.h` `Game(seed)`、私有 `SnapshotStagingTag` 轻量构造（仅 `loadSnapshot` 使用）、`run()`、`runLoop()`、`turnBoundaryHook`；`src/game_core.cpp`。
- 状态不变量：`Game::validateInvariants(std::string*)`（`src/game_core.cpp`）、`InvariantViolation`；`enforceInvariants` 为文件内静态函数，触发点 `dealInitial/startTurn/runEnd`。
- 快照：`src/snapshot.cpp` `saveSnapshot()/loadSnapshot()`；`SGS_SNAPSHOT 5`（`g`/`pflags` 为 `key=value`，`pflags` 26 键含 `aiDifficulty`，`KvOut`/`KvIn` 严格校验，拒绝 1/2/3/4/99）；轻量 staging 构造 `Game(SnapshotStagingTag)`；`tests/selftest_common.h` `runAndSnapshotAtTurn/resumeFromSnapshot/snapshotReplaceField/snapshotRemoveField/snapshotAppendField/snapshotSetVersion/corruptSnapshotDuplicateUid/corruptSnapshotFirstPlayerHp/corruptSnapshotDeckFlag`；`tests/selftest.cpp` 2g 快照专项。
- 身份局 AI 公开信念：`Player::lordStance`、`Game::recordPublicAction/aiHostility/aiIsAlly/aiIsFoe/omniscientAI/aiPickFanjianSuit`（`game.h/game_core.cpp/game_skills.cpp`）；`Game::beliefEpoch` + `cachedRoleBeliefs`/`computeRoleBeliefsUncached`（`ai.cpp`，`invalidateRoleBeliefCache()` 在立场变化/阵亡/身份分配/主公变更/快照提交时调用）。
- 架构解耦（v1.4.0）：`PublicGameView`/`PublicPlayerView`（`src/ai_view.h`）；`PlayerController`/`HumanConsoleController`/`AiController` 与 `Game::controllerFor`（`src/controller.h/.cpp`）；`AiDifficulty`/`AiTriedBit`（`player.h`）；`EventSink`/`ConsoleEventSink`/`NullEventSink`/`NullStreambuf`/`ScopedSilentOutput`/`isOutputSilent`（`console.h/.cpp`）；`SkillFlag`/`skillFlags()`（`general.h`）；`CardMeta`/`CARD_META[]`（`card.h`）。
- 选牌/边界：`playerPickHandCard/playerPickOwnCard/playerPickTypeCard`（`game_play.cpp`）；`takeHandCardAt`（`player.cpp`）；`takeOwnCardAt`（`game_play.cpp`）。
- 伤害上下文：`DamageContextGuard`（`game.h/game_core.cpp`，两重载）、`Game::dealSkillDamage`（`game_core.cpp`）、`Player::takeDamage`（`player.cpp`）；旧 `DamageSourceGuard` 保留；`src/` 中不再有守卫外的手工 `hasDamageCard/currentDamageCard` 改写；【杀】链路在 `src/game_sha.cpp`。
- 武将注册/池：`src/general.h` 工厂声明 `createGeneralXxx()`、`GeneralRegistry`/`GeneralPoolRegistry`；`src/general.cpp` `GeneralRegistry::Holder::Holder()`（按 0..27 固定顺序调用工厂）、`GeneralNone`、`GeneralPoolRegistry::drawFromPool`；各武将实现位于 `src/general_{shu,wu,wei,qun}.cpp`（如 `GeneralZhouYu` 在 `general_wu.cpp`）。
- 模式：`src/mode.h` `ModeRegistry::Holder()`、`ModeIdentity`；`src/mode.cpp` 身份胜负。
- 自检入口：`tests/selftest.cpp` `runVerify()`/`runFuzz()`/`main()` CLI；`tests/selftest_rules.cpp` `runVerifyRules()`；`tests/selftest_rules_faq.cpp` `runVerifyFaqRules()`；`tests/selftest_identity.cpp` `runVerifyIdentity()`；`tests/selftest_ai.cpp` `runVerifyAi()`；`tests/selftest_audit.cpp` `runVerifyAudit()`；公共夹具 `tests/selftest_common.h`。
- 发布：`scripts/release_notes.py`、`scripts/check_version.py`、`.github/workflows/ci.yml`、`VERSION`、`README.md` 更新日志。
- 本机已知备忘：`mingw32-make`（无 `make`）、`g++ 16.2`、CMake/Ninja/ctest、`gh` 已登录、工作区路径 `D:/Dev/CppProjects/sanguosha-mini`（纯 ASCII，原 Downloads 目录已废弃）；Windows 控制台 UTF-8 65001。

---

*交接文档结束。修改本文档时也请按第 11 节同步 `VERSION` 与 README 更新日志。*
