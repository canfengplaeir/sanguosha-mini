# 参与贡献 · 代码提交规范

感谢你愿意为 **三国杀 · 极简版** 提交代码！本项目以「规则内核可验证、随机性可复现、改动可回归」为核心原则。提交 Issue / PR 前请先阅读本指南。

## 1. 快速开始

环境要求：支持 **C++17** 的编译器（GCC / Clang / MinGW-w64 / MSVC）、CMake ≥ 3.16（可选）、Python 3（仅辅助脚本使用）。规则内核不依赖任何第三方库，请勿在 `src/` 中引入外部依赖。

```bash
# 方式一：Makefile（MinGW-w64 / Linux）
make                 # 生成 sgs(.exe)
make test            # smoke_test + sgs_selftest --verify + 小规模 ai/script fuzz（提交前必跑）

# 方式二：CMake（CI 同款）
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure

# Linux / macOS 建议再跑一次严格档（ASan + UBSan）
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=RelWithDebInfo -DSGS_SANITIZE=ON
cmake --build build-asan --parallel && ctest --test-dir build-asan --output-on-failure

# 更大规模自检与量化基准
./sgs_selftest --fuzz --games 500 --mode all --policy ai --seed 1
./sgs_selftest --fuzz --games 500 --mode all --policy script --seed 1
./sgs_selftest --bench --games 200 --mode all --seed 20261300
./sgs_selftest --bench-ab --games 100 --mode duel --seed 20261400   # 镜像难度 A/B 评测
```

## 2. 目录与职责

| 目录 / 文件 | 说明 |
| --- | --- |
| `src/game_*.cpp`、`src/card.h`、`src/player.*`、`src/general*.cpp`/`general.h`、`src/mode.*` | 规则内核（纯规则，不直接读取 stdin）；其中 `src/game_sha.cpp` 专注【杀】结算与武器/防具链路，`src/game_cards.cpp` 专注基础牌与锦囊，`src/card.h` 内含声明式 `CardMeta` 元数据表，`src/general_{shu,wu,wei,qun}.cpp` 按势力实现 27 名具名武将（`general.h` 的 `SkillFlag` 位标志接口/工厂声明，`general.cpp` 注册表/无名武将/池） |
| `src/ai.h`、`src/ai.cpp`、`src/ai_play.cpp`、`src/ai_view.h`、`src/controller.h/.cpp` | AI 策略层：牌池/概率估计、精确贝叶斯 3 维身份信念（`RoleBelief` 版本号缓存）、装备/无懈/酒杀/明牌/弃牌协同估值、候选动作 EV 评分器主循环 + 休闲简化循环、编译期防透视只读视图 `PublicGameView` 与 `PlayerController` 3 档难度策略层 |
| `src/snapshot.cpp`、`src/rng.h` | 可复现性基础：快照/恢复、确定性 RNG |
| `src/console.*`、`src/main.cpp` | 控制台交互层（`ConsoleInput`、`ScopedCoutCapture`、`EventSink`、`ScopedSilentOutput` 零开销静默输出） |
| `src/simulation.*` | AI 静默模拟 |
| `tests/smoke_test.cpp` | 冒烟回归（不变量、牌堆守恒、核心规则） |
| `tests/selftest.cpp`、`tests/selftest_common.h`、`tests/selftest_rules*.cpp`、`tests/selftest_identity.cpp`、`tests/selftest_ai.cpp`、`tests/selftest_audit.cpp`、`tests/selftest_arch.cpp` | 自检程序 `sgs_selftest`（核心/CLI + 规则/身份局/AI 策略/官方 FAQ 深度审计/架构专项子套件 + 公共夹具头，verify / fuzz / bench / bench-ab / replay） |
| `.github/workflows/ci.yml` | 多平台 CI（Node 24 Actions + `version_check` 版本门禁） |
| `README.md`、`build-guide.txt`、`LICENSE` | 使用说明、更新日志、构建说明与 MIT 开源许可 |
| `HANDOFF.md` | AI/新人交接文档（现状、架构入口、已知问题与下一步路线） |
| `VERSION`、`scripts/release_notes.py`、`scripts/check_version.py` | 当前版本号、Release 说明提取脚本（CI 发布任务使用）与版本/更新日志一致性门禁脚本（CI `version_check` 使用） |

新增文件请放到对应职责目录，不要继续把新逻辑堆进单个大文件。规则层改动优先走既有统一入口：

