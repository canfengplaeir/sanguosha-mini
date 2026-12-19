# 三国杀 · 极简版（正式版 1.2）

军争篇官方真牌堆（1v1 153 张不含坐骑 / 多人模式 160 张含官方 7 张坐骑）、**28 名武将**（27 名具名武将进入「标将池」：五虎上将 + 标准版补齐 + 袁术，开局随机抽 5 名供玩家五选一）、
**1v1 单挑 / 无限火力 / 2v2 团队战 / 5 人、8 人身份局**、距离系统与座位位置显示、C++17 多文件工程。

当前版本：**v1.2.13**。每次更新的变更见下方[更新日志](#更新日志)；CI 全部测试通过后会自动打包并发布到 [GitHub Releases](https://github.com/canfengplaeir/sanguosha-mini/releases)。

## 更新日志

> 约定：每次更新必须递增根目录 `VERSION`，并在本节顶部按版本号记录变更（详见 [`CONTRIBUTING.md`](CONTRIBUTING.md) 第 4 节）。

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
| `src/card.h` | 牌的枚举、名称/花色/点数工具、官方牌堆定义（`DECK` 153 张 + `MOUNT_DECK` 7 张坐骑）、无全局状态纯计算辅助（`computeCardCounts` / `deckRedCount`；牌堆计数由 `Game::cardNum` / `cardNumTotal` 实例持有）、虚拟牌实体牌型（`physType`/`physicalCard`）、实体牌 `uid` 精确匹配（`samePhysicalCard`） |
| `src/rng.h` | 跨平台确定性随机源：`xoshiro256**` + 拒绝采样 `below()` + Fisher-Yates 洗牌 + `deriveSeed()`；不依赖标准库分布/洗牌实现 |
| `src/console.h` / `console.cpp` | 控制台输入输出抽象：`ConsoleInput` 接口（脚本化随机输入可注入）、`ScopedCoutCapture` 输出捕获 RAII |
| `src/player.h` / `player.cpp` | 角色状态：手牌、`std::optional<Card>` 装备槽、队伍、`knownOppOwner` 明牌牌主、`gainCard()` 统一入牌、`takeHandCardAt()` 边界检查与手牌账本、手牌展示顺序 `handDisplayOrder`、响应与伤害结算 |
| `src/general.h` | 武将接口与注册表公共头：`General` 基类虚接口（技能标识/牌型转化/回合钩子）、`StandardGeneral`、27 个具名武将工厂声明 `createGeneralXxx()`、`GeneralRegistry`（`Holder` 构造与 `holder()` 声明）、`GeneralPoolRegistry`（标将池 27 名具名武将，`drawFromPool()` 不重复随机抽样）；v1.2.12 起具体派生类定义迁入各势力文件 |
| `src/general.cpp` | 武将公共模块：`General` 基类默认实现（`onShaTargeted`/`useActiveSkill`）、`GeneralNone`（0 号无名占位）、`GeneralRegistry::Holder`（按固定 0..27 顺序调用各势力工厂注册）与 `holder()`、`GeneralPoolRegistry::drawFromPool` |
| `src/general_shu.cpp` | 蜀势力 8 名武将（关羽/张飞/赵云/马超/黄忠/诸葛亮/刘备/黄月英）的类定义、技能实现与工厂函数（下标 1,2,3,4,5,13,21,22） |
| `src/general_wu.cpp` | 吴势力 8 名武将（孙权/甘宁/黄盖/陆逊/大乔/孙尚香/吕蒙/周瑜）的类定义、技能实现与工厂函数（下标 6,7,8,16,19,23,24,27） |
| `src/general_wei.cpp` | 魏势力 7 名武将（甄姬/郭嘉/曹操/张辽/夏侯惇/司马懿/许褚）的类定义、技能实现与工厂函数（下标 9,10,11,12,15,17,18） |
| `src/general_qun.cpp` | 群势力 4 名武将（吕布/袁术/华佗/貂蝉）的类定义、技能实现与工厂函数（下标 14,20,25,26） |
| `src/mode.h` / `mode.cpp` | 模式接口与「1v1 单挑 / 无限火力 / 2v2 团队战 / 5 人、8 人身份局」；`ModeRegistry` 用 `unique_ptr` 持有，胜负判定按队伍或身份阵营 |
| `src/ai.h` / `ai.cpp` / `ai_play.cpp` | AI 策略层（v1.2.13 拆分）：`ai.h`（未知牌池 `buildUnknownPoolAll`、超几何概率、装备/坐骑/保留/拆牵估值、`IgnoreArmorGuard`）、`ai.cpp`（856 行：无懈极性决策、酒杀连招、拆牵/明牌火攻/威胁/群体锦囊评估）、`ai_play.cpp`（880 行：决斗/苦肉/制衡/奇袭与 `aiPlayPhase` 出牌阶段主循环） |
| `src/game.h` | `Game` 规则内核接口（`Game(seed)` 可复现构造、`Rng rng`、`randomInt`、`validateInvariants`、`InvariantViolation`）、`DamageSourceGuard` / `DamageContextGuard`（伤害来源与伤害牌 RAII 上下文）、`dealSkillDamage` 统一技能/环境伤害入口、私有 `SnapshotStagingTag` 轻量 staging 构造声明、`GameMode` 钩子接口与座次/目标/结算相关声明 |
| `src/game_core.cpp` | 规则内核·核心：确定性构造/析构（含 `SnapshotStagingTag` 轻量构造：不建默认 Player、不洗牌牌堆）、座位与队伍、距离与攻击范围、牌堆（实体牌 `uid` 分配）、判定翻牌（含【鬼才】【天妒】）、选将/选模式、开局、主循环与结算面板、状态不变量自检 `validateInvariants`、`DamageContextGuard`/`DamageSourceGuard` 与 `dealSkillDamage` 实现 |
| `src/game_target.cpp` | 规则内核·目标与 AI 辅助：`resolveWuxie`、`legalTargets`、目标选择（玩家/AI）、2v2 群体锦囊期望评估、威胁评估、`aiKeepValue`、对手技能判定标识 |
| `src/game_turn.cpp` | 规则内核·回合流程：濒死求桃与救援、回合开始/结束、判定阶段（延时锦囊、闪电传递与无来源雷伤） |
| `src/game_play.cpp` | 规则内核·出牌交互：状态面板、规则速查、出牌阶段直选与快捷键、玩家选牌辅助、弃牌阶段、拆/牵/装备取牌与移动、装备与菜单 |
| `src/game_sha.cpp` | 规则内核·【杀】结算链路（v1.2.11 拆出）：`shaStrike`（流离/雌雄双股剑/贯石斧/青龙偃月刀/古锭刀/寒冰剑/麒麟弓/仁王盾/藤甲等）、`useZhangba`、`collectConvertSha`/`useShaWithCard`/`useConvertSha`、`pickExtraShaTargets`（方天画戟多目标）、`useSha` |
| `src/game_cards.cpp` | 规则内核·卡牌结算：`consumeHandCard` 统一出牌入口、基本牌/锦囊/装备/坐骑效果、`duelLoop`（决斗）、铁索连环与重铸；`src/game_sha.cpp` 专注【杀】与武器/防具链路 |
| `src/game_skills.cpp` | 规则内核·武将与身份：制衡/苦肉/奇袭/国色/仁德/结姻/青囊/离间等主动技能、主公技（激将/护驾/救援）、身份分配与胜负、拼点、枭姬/空城/无双等技能查询 |
| `src/snapshot.cpp` | 状态快照/恢复：`Game::saveSnapshot()` / `Game::loadSnapshot()`，格式 `SGS_SNAPSHOT 4`（`g`/`pflags` 行为自描述 `key=value`，经 `KvOut`/`KvIn` 严格校验必填键恰好一次/未知键/非法布尔/整型范围，拒绝旧版 1/2/3 与未来版本）；`loadSnapshot()` 用轻量 `Game staging(SnapshotStagingTag{})` 构建并校验后整体提交，失败不改原对象与 `turnBoundaryHook`，重点保留 rng/uid/明牌记忆/虚拟牌 physType 等全部状态 |
| `src/simulation.h` / `simulation.cpp` | AI vs AI 静默模拟 N 局（统计武将胜率、平均回合数、队伍或身份阵营胜率） |
| `src/main.cpp` | 主菜单：开始对局 / 静默模拟 / 退出 |
| `tests/smoke_test.cpp` | 冒烟回归测试（牌堆守恒、实体牌 uid、明牌记忆、同归于尽平局、国色实体牌还原、反馈拿白银狮子回血、边界防护、不变量自检等） |
| `tests/selftest_common.h` | `sgs_selftest` 公共夹具头（约 688 行）：`InputAction`/`ScriptedInput`/`ReplayInput`/`ScopedConsoleInput`、`VerifyResult`、`runGameWithInput`/`runGameCaptured`、快照探针与 `SGS_SNAPSHOT 4` 键值行损坏构造辅助（`snapshotReplaceField/RemoveField/AppendField/SetVersion`、`corruptSnapshot*`）、`takeCardMatching`/`findGeneral`/谓词、`setupIdentity5/8`、`shrinkActions` 等（均为 `inline`） |
| `tests/selftest.cpp` | 自检可执行 `sgs_selftest` 主入口（约 589 行）：CLI、RNG、不变量故障注入、**回合边界快照→恢复→续跑的变形测试与事务回归**、`SGS_SNAPSHOT 4` 键值快照专项（全字段 round-trip / 严格校验 / 版本拒绝）、输入录制回放与 ddmin 缩小、fuzz、失败材料落盘与复现命令，并调用四个子套件 |
| `tests/selftest_rules.cpp` | 规则场景矩阵（一，约 1240 行）：基础规则/武将/方天画戟/周瑜/v1.2.8 公开信息视角/v1.2.11 伤害上下文守卫与 `dealSkillDamage`/v1.2.12 `GeneralRegistry` 0..27 顺序锁定 |
| `tests/selftest_rules_faq.cpp` | 规则场景矩阵（二）：v1.2.9 官方 FAQ 扩展（杀链路、武器/防具/技能组合矩阵、周瑜全边界与拼点） |
| `tests/selftest_identity.cpp` | 身份局场景矩阵：5/8 人身份分配、胜负口径、群体锦囊、主公技/伪帝、主公阵亡中止与终局全口径 |
| `tests/selftest_ai.cpp` | AI 策略专项套件（v1.2.13 新增）：方天多人估值、白银狮子/枭姬/连营/连弩换装联动、酒杀不浪费与斩杀线、无懈留牌自保与濒死救友、明牌火攻必中、身份局内奸三阶段控场与日志零泄密复检 |
| `CMakeLists.txt` / `Makefile` / `.gitignore` | CMake 与 Makefile 构建脚本（UTF-8 源码、依赖跟踪、`test`/`fuzz`/`selftest`/`clean` 目标、可选 ASan/UBSan）与忽略规则 |
| `VERSION` / `scripts/release_notes.py` / `scripts/check_version.py` | 当前版本号（`1.2.13`）、发布说明生成脚本（从 README 更新日志提取对应版本）与版本门禁校验脚本（检查 `VERSION` 语义化格式、更新日志顶部版本一致、正文非空；CI `version_check` job 运行） |
| `HANDOFF.md` | AI 交接文档：现状、架构入口、命令、不变量、已知问题（P0/P1/P2）、下一步路线与扩展配方 |
| `.github/workflows/ci.yml` | GitHub Actions：`version_check` 版本门禁、Linux GCC/Clang（ASan+UBSan）、macOS、Windows MinGW 多平台构建与测试；Linux+Windows+版本门禁通过即发布三平台 Release，macOS 成功后由 `attach-macos` 补传 |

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
./sgs_selftest --replay <gameSeed> --mode duel|barrage|team|identity5|identity8 --policy ai|script --out failures
```

`--verify` 当前共 **1066 项检查**（含五种模式快照变形测试、P0-1/P0-2 实例隔离与快照事务回归、身份局/方天画戟/周瑜技能/官方 FAQ 规则边界矩阵、v1.2.8 反间非透视/身份局公开信念/日志脱敏/快照场景、v1.2.9 方天流离/酒增伤/武器防具组合/周瑜与拼点/5&8 人多人结算与主公技/终局口径回归、v1.2.11 `DamageContextGuard` 嵌套恢复与 `dealSkillDamage` 不误触发【奸雄】回归、v1.2.12 `SGS_SNAPSHOT 4` 键值快照全字段 round-trip/严格键值校验/版本拒绝与 `GeneralRegistry` 0..27 顺序锁定、v1.2.13 AI 装备联动/酒杀/无懈/明牌火攻/内奸控场与日志零泄密专项、输入录制回放与 delta-debug 合成测试）。自检源码按职责拆分为 `tests/selftest.cpp`（核心/CLI）、`tests/selftest_rules.cpp`、`tests/selftest_rules_faq.cpp`、`tests/selftest_identity.cpp`、`tests/selftest_ai.cpp` 与公共头 `tests/selftest_common.h`。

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

## 2v2 团队战（新增）

- 4 个座位：**1 号位 玩家1（蓝队）· 2 号位 电脑甲（红队）· 3 号位 电脑乙（红队 AI）· 4 号位 队友（蓝队 AI）**；
  **1/4 号位一队、2/3 号位一队**，**一队全灭则另一队获胜**。
- **开局手牌**：1 号位 3 张、4 号位 5 张、2 与 3 号位各 4 张（先手方少 1 张、其后手队友多 1 张，两队总数各 8 张）。
- 牌堆 **160 张**：军争官方 153 张 + 官方 7 张坐骑（进攻马 -1：赤兔/大宛/紫骍；防御马 +1：绝影/的卢/爪黄飞电/骅骝）。
- **位置显示**：状态栏顶部打印座位环与「以当前角色为基准」的距离、可杀/不可及标记。
- **目标选择**：2v2 下打出【杀】【决斗】【顺手牵羊】【过河拆桥】【火攻】【借刀杀人】【乐不思蜀】【兵粮寸断】【铁索连环】时，
  会列出所有合法目标（座位、队伍、体力、手牌、距离、装备）；只有 1 个合法目标时自动选中（1v1 行为不变）。
- **群体锦囊**：【南蛮入侵】【万箭齐发】对所有其他角色按座次结算；【桃园结义】所有存活角色各回 1 点；
  【五谷丰登】亮出「存活人数」张牌、按座次逐个挑选；【铁索连环】可指定 1~2 名角色或重铸。
- **AI 队友意识**：群体锦囊先评估是否误伤队友；【桃园结义】看全队收益；濒死时只有队友会出【桃】救援；
  【无懈可击】会保护队友、抵消敌方锦囊；拆/牵/决斗/火攻/延时锦囊只对敌方使用；借刀优先逼敌人打自己人。
- **坐骑**：进攻马使「自己到别人」的距离 -1，防御马使「别人到自己」的距离 +1；【麒麟弓】命中后可弃置目标的一匹坐骑。

## 铁索连环规则（对齐官方规则集 3.0）

- **使用**：出牌阶段选择 1~2 名角色（可含自己），对每名目标分别「横置 / 重置」：未横置则横置，已横置则解除链环状态。1v1 玩家菜单提供 对方 / 自己 / 双方 / 重铸；2v2 玩家可依次选择 1~2 名角色（0 为重铸）。
- **无懈可击**：多目标时按目标逐个结算，【无懈可击】只抵消其中 1 名角色的效果，其余目标照常结算。
- **重铸**：弃置此牌并摸 1 张，**不视为使用**（不输出「使用了…」、不触发 `onCardUsed`、不能也无须被【无懈可击】响应）。
- **属性伤害传导**：处于连环状态的角色受到**非连环伤害**的属性伤害（火焰 / 雷电），伤害结算结束（含濒死求桃与【遗计】【奸雄】等受伤后技能）后触发连环：
  - 从**当前回合角色**开始，按行动顺序依次遍历全场角色，逐个实时检测是否处于连环状态；处于连环状态者依次受到与起点**同属性、同伤害值**的伤害，随后解除连环状态（自身、被传导者均重置）。
  - 即使起点角色被该伤害击杀，连环仍继续触发；被传导角色阵亡也不影响后续角色继续结算。
  - 传导伤害值是起点角色**实际受到的伤害值**（已计入起点【藤甲】+1 或【白银狮子】减为 1）；各被传导角色的【藤甲】【白银狮子】只修正自己该次所受伤害，**不改变**后续其他角色继续传导的数值。
  - 传导出去的伤害属于「连环伤害」，不再二次触发连环；普通（非属性）伤害不传导、也不解除连环状态。
- **AI**：1v1 有属性伤害来源且对手未横置时横置对手，否则重铸；2v2 优先横置 1~2 名未横置的敌人（主攻目标已横置但还有其他未横置敌人时仍会使用铁索，不误重铸、不连队友），敌方全部已横置时自动重铸过牌。

## 操作说明（出牌阶段）

- 手牌面板按「基本牌 → 锦囊牌 → 装备牌 → 响应牌」分组编号 1~N；
- **直接输入编号** 即可打出对应手牌；不可用牌会给出原因且不消耗；
- 快捷键：`z` 发动【丈八蛇矛】两牌当杀，`s` 发动武将转化（武圣/龙胆）当杀，`h` 规则速查，`0` 结束出牌；
- 主动技能键（仅对应武将可见）：`c` 孙权【制衡】、`k` 黄盖【苦肉】、`q` 甘宁【奇袭】；
- 准备阶段/摸牌阶段技能（张辽【突袭】、诸葛亮【观星】、甄姬【洛神】）在对应时机自动询问玩家是否发动，AI 自动决策；
- 【闪】【无懈可击】为响应牌，仅在响应时机询问，标注「响应牌（不可主动打出）」。

## 武将一览（28 名）

| 武将 | 体力 | 技能 |
| --- | --- | --- |
| 无名武将 | 4 | 无技能（占位/测试用，**不进标将池**） |
| 关羽 | 4 | 【武圣】红色牌（手牌或装备区）当【杀】（主动使用/响应打出/借刀；用掉武器本身时不计其攻击范围与武器效果；AI 在无手牌可转化时会考虑装备区红牌） |
| 张飞 | 4 | 【咆哮】出【杀】无次数限制 |
| 赵云 | 4 | 【龙胆】【杀】与【闪】互相转化 |
| 马超 | 4 | 【马术】距离 -1；【铁骑】出【杀】指定目标后判定，红色则目标不可闪避 |
| 黄忠 | 4 | 【烈弓】目标手牌数 ≥ 自己体力或 ≤ 自己攻击范围时可令其不可闪避 |
| 孙权 | 4 | 【制衡】出牌阶段限一次，弃置任意张牌（手牌或装备区的牌）并摸等量牌（AI 只换低价值牌、多余【杀】/【闪】、无配合的【酒】、受伤时的【白银狮子】，保留保命牌与酒杀组合）；主公技【救援】：其他吴势力角色对你使用【桃】时你额外回复 1 点体力 |
| 甘宁 | 4 | 【奇袭】黑色牌（手牌或装备区）当【过河拆桥】使用（AI 不拿保命牌/唯一有效【杀】/可酒杀的【酒】，2v2 优先帮队友拆判定区延时锦囊） |
| 黄盖 | 4 | 【苦肉】出牌阶段失去 1 点体力并摸 2 张牌（可多次，可致死进入濒死；AI 按体力/手牌/是否有【桃】自救判断是否发动） |
| 甄姬 | 3 | 【倾国】黑色手牌当【闪】（AI 优先用价值最低的黑牌）；【洛神】准备阶段进行判定（可被【鬼才】改判），黑色则获得并可继续，红色则进弃牌堆 |
| 郭嘉 | 3 | 【天妒】判定牌生效后获得之；【遗计】每受 1 点伤害摸 2 张牌并可交给队友/他人（2v2 AI：自己残血留保命牌，否则优先给残血队友；1v1 自留） |
| 曹操 | 4 | 【奸雄】受到伤害后获得造成伤害的牌（杀/决斗/南蛮/万箭/火攻等，从弃牌堆取回；阵亡不触发；AI 必发动）；主公技【护驾】：需要打出【闪】时可令魏势力其他角色替你打出 |
| 张辽 | 4 | 【突袭】摸牌阶段可改为不摸牌，获得至多两名其他角色的各一张手牌（AI 只突袭敌方：2v2 拿满 2 张；1v1 单挑时按局势判断——对手仅 1 张手牌、或对手 1 点体力且估算其有【闪】/【桃】概率较高且自己有进攻牌时发动，对手是仅 1 手牌的诸葛亮时怕送【空城】不发动） |
| 诸葛亮 | 3 | 【观星】准备阶段观看牌堆顶 X 张（X=存活角色数，至多 5）并把任意数量以任意顺序置于牌堆顶、其余置于牌堆底（AI 先化解自己的判定，再把烂牌喂给即将摸牌的敌人）；【空城】锁定技：没有手牌时不能成为【杀】或【决斗】的目标 |
| 吕布 | 4 | 【无双】锁定技：你使用的【杀】需两张【闪】才能抵消；与你进行【决斗】的角色每次需打出两张【杀】 |
| 夏侯惇 | 4 | 【刚烈】受到伤害后可判定：非红桃则伤害来源选择弃两张手牌或受 1 点伤害（AI 必发动；来源手牌不足 2 张只能受伤；AI 来源按手牌价值与体力权衡弃牌或掉血） |
| 陆逊 | 3 | 【谦逊】锁定技：不能成为【顺手牵羊】与【乐不思蜀】的目标（同时拦截合法目标列表与直接使用）；【连营】失去最后一张手牌时摸一张牌（AI 必发动，玩家每次询问） |
| 司马懿 | 3 | 【反馈】受到伤害后可获得伤害来源的一张手牌或装备（AI 按价值挑选，玩家自选）；【鬼才】任意角色的判定牌生效前可打出一张手牌代替（AI 只在结果对己方不利且代价可接受时改判，玩家每次判定均询问） |
| 许褚 | 4 | 【裸衣】摸牌阶段可少摸一张牌，若如此做本回合你的【杀】和【决斗】造成的伤害+1（AI 在射程内有可杀的敌人或手里有【决斗】时发动；玩家回合开始询问，出牌阶段手牌快捷键 h 可查看说明） |
| 大乔 | 3 | 【国色】出牌阶段可将一张方块牌（手牌或装备区）当【乐不思蜀】使用（手牌快捷键 g 发动，玩家自选方块牌与目标；AI 跳过【闪】【桃】【无懈可击】、优先低价值方块牌，对手有【鬼才】或【谦逊】时不用）；【流离】成为【杀】的目标时可弃置一张牌（手牌或装备区，AI 弃牌成本>70 分不发动）将此【杀】转移给攻击范围内的另一名角色（若弃置的是武器牌，按弃掉后的攻击范围计算；玩家先选弃牌再选目标，AI 只转移给敌方血最少者） |
| 袁术 | 4 | 【庸肆】锁定技：摸牌阶段多摸 X 张牌、弃牌阶段开始先弃 X 张牌（X=场上存活角色所属势力去重数，至少 1；现在引入主公机制后【伪帝】视为拥有当前主公的主公技——曹操主公复制【护驾】、孙权主公复制【救援】） |
| 刘备 | 4 | 【仁德】出牌阶段你可以将任意张手牌交给其他角色，若你于此阶段内给出的牌首次达到两张，你回复 1 点体力（每阶段限一次；AI 仅给同队队友，自己受伤时给 2 张回血、手牌溢出时给多余牌）；主公技【激将】：需要使用或打出【杀】时可令蜀势力其他角色替你打出（出牌阶段手牌快捷键 j 可发动） |
| 黄月英 | 3 | 【集智】你使用非延时类锦囊牌（含【无懈可击】）时可以摸一张牌（AI 必发动，玩家确认；重铸【铁索连环】不视为使用锦囊，不触发）；【奇才】锁定技：你使用锦囊牌无距离限制（【顺手牵羊】/【兵粮寸断】等） |
| 孙尚香 | 3 | 【结姻】出牌阶段限一次，弃置两张手牌并选择一名已受伤的男性角色，你与其各回复 1 点体力（手牌快捷键 j；AI 仅对同队男性，弃价值最低两张）；【枭姬】失去装备区里的牌时摸两张牌（覆盖替换、弃置、被拆顺、麒麟弓、寒冰剑、反馈等路径） |
| 吕蒙 | 4 | 【克己】若你未于出牌阶段内使用或打出过【杀】，你可以跳过弃牌阶段（AI 自动跳过，玩家询问） |
| 华佗 | 3 | 【急救】你的回合外，可以将一张红色牌（手牌或装备区）当【桃】使用（濒死自救/救人均可）；【青囊】出牌阶段限一次，弃置一张手牌令一名已受伤角色回复 1 点体力（手牌快捷键 q；AI 仅救自己或队友） |
| 貂蝉 | 3 | 【离间】出牌阶段限一次，弃置一张牌并选择两名男性角色，令其中一名视为对另一名使用【决斗】（手牌快捷键 l；不走无懈可击）；【闭月】结束阶段结束时摸一张牌（AI 必发动，玩家确认） |
| 周瑜 | 3 | 【英姿】摸牌阶段，你可以额外摸一张牌（AI 必发动，玩家确认）；【反间】出牌阶段限一次，令一名其他角色选择一种花色，然后其获得你的一张手牌并展示，若花色不吻合则你对其造成 1 点伤害（手牌快捷键 f；AI 仅在拥有至少两种花色时发动并给出异色低价值牌） |

## 第五批武将规则（刘备 / 黄月英 / 孙尚香 / 吕蒙 / 华佗 / 貂蝉，补齐标准版 26 将）

- **刘备【仁德】**：出牌阶段，你可以将任意张手牌交给其他角色；若你于此阶段内给出的牌首次达到 2 张，你回复 1 点体力（每阶段限一次，可多次给牌、累计到 2 张才触发）。实现 `Game::useRendeSkill`、`Player::rendenGiven/rendenHealed`（回合开始重置）；AI 仅给同队队友（1v1 无队友则不发动）：自己已受伤且给出 2 张能回血时给价值最低的 2 张，或手牌数超过手牌上限时将多余牌交给队友；玩家输入 `r` 后选目标、逐张选牌，输入 -1 结束。
- **刘备【激将】**（主公技）：主公需要使用或打出【杀】时，可以令蜀势力其他角色选择是否替你打出一张【杀】。召唤出的【杀】计入主公本回合是否使用过【杀】。实现 `hasJijiangActive / askJijiang / useJijiang / askFactionCard`；玩家出牌阶段按 `j` 发动（选目标），响应阶段（如【决斗】/【南蛮】）需要【杀】时也会询问；AI 在主公无杀可出、有同队蜀势力且有手牌队友时发动。**对手 AI**：敌方主公为刘备/袁术（主）且有同势力队友时，估算其【杀】供给，攻击时保留额外【闪】。
- **黄月英【集智】**：你使用一张非延时类锦囊牌时，可以摸一张牌（在锦囊结算前触发；`noteCardUsed` 统一触发，所有使用锦囊路径都走它；重铸【铁索连环】不视为使用，`useTiesuoRecast` 不调用，故不触发；【闪电】/【乐不思蜀】/【兵粮寸断】为延时类，不触发）。AI 必发动，玩家每次确认。**对手 AI**：目标黄月英被单体锦囊指向时（顺手/过拆/决斗/火攻/无中/南蛮/万箭/桃园），若其未处于必死局面用【无懈可击】拦下，避免送摸牌。
- **黄月英【奇才】**（锁定技）：你使用锦囊牌无距离限制（【顺手牵羊】与【兵粮寸断】的目标距离检查对黄月英直接放行；【谦逊】等技能限制仍生效）。
- **孙尚香【结姻】**：出牌阶段限一次，弃置两张手牌并选择一名已受伤的男性角色，你与其各回复 1 点体力（自己必须已受伤时才可发动，目标不能是未受伤角色；自己回复不超过体力上限）。实现 `useJieyinSkill / Player::jieyinUsed`。AI 仅对同队男性发动，弃价值最低的两张，代价 >150 且自己非残血时不发动；玩家快捷键 `j`，先选目标再依次选两张手牌。
- **孙尚香【枭姬】**：每当你失去装备区里的一张牌时，你可以摸两张牌。实现 `Game::notifyLoseEquipment` 挂接全部离场路径：替换旧装备（`equipCard`）、弃置（`discardOwnCardAt`）、被顺/拆/麒麟弓/寒冰剑（`takeCardByIndex`）、司马懿【反馈】拿走装备（`simayiTakeCardFrom`）。AI 必发动，玩家确认。**对手 AI**：`disruptScoreForAI` 对孙尚香的拆牌/顺牌评分 -35，不优先拆其装备。
- **吕蒙【克己】**：若你未于出牌阶段内使用或打出过【杀】，你可以跳过弃牌阶段。实现 `Player::usedShaThisTurn`（回合开始重置，出【杀】、打出【杀】响应、激将出的【杀】均置位；【决斗】中打出的【杀】也算「打出」）；`discardPhase` 顶部判定，AI 自动跳过并打印决策，玩家确认。**对手 AI**：【过河拆桥】/【顺手牵羊】对吕蒙目标评分 +10（其手牌囤积多）。
- **华佗【青囊】**：出牌阶段限一次，弃置一张手牌，令一名已受伤角色回复 1 点体力（自己或他人，不含满血角色）。实现 `useQingnangSkill / Player::qingnangUsed`；AI 仅在自己或队友已受伤时发动，弃价值最低的手牌；玩家快捷键 `q`，先选目标再选手牌。
- **华佗【急救】**：你的回合外，你可以将一张红色手牌当【桃】使用（含濒死阶段自救与救他人；自己回合内不可用）。实现 `canUseJijiu`（`currentTurnPlayer != 自己`）、`pickJijiuRedCard` 与濒死结算两阶段接入；AI 必用，玩家在濒死菜单选 3 / 救援菜单选 2 并选择红色手牌。**对手 AI**：对华佗出【杀】时若其体力 ≤2 且红色手牌非空，目标评分 -20；面对孙权主公（有救援）且体力 ≤1 的目标评分 -10。
- **貂蝉【离间】**：出牌阶段限一次，弃置一张牌并选择两名男性角色，令其中一名视为对另一名使用【决斗】（无伤害来源牌、不经过【无懈可击】；【无双】需两张杀、【裸衣】+1 伤害等正常结算；目标不能为空城诸葛亮）。实现 `useLijianSkill` + `duelLoop`（决斗公共结算函数，【离间】与【决斗】共用）。AI 仅在 2v2 有两名敌方男性时发动，选其中手牌最少者为目标、另一名为决斗使用者，弃牌代价 >70 且非残血时跳过；玩家快捷键 `l`，先选弃牌，再选甲（决斗使用者）、乙（目标）。
- **貂蝉【闭月】**：结束阶段结束时，你可以摸一张牌。实现 `GeneralDiaoChan::onEndPhase`（在 `discardPhase` 之后调用）；AI 必发动，玩家确认。**对手 AI**：敌方男性且场上存在貂蝉时【杀】保留价值 +5（防【离间】被迫内耗）。

## 第六批武将规则（周瑜，补齐标准版武将）

- **周瑜（3 血 · 吴）**：标准版最后一名补齐的武将，快捷键 `f` 发动【反间】；AI 威胁评估 +2。
- **【英姿】**：摸牌阶段，你可以额外摸一张牌。实现 `GeneralZhouYu::onDrawPhase`（接管摸牌阶段摸 `drawCount()+1` 张；AI 必发动并打印决策，玩家通过 `skillConfirm` 确认；与【庸肆】等不叠加，因为技能优先接管摸牌阶段）。自检验证 AI 摸 3 张且摸牌账本 +3。
- **【反间】**：出牌阶段限一次，你可以令一名其他角色选择一种花色，然后该角色获得你的一张手牌并展示之，若此牌与所选花色不吻合，则你对其造成 1 点伤害。实现 `Game::useFanjianSkill` + `Player::fanjianUsed`（回合开始重置）：
  - 目标先选花色：AI 目标按公开信息估算周瑜手牌花色分布（`aiPickFanjianSuit`：观察者明牌记忆中确知在周瑜手里的花色张数 + 未知手牌按剩余未知牌池花色比例分配，不读取周瑜真实手牌；平局取花色下标最小者）；玩家目标通过四选一菜单选择。
  - 周瑜交出一张手牌：AI 优先从“花色不同于所选花色”的手牌中取 `aiKeepValue` 最低者（确保造成伤害），且仅当自己手牌至少含两种花色时才发动（否则对方选同花色即可避免伤害，白送手牌）；玩家从手牌中自选（必选，不提供取消）。
  - 牌离开周瑜手牌（`takeHandCardAt(idx, false)`，计入 `totalUsed`）→ 目标 `gainCard(c, false)`（计入 `gainedCount`），不进入弃牌堆；展示后所有其他角色经 `noteKnownCard` 记住该牌现在在目标手中。
  - 花色不吻合时周瑜对其造成 1 点技能伤害：清空 `hasDamageCard` 并通过 `DamageSourceGuard` 指定伤害来源（伤害无牌，避免【奸雄】误拿此前结算的牌）；可正常触发【反馈】【刚烈】等受伤/濒死结算。
  - 每回合限一次（再次输入 `f` 提示已发动）；无手牌或无其他存活角色时不可发动。
- **快照**：`SGS_SNAPSHOT` 版本升至 **2**（v1.2.8 起为 **3**，见更新日志），`pflags` 新增 `fanjianUsed`；旧版本快照会被 `loadSnapshot` 拒绝。

## 主公 / 身份 / 拼点（身份局已可玩）

- **身份枚举**：`Player::identity`（`ID_NONE / ID_LORD 主公 / ID_LOYALIST 忠臣 / ID_REBEL 反贼 / ID_RENEGADE 内奸`）与 `identityName()`；`Game::assignIdentities(playerCount, lordSeat)` 按人数（2/3/4/5/8 人）分配并洗牌；5/8 人身份局由 `ModeIdentity` 启用并分配身份，1v1/2v2 保持 `ID_NONE`，不分配身份、`identityWinner()` 返回 0，原有胜负判定不变。
- **主公**：`Game::setLord(p)`：体力上限 +1 并回复 1 点（`setGeneral` 内按 `isLord` 计入上限，避免换将丢失）、`identity=ID_LORD`（重复设置会先清理旧主公）；`Game::lordPlayer` 记录当前主公。
- **主公技**：`hasJijiangActive / hasHujiaActive / hasJiuyuanActive`（本人拥有，或袁术【伪帝】且当前主公为对应武将时视为拥有）；【激将】见刘备条，【护驾】在【闪】响应失败后询问魏势力（faction 1）其他存活角色，【救援】在吴势力（faction 3）其他角色对主公孙权的濒死救援中额外 +1 体力（`rescueHealAmount`）。`Game::askFactionCard` 按座次询问同势力角色：AI 仅对友方（身份局按公开信念判断）才响应，玩家可选择打出的实体牌。
- **身份胜负**：`identityWinner()` 按官方口径：全员阵亡 → 平局；主公存活且无反贼/内奸存活 → 主忠胜；主公阵亡且仅剩内奸 1 名存活 → 内奸胜；主公阵亡其余情况 → 反贼胜。
- **拼点**：`Game::pindian(initiator, target)` 双方各以一张手牌拼点（点数大者赢，点数相同发起者输，拼点牌均进弃牌堆，不能拒绝，无手牌不能成为目标）；AI 用 `aiPickPindianCard`（第一轮保留 `aiKeepValue>=75` 的保命牌取点数最大，之后全体取最大），玩家自选（不能取消）。标准版 26 将暂无武将直接使用拼点，接口为后续军争/太史慈等铺路。
- **可玩身份局（5 人 / 8 人）**：`ModeIdentity` 提供军争 160 张牌堆（含坐骑）、每人开局 4 张、身份隐藏（只公开主公，结算面板揭示）、按身份阵营的多人结算（AOE/桃园/五谷/铁索/借刀/濒死求援/AI 目标评分）以及主公阵亡后立即结束当前出牌阶段/回合。当前 AI 使用公开信息视角决策（只看主公公开身份与公开行为形成的 `lordStance` 站边信念，不读取其他角色真实身份；`Game::omniscientAI=true` 可切回全知视角用于对比/调试），身份局 AI 日志已脱敏，玩家界面仍只公开主公。
- **1v1 / 2v2 适配**：身份与主公机制在 1v1/2v2 下默认关闭（`assignIdentities` 不被调用，`lordPlayer==NULL`），不影响既有模式与测试。

## 工程约定

- **实体牌身份**：每张物理牌由 `Game::initDeck` 分配唯一 `Card::uid`；判断“是否同一张牌”统一用 `samePhysicalCard()`（禁止再按牌型+花色+点数比较，牌堆里存在两张完全相同的【杀】）；大乔【国色】等虚拟牌用 `physType` 记录实体牌型、离场时 `physicalCard()` 还原；
- **可执行不变量（fail fast）**：`Game::validateInvariants()` 校验座位/队伍/主公唯一、物理牌总数与各牌型数量守恒、`uid` 唯一、体力范围、明牌记忆 `knownOppHand/knownOppOwner` 与真实手牌一致；`Game::run()` 在发牌后与每个回合结束后自动断言，失败立即输出原因并中止，避免带着损坏状态继续结算；
- **边界检查单一入口**：移除手牌统一走 `Player::takeHandCardAt`（越界报错拒绝）、玩家选牌统一走 `Game::playerPickHandCard`（过滤越界/重复候选）、装备/弃牌/取牌入口 `equipCard`/`discardOwnCardAt`/`takeCardByIndex` 均先校验参数；【火攻】结算中若目标因打出【无懈可击】而空手，直接失效而不是越界访问；
- 装备槽为 `std::optional<Card>`，`hasWeapon()/weaponType()/hasArmor()/armorType()` 访问；
- 入牌统一走 `Player::gainCard(card, fromDraw)`；出牌统一走 `Game::consumeHandCard(...)`；
- 随机统一走 `Game::rng`（xoshiro256** 固定算法，随 `Game` 持有、可快照/可复现）；`Game` 遵守 Rule of Five（拷贝/移动禁用），玩家对象 `unique_ptr` 持有；
- 规则内核不直接依赖 `std::cin`，未来图形/网络前端可实现 `ConsoleInput` 注入；
- 多人扩展入口：`Game::addSeat()` 登记座位（自动按 `(seat-1)%2` 分配队伍），`ModeRegistry::registerMode()` 登记新模式；
- 装备区在「手牌之后」按 **武器 → 防具 → 进攻马 → 防御马** 顺序编号（`Game::equipZoneIndex(p, zone)`）。
- 铁索连环：`Player::chained` 为横置标记、`Game::chainLock` 防止连环伤害二次传导、`Game::currentTurnPlayer` 决定传导起点；重铸统一走 `Game::useTiesuoRecast` 语义（不宣告使用）。

## 新增武将规则（张辽 / 诸葛亮 / 吕布，对齐官方标准版）

- **张辽【突袭】**（标准版）：摸牌阶段开始时，你可以改为获得至多两名有手牌的其他角色的各一张手牌（改为不摸牌）。目标手牌随机一张，直接易手不进弃牌堆；被偷牌的角色手牌数 -1、张辽手牌 +1。摸牌阶段被跳过（【兵粮寸断】生效）时不能发动。 1v1 单挑中改为不摸牌只能拿对手 1 张，属于「摸 2 换 1 偷 1」，AI 会在对手仅 1 张手牌（直接剥光，但对手是诸葛亮时除外，避免送【空城】）、或对手 1 点体力且自己手里有可用进攻牌并估算其有【闪】/【桃】概率较高时发动；无限火力（摸 3 张）下只在「对手 1 体力 + 1 手牌 + 自己有进攻牌」确保斩杀时才发动。玩家在 1v1 中确认发动后会自动选中唯一的对手，无需再输一次编号。
- **诸葛亮【观星】**：准备阶段（判定阶段之前）可以观看牌堆顶的 X 张牌（X = 存活角色数，至多 5），然后将其中任意数量的牌以任意顺序置于牌堆顶，其余置于牌堆底；牌堆总量守恒。
- **诸葛亮【空城】**（锁定技）：若你没有手牌，你不能成为【杀】或【决斗】的目标。实现上同时拦截：合法目标列表、【杀】结算（含技能转化杀 / 丈八蛇矛 / 青龙偃月刀追击 / 借刀杀人逼杀）与【决斗】结算。
- **吕布【无双】**（锁定技）：你使用的【杀】需两张【闪】才能抵消（目标依次打出两张；只打出 1 张仍受伤，且这张【闪】照样进入弃牌堆；【八卦阵】可判定两次）；与你进行【决斗】的角色每次需打出两张【杀】。
- **AI 适配**：吕布出【杀】时按「对手至少两张【闪】」估算闪避率、决斗时把对手/自己的响应需求折算成张数；敌方有吕布时提高【闪】/【杀】的保留价值并避免主动决斗；敌方有空城诸葛亮时不出【杀】/【决斗】；敌方有张辽时优先把装备穿上、非装备手牌保留意愿下降；敌方有诸葛亮时不对其挂【闪电】、延时锦囊评分下调；AI 诸葛亮会先化解自己的判定再控顶牌，并在出牌阶段尽量打光手牌进入【空城】。

## 新增武将规则（夏侯惇 / 陆逊 / 司马懿，对齐官方标准版）

- **夏侯惇【刚烈】**：每受到 1 次伤害（一次伤害事件只触发一次，不论点数；阵亡后不触发；闪电等无来源伤害不触发）可判定：结果不为红桃时，伤害来源选择弃置两张手牌或受到 1 点伤害；来源手牌不足 2 张只能受伤。弃牌为手牌区，不含装备。AI 必发动；AI 作为伤害来源时按「两张最低价值手牌之和 vs 掉血代价（1~2 血几乎必弃牌、3 血阈值 110、4 血及以上阈值 70）」决策。敌方 AI 出【杀】/酒杀/【决斗】/南蛮/万箭前会评估刚烈风险（出杀后手牌不足两张会放弃非斩杀【杀】，低血时不主动决斗）。
- **陆逊【谦逊】**（锁定技）：不能成为【顺手牵羊】或【乐不思蜀】的目标；合法目标列表直接过滤，直接调用也会被拦截且不消耗牌。【连营】：每当你失去最后一张手牌时，可摸一张牌（覆盖使用、打出、弃置、被顺拆、被突袭、刚烈弃牌、装备离开手牌等路径；阵亡清牌不触发）；AI 必发动，玩家每次确认。
- **司马懿【反馈】**：受到伤害后可获得伤害来源的一张手牌（随机）或其装备区的一张装备（不含判定区）；AI 按手牌期望价值与装备破坏价值挑选最高者，玩家逐项自选。无来源伤害不触发。
- **司马懿【鬼才】**：任意角色的判定牌生效前，可打出一张手牌代替之（覆盖八卦阵 / 铁骑 / 刚烈 / 乐不思蜀 / 兵粮寸断 / 闪电 / 通用判定）；被替换的原判定牌进入弃牌堆，新判定牌结算后按规则进入弃牌堆（郭嘉【天妒】作用于最终判定牌）。AI 判定当前结果对己方是否有利，不利时选择一张能扭转结果且保留价值不超过阈值（闪电 90，其它 70）的最低价值手牌；玩家每次判定都会询问，是否改判、用哪张牌均由玩家决定。
- **AI 应对**：敌方有司马懿且有手牌时，不向其贴【乐不思蜀】/【兵粮寸断】、不挂【闪电】、对其【八卦阵】按 95% 闪避估算；敌方有 1 手牌陆逊时 AI 不用【过河拆桥】拆其最后一张手牌（会立刻【连营】补回），【顺手牵羊】照常；对夏侯惇的目标评分按刚烈风险扣分（2v2 优先打其他人）。

## 新增武将规则（许褚 / 大乔 / 袁术，对齐官方标准版）

- **许褚【裸衣】**：摸牌阶段，你可以少摸一张牌，若如此做，本回合你的【杀】和【决斗】造成的伤害+1。实现：`Player::luoyiActive` 在每回合开始时重置；发动后摸牌阶段只摸（正常摸牌数 - 1）张（1v1/2v2 摸 1 张、无限火力摸 2 张）；本回合【杀】（含酒杀叠加）、【决斗】每次造成伤害 +1。AI：射程内有可【杀】的敌人或手里有【决斗】且对方非空城时发动，否则正常摸牌；**对手 AI**：敌方许褚已【裸衣】时提高【闪】/【杀】保留价值，自己 2 血及以下不主动对其【决斗】，对其出【杀】的目标评分扣分。
- **大乔【国色】**：出牌阶段，你可以将一张方块牌（手牌或装备区，按官方 FAQ）当【乐不思蜀】使用。实现：`Game::useGuoseSkill` / `useGuoseAsLebu`（通过 `takeOwnCardAt` 统一取牌并还原实体牌型）；对方有【谦逊】或已有【乐不思蜀】时拦截；受【无懈可击】结算。玩家：出牌阶段输入 `g`，选择方块牌（手牌或装备区）与目标；AI：跳过【闪】【桃】【无懈可击】，优先方块手牌，没有合适手牌时回退方块装备；对方有【鬼才】（司马懿有手牌）或【谦逊】（陆逊）时直接跳过。
- **大乔【流离】**：当你成为【杀】的目标时，你可以弃置一张牌（手牌或装备区），将此【杀】转移给你攻击范围内的另一名角色（不能是【杀】的使用者或你自己），该角色成为此【杀】的新目标。**若弃置的是武器牌，可转移目标按弃置武器后的攻击范围计算**（官方 FAQ：默认范围 1）。实现：`Game::shaStrike` 开头循环（最多 4 次防止连锁）；流离在【铁骑】【烈弓】【无双】【雌雄双股剑】之前结算（简化：原目标的这些技能不再触发，新目标按其自身技能正常结算）。玩家：每次询问是否发动（`confirm`），先选要弃置的牌（仅列出弃置后仍有可转移目标的牌），再按弃牌后的实际距离选目标（唯一候选自动选中）；AI：遍历（弃牌 r，敌方目标 dest）组合，只考虑弃置后仍在攻击范围内的敌人，取弃牌代价最低、目标体力最低者（手牌按 `aiKeepValue`，装备估值 武器 50 / 防具 65 / 进攻马 35 / 防御马 40），代价 > 70 不发动。**对手 AI**：敌方大乔有牌且其攻击范围内有其他角色时，【杀】对大乔的目标评分 -25。
- **袁术【庸肆】**（锁定技）：摸牌阶段多摸 X 张牌，弃牌阶段开始时先弃置 X 张牌（X 为场上存活角色所属势力去重数，至少 1）；势力由 `General::faction()` 提供（群 0 / 魏 1 / 蜀 2 / 吴 3）。【伪帝】锁定技：视为拥有当前主公的主公技（`hasJijiangActive/hasHujiaActive/hasJiuyuanActive`；主公为刘备/曹操/孙权时分别复制【激将】/【护驾】/【救援】）。AI 出牌阶段按「手牌上限 + X」预留庸肆弃牌量；玩家弃牌阶段由 `Game::discardPhase` 提示并逐张选择（输入结束自动弃置非关键牌）。
- **AI 应对**：敌方有裸衣许褚（`aiEnemyLuoyiActive`）时【闪】+15、【杀】+8，低血不决斗；敌方有大乔（`aiEnemyHasLiuli`）时【杀】目标评分 -25；大乔 AI 不向司马懿（有手牌）【国色】、不对陆逊【国色】；袁术 AI 不把牌全打空。

## 本次修复（第五批补齐标准版 26 将 + 主公/身份/拼点）

- **`setGeneral` 丢失主公体力上限**：改为按 `isLord` 计算 `maxHp = g->maxHp() + (isLord ? 1 : 0)`；
- **【集智】摸牌打乱手牌下标**：`noteCardUsed` 统一移到移除手牌之后（`consumeHandCard/useSha/useTao/useJiu`），避免黄月英摸牌后原下标错位误删其他牌；重铸【铁索连环】不触发；
- **【决斗】重复实现**：抽取 `Game::duelLoop`，普通【决斗】与貂蝉【离间】共用，统一【无双】两张杀、【裸衣】+1 伤害与响应日志；
- **【枭姬】装备离场遗漏**：新增 `notifyLoseEquipment` 覆盖替换/弃置/被拆顺/麒麟弓/寒冰剑/反馈 6 类路径；
- **【急救】回合外判断**：`canUseJijiu` 明确 `currentTurnPlayer != 自己`，并接进濒死自救与救援两个阶段；
- **袁术【伪帝】**：由空标识改为当主公为曹操/孙权时复制【护驾】/【救援】；
- **救援 +1**：`rescueHealAmount` 仅「孙权为主公 + 吴势力其他角色」成立；
- 测试：新增 `test_round26`（77 项，ASan/UBSan）全过；既有 test_round20~25 / test_general19 / test_ai18 / test_fix17 / test_extra14 / test_all / test_2v2 全回归通过，1v1 压测 150 局 bad=0、2v2 压测 30 局 bad=0。

## 本次修复（第四批武将版本）

- 新增 `General::faction()`（既有武将已标注势力），修正袁术【庸肆】势力数统计；
- 补齐许褚 AI 裸衣判断与对手「裸衣中」评估、大乔国色/流离的双向 AI 逻辑；
- 修复三名武将注册后的标将池数量（17 → 20）与测试断言；
- 验证三张锦囊闪退、双闪电、手牌编号等历史问题无回归（见报告第二十一章）。

## 本次修复（武将池版本）

- **濒死与受伤后技能的结算顺序**：`takeDamage()` 先结算濒死（`resolveDyingState`），存活后才触发【遗计】/【奸雄】；郭嘉不再能靠遗计先摸【桃】自救，曹操也不会在阵亡后拿到伤害牌。
- **八卦阵 AI**：AI 装备【八卦阵】时先免费判定（此前有手牌时永不发动），判定失败后自动打出手牌响应，不再误入玩家交互菜单。
- **拆牌目标判断**：敌方只剩判定区牌时不再对其使用拆牌（避免帮对手解延时锦囊）；2v2 队友判定区有【乐不思蜀】/【兵粮寸断】/【闪电】时，优先用【过河拆桥】/【奇袭】帮队友拆除且不误拆队友手牌。
- **AI 威胁评估与无懈可击**：孙权 +6 / 甘宁 +4 / 黄盖 +6 / 甄姬 -4 / 郭嘉 -5 / 曹操 -4；郭嘉（2 血以上、有【遗计】）与曹操（2 血以上、有【奸雄】）面对可「卖血」的群体锦囊时不浪费【无懈可击】。


## 官方规则核对记录（2026-12 本轮）

依据：游卡三国杀官方 FAQ / 武将页（sanguosha.com、club.sanguosha.com、sanguosha.com.tw）及军争卡牌 FAQ（火攻、白银狮子、无懈可击、闪电、制衡、急救、奇袭、国色、洛神、集智等）。

已按官方 FAQ 修正：
- 【火攻】可以对自己使用（但不能是最后一张手牌【火攻】；使用后无手牌展示则失效）；AI 不主动自伤。
- 【集智】使用【无懈可击】同样是非延时锦囊，触发摸牌（AI 与玩家出无懈路径均已接入 `noteCardUsed`）。
- 【洛神】改为真正“判定”流程：走 `flipJudgeCardFor(..., JUDGE_LUOSHEN)`，司马懿【鬼才】可改判，黑色判定牌从弃牌堆取回获得、红色留弃牌堆。
- 【制衡】可弃置装备区的牌（玩家菜单支持手牌/装备；AI 会在受伤时弃置【白银狮子】回血过牌），并复用 `takeOwnCardAt` 正确触发白银狮子/枭姬。
- 【急救】可用装备区里的红色牌当【桃】（AI 与玩家濒死自救/救援菜单均支持）。
- 【奇袭】可用装备区里的黑色牌当【过河拆桥】；【国色】可用装备区里的方块牌当【乐不思蜀】（离场仍还原实体牌）。
- 新增 `Game::takeOwnCardAt(p, r, consumed)` 统一“取走自己的手牌或装备区牌”的入口；并通过 `ownCardCount/ownCardAt/attackRangeIfUseOwnCard/playerPickOwnCard` 把“自己的牌”统一编号为 r（手牌 → 装备区）。
- 【武圣】补齐装备区红色牌当【杀】：主动使用（`useConvertSha`/`useShaWithCard`）、响应打出（`Player::respondOnce`，南蛮/决斗等）、【借刀杀人】（`hasShaForJiedao`/`useShaByJiedao`）全路径；若当掉的是武器本身，攻击范围按无武器 1 计算且该武器不再提供效果（如【朱雀羽扇】不能把自己转火杀）。
- 【流离】修正：弃置武器牌时按“弃置后”的攻击范围计算可转移目标；玩家与 AI 均按“先弃牌、后按新范围选目标”的合法顺序处理。
- 修复虚拟牌牌名不同步：`useGuoseAsLebu` 生成的虚拟【乐不思蜀】及 `physicalCard()` 还原实体牌时同步更新 `Card::name`（此前判定区显示原牌名、还原后仍显示【乐不思蜀】）。
- **v1.2.9 官方 FAQ 收口**：【方天画戟】多目标【杀】传入已指定目标集合 `shaTargets`，【流离】排除同一张【杀】已指定目标并重算弃置武器或进攻马（`-1` 马）后的攻击范围；【青龙偃月刀】追击支持【武圣】/【龙胆】转化并过滤【仁王盾】/【藤甲】且不继承【酒】；【寒冰剑】按官方 FAQ 仅弃置手牌/装备区（不含判定区）且防止伤害不触发受伤技能；【贯石斧】AI 弃双装备按实时槽位弃置防止【枭姬】摸牌下标偏移；AI 周瑜对玩家目标发动【反间】弹出花色选择菜单；身份局主公在南蛮/万箭/方天/铁索传导/判定闪电传导阵亡时立即中止后续结算，且全员阵亡平局 `ModeIdentity::isGameOver` 返回 `true`。

仍需后续跟进的边缘口径（未在本轮改动）：
- 火攻自己/连环自伤时【刚烈】【反馈】的伤害来源为自身的边界已加守卫（`src == victim` 不发动）并有回归测试；更复杂的多人连环自伤链仍建议后续补场景；
- 制衡/奇袭/国色/武圣已接入装备区评估与兜底；更细的装备评分（如依据对手防具/距离动态估值）可继续调参；
- 脚本策略失败的自动缩小（delta-debug）已接入；AI 策略失败目前仅保存 seed + transcript（输入即种子本身，无需缩动作），后续可扩展为缩小“场景构造参数”。