- 移出手牌：`Player::takeHandCardAt`
- 取走自己的手牌/装备区牌：`Game::takeOwnCardAt`（r 编号：手牌 → 装备区）
- 查看自己的牌：`Game::ownCardAt` / `Game::ownCardCount`
- 实体牌身份比较：`samePhysicalCard`（不要按“牌型+花色+点数”比较，牌堆中有同名同花色的牌）
- 虚拟牌（如【国色】）离场还原：`physicalCard` / `physType`，并保持 `Card::name` 同步
- 玩家选牌：`Game::playerPickHandCard` / `Game::playerPickOwnCard`
- 伤害来源与伤害牌上下文：`DamageContextGuard`（有牌/无牌两重载，构造设置、析构恢复）；技能/环境伤害优先走 `Game::dealSkillDamage(source, target, dmg, elem)`（无伤害牌上下文，不触发【奸雄】，`source` 可为 NULL），不要再手工改写 `hasDamageCard` / `currentDamageCard`
- 快照持久化字段（`SGS_SNAPSHOT 5`）：`g` 行与 `pflags` 行为自描述 `key=value`（`snapshot.cpp` 的 `KvOut`/`KvIn` 集中读写与严格校验；`pflags` 含 `aiDifficulty`）；新增字段时在 save/load 各加一行命名读写、范围校验并提升版本号，不要回到手写下标数组
- AI 公开信息估算：新逻辑经 `PublicGameView`（`src/ai_view.h`）读取 `selfHand/knownOppHand/allPlayers/discardPile/cardNumOf/roleBeliefs` 等公开接口，禁止直接遍历存活他人的 `handCards` 或读取隐藏 `identity`；三档难度通过 `Player::aiDifficulty` 与 `PlayerController` 分派
- 技能位标志与卡牌元数据：武将技能在 `General::skillFlags()` 覆写一行返回 `SKILL_*` 位组合（`enum SkillFlag`）；新卡牌在 `CARD_META[]` 按枚举顺序补一行（`static_assert` 强制条目数一致）

## 3. 提交信息规范（Conventional Commits）

提交信息与 PR 标题统一遵循：

```text
<type>(<scope>): <subject>
                                ← 空一行
<body：说明「为什么改 / 怎么改 / 影响面」>
                                ← 空一行
<footer：BREAKING CHANGE / Refs / Closes 等>
```

### 3.1 type（必选，小写）

| type | 含义 |
| --- | --- |
| `feat` | 新增可感知的功能（新武将、新卡牌规则、新自检能力、AI 能力） |
| `fix` | 修复 Bug、规则偏差、越界/未定义行为 |
| `docs` | 仅文档变更（README、build-guide、CONTRIBUTING 等） |
| `refactor` | 重构，不改变外部行为（文件拆分、入口收口等） |
| `perf` | 性能优化 |
| `test` | 只增删改测试/自检场景，不改规则实现 |
| `build` | 构建系统、Makefile、CMake、依赖配置 |
| `ci` | GitHub Actions / CI 配置 |
| `chore` | 杂项（.gitignore、脚本、目录整理等） |
| `revert` | 回滚之前的提交 |

### 3.2 scope（推荐，小写）

常用范围：`core`（规则内核）、`cards`（卡牌结算）、`skills`（武将技能）、`general`（武将池/选将）、`ai`、`snapshot`、`rng`、`selftest`、`ui`（控制台交互）、`rules`（官方规则口径）、`build`、`ci`、`docs`。

### 3.3 subject（必选）

- 使用中文或英文均可，**动词开头、简洁准确**，不超过约 50 个字符；
- 不以句号结尾；
- 说明“做了什么”，不要写“update files”“fix bug”这类无信息文本。

### 3.4 body / footer（推荐）

- body 说明：**问题现象/原因 → 方案 → 影响范围**；规则类改动请附官方 FAQ / 规则依据；
- 不兼容变更在 footer 写 `BREAKING CHANGE: <说明>`（如快照格式升级、行为口径变化）；
- 关联 Issue 使用 `Closes #123` / `Refs #123`。

### 3.5 示例

```text
feat(selftest): 增加回合边界快照恢复等价变形测试

在 Game 主循环抽出可恢复的 runLoop()，并通过 turnBoundaryHook 在完整回合
边界中断对局；自检在中断点保存快照，恢复到全新 Game 后继续 runLoop，
断言「中断前缀 + 续跑输出」与不中断整局逐字节一致。

Closes #42
```

```text
fix(cards): 流离弃置武器时按弃置后的攻击范围计算目标

官方 FAQ：大乔发动【流离】若弃置武器牌，可转移目标须在弃置武器后的
攻击范围内。原实现先按原武器范围选目标再弃武器，可能把【杀】转移给
范围外角色。现改为按弃牌 r 计算弃牌后的合法目标，玩家先选弃牌再选目标。

Refs #57
```

```text
refactor(game): 拆分 game.cpp 为按职责划分的六个模块

纯结构拆分，不改变任何结算行为；拆分后固定种子三模式模拟输出逐字节一致。
```

### 3.6 提交粒度

- 一个提交只做**一件逻辑上的事**：重构与行为修复不要混在同一个提交里；
- 每个提交都应能独立编译通过；
- 新增/修改规则时，同一个提交内补齐对应测试或自检场景；
- 大功能可以拆成多个提交（如：`refactor` 铺垫入口 → `feat` 接入规则 → `test` 补场景）。

## 4. 版本号与更新日志（每次更新必做）

每次包含功能、修复、规则口径、构建或文档实质改动的更新（含合并到 `main` 的 PR），必须同时完成：

1. **递增版本号**：修改仓库根目录 `VERSION`（语义化版本 `MAJOR.MINOR.PATCH`）：
   - 新增可感知功能 / 模式 / 武将 / 自检能力 → 升 `MINOR`（如 `1.2.3` → `1.3.0`）；
   - Bug / 规则口径 / 内部重构 / 构建与文档修正 → 升 `PATCH`（如 `1.2.3` → `1.2.4`）；
   - 不兼容变更 → 升 `MAJOR`，并在提交 footer 写 `BREAKING CHANGE: <说明>`。
2. **在 README 写更新日志**：在 `README.md` 的「更新日志」章节顶部新增 `### vX.Y.Z（YYYY-MM-DD）` 条目，按「新增 / 修复 / 改进 / 测试」写清变更；修复类注明问题原因与官方规则依据。
3. **同批提交**：`VERSION` 与 `README.md` 更新日志必须和该次更新的代码/测试在同一个 PR（或同一组提交）中，不得事后补记。
4. **自动发布**：推送到 `main`（或推送 `v*` 标签）且 CI 的 Linux（GCC/Clang + ASan/UBSan）、macOS、Windows MinGW 构建与全部测试通过后，`.github/workflows/ci.yml` 的 `release` 任务会自动：
   - 读取 `VERSION` 得到标签 `vX.Y.Z`（推送 `v*` 标签时使用该标签）；
   - 用 `scripts/release_notes.py` 从 README 更新日志提取对应版本说明作为 Release 正文；
   - 打包并上传三平台构建产物到 GitHub Release（Windows x64 zip、Linux x86_64 tar.gz、macOS tar.gz）；
   - 若同名 Release 已存在，则覆盖更新产物与说明（`gh release upload --clobber`）。
5. **本地自检**：`python3 scripts/release_notes.py 1.4.0` 应能输出对应版本说明，`python3 scripts/check_version.py`（可加 `--check-self` 自测）应通过（不写 `VERSION` 时重复推送 `main` 只会刷新同一版本产物，不会自动升版）。

## 5. 分支与 PR 流程

1. Fork 仓库并基于 `main` 创建分支，分支名建议：
   - `feat/<简短描述>`、`fix/<简短描述>`、`docs/<简短描述>`、`refactor/<简短描述>`、`test/<简短描述>`、`chore/<简短描述>`；
2. 开发并本地通过第 1 节的全部检查；
3. 推送分支并在 GitHub 创建 PR（目标分支 `main`）；
4. PR 标题同样遵循 `<type>(<scope>): <subject>`；
5. 填写 PR 模板（动机、改动、验证命令、影响面）；规则类改动必须附官方依据；
6. 维护者 Review 通过且 CI 全绿后合并（推荐 **Squash and merge**，squash 后的提交信息保持规范）。

## 6. PR 检查清单

- [ ] `make test` 通过（或 `ctest` 4 项全过），且 `sgs_selftest --verify` 无失败；
- [ ] 编译零错误、尽量零警告（`-Wall -Wextra -Wshadow`）；
- [ ] 规则改动：附官方 FAQ / 规则链接或出处，并在 `tests/selftest_rules.cpp`（或 `selftest_rules_faq.cpp` / `selftest_identity.cpp` / `selftest_ai.cpp` / `selftest_audit.cpp` / `selftest_arch.cpp`）增加对应场景；
- [ ] 状态结构改动：同步更新 `Game::saveSnapshot` / `loadSnapshot`（`g`/`pflags` 为 `key=value`，用 `KvOut`/`KvIn` 命名读写并提升 `SGS_SNAPSHOT` 版本号，当前 `5`），确认快照 round-trip、严格键值校验与续跑等价测试通过；
- [ ] 新武将 / 新卡牌：在 `GeneralRegistry` / 牌表登记，并补充至少一个 `--verify` 场景与 AI 行为（如适用）；
- [ ] 随机性：只能使用 `Game` 持有的 `Rng`（`rng.below` / `rng.shuffle`），禁止 `rand()`、`std::random_device`、`std::shuffle`、`std::uniform_int_distribution` 等跨标准库不一致的接口；
- [ ] 不引入越界访问/空指针风险：新增取牌、下标访问、索引循环前先做边界校验；
- [ ] 不提交构建产物（`build/`、`build-cmake/`、`*.exe`、`*.o`、`failures/` 等已在 `.gitignore`）；
- [ ] 源码与文档保持 **UTF-8** 编码，换行统一 LF；
- [ ] 公共接口变更需同步更新 `README.md` / `build-guide.txt` 中的相关说明；
- [ ] 已递增根目录 `VERSION`，并在 `README.md`「更新日志」顶部新增对应 `### vX.Y.Z（日期）` 条目，且 `python3 scripts/check_version.py` 与 `python3 scripts/release_notes.py <version>` 输出正确；
- [ ] 确认 CI 全绿后 Release 任务能自动产出三平台产物（首次发布或修改工作流时检查 Actions 日志与 Release 页面）。

## 7. 代码风格约定

- 语言标准：C++17，优先标准库；规则内核不引入第三方依赖；
- 编码：UTF-8（不带 BOM），LF 换行；中文日志使用全角标点与既有风格保持一致；
- 缩进：与所在文件保持一致（规则内核源码通常行首不缩进；测试文件使用 4 空格），不要整体重排无关行；
- 命名：类型用 PascalCase，函数/变量用 camelCase，成员变量与既有代码保持一致；布尔字段用 `is/has/can` 前缀；
- 注释：解释**为什么**（规则依据、边界条件、不变量），不要复述代码；
- 错误与边界：可预期的非法输入（越界下标、空指针、无效编号）要校验并给出提示，不允许未定义行为；
- 确定性：不要依赖 `unordered_map` 遍历顺序、全局可变状态或时间相关种子（测试/回放必须显式 seed）。

## 8. 新增内容放置指南

- **新卡牌**：在 `src/card.h` 的 `CardType` 与牌表及声明式 `CARD_META[]` 中登记（分类/射程/评分/距离自动生效）；结算逻辑放 `src/game_cards.cpp`（【杀】与武器/防具相关放 `src/game_sha.cpp`）并通过 `consumeHandCard` 统一入口；同时在 `tests/selftest_rules.cpp` 添加场景。
- **新武将**：继承 `StandardGeneral`（进入标将池）或 `General`，技能标识一律覆写一行 `std::uint64_t skillFlags() const override` 并登记对应 `SkillFlag` 位；在对应势力文件（`src/general_shu.cpp`/`general_wu.cpp`/`general_wei.cpp`/`general_qun.cpp`）定义派生类与工厂函数 `createGeneralXxx()`，在 `general.h` 声明工厂、在 `general.cpp` 的 `GeneralRegistry::Holder::Holder()` 末尾 `list.push_back(createGeneralXxx())` 追加注册（保持既有下标 0..27 稳定）；自检需覆盖主动技能与 AI 判断及注册顺序断言。
- **新游戏模式**：继承 `GameMode` 并在 `ModeRegistry` 注册；涉及座位/队伍/牌堆配置时确认 `validateInvariants` 与快照能正确恢复。
- **新自检场景**：加到 `tests/selftest_rules.cpp`（`runVerifyRules`）、`tests/selftest_rules_faq.cpp`（`runVerifyFaqRules`）、`tests/selftest_identity.cpp`（`runVerifyIdentity`）、`tests/selftest_ai.cpp`（`runVerifyAi`）、`tests/selftest_audit.cpp`（`runVerifyAudit`）或 `tests/selftest_arch.cpp`（`runVerifyArch`）中，公共夹具见 `tests/selftest_common.h`；核心/快照/回放类加到 `tests/selftest.cpp` 的 `runVerify()`；需要中断/恢复用 `turnBoundaryHook`；发现回归时在 commit message 中附复现 seed 与命令。
- **规则依据**：以游卡官方规则集 / 官方 FAQ / 武将页为准；若不同版本口径有差异，在代码注释与 `README.md`「官方规则核对记录」中写明采用的口径。

## 9. 行为准则

- 尊重其他贡献者，技术讨论对事不对人；
- 不要提交他人未授权的素材或与项目无关的大文件；
- 发现安全或规则严重问题请先私下联系维护者，或在 Issue 中避免公开可直接利用的细节。
