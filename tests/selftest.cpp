// ==================== 自检系统 sgs_selftest ====================
// 目标：确定性复现 / AI 自对弈与随机输入探索 / 不变量快速失败 / 失败材料自动落盘与自动缩小。
// 用法：
//   sgs_selftest --verify
//   sgs_selftest --fuzz --games 100 --mode all --policy ai|script --seed 1 --out failures
//   sgs_selftest --replay <gameSeed> --mode duel|barrage|team --policy ai|script --out failures
#include "game.h"
#include "console.h"
#include "ai.h"
#include "rng.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

namespace {

// 一条可回放的输入动作：kind=0 表示菜单选择结果（readChoice），kind=1 表示原始命令词（readToken）
struct InputAction {
    int kind;
    int choice;
    std::string token;
};

// 随机玩家输入源：模拟真人通过控制台菜单输入（合法/取消/垃圾/EOF），用于覆盖 human 交互路径。
// 同时记录产生的每条动作（recorded()），供失败复现与自动缩小（delta-debug）使用。
class ScriptedInput : public ConsoleInput {
public:
    ScriptedInput(uint64_t seed, int budget = 6000)
        : rng(deriveSeed(seed, 0x5C8197A5ULL)), tokensLeft(budget) {}

    bool readChoice(int lo, int hi, int &out) override {
        if (tokensLeft <= 0) return false; // simulate EOF
        --tokensLeft;
        if (lo > hi) { lo = 0; hi = 0; }
        if (lo <= 0) {
            if (hi <= 0) out = 0;
            else if (rng.below(10) == 0) out = 0; // cancel / decline
            else {
                out = 1 + rng.below(hi);
                if (rng.below(8) == 0) out = hi;  // sometimes pick last option
            }
        } else {
            out = lo + rng.below(hi - lo + 1);
        }
        actions.push_back(InputAction{0, out, ""});
        return true;
    }

    bool readToken(string &out) override {
        if (tokensLeft <= 0) return false;
        --tokensLeft;
        int r = rng.below(24);
        if (r < 4) out = "0";                       // end play phase
        else if (r < 14) out = to_string(1 + rng.below(12)); // hand number / out-of-range number
        else {
            static const char keys[] = "hHzZsSrRjJgGqQlLkKcCxX";
            out = string(1, keys[rng.below((int)sizeof(keys) - 1)]); // hotkeys / uppercase / junk
        }
        actions.push_back(InputAction{1, 0, out});
        return true;
    }

    int left() const { return tokensLeft; }
    const std::vector<InputAction>& recorded() const { return actions; }

private:
    Rng rng;
    int tokensLeft;
    std::vector<InputAction> actions;
};

// 回放录制下来的动作序列（自动缩小的候选输入）：菜单选择按当前 [lo,hi] 钳制，种类不匹配时给安全默认值
class ReplayInput : public ConsoleInput {
public:
    explicit ReplayInput(const std::vector<InputAction>& a) : actions(a), pos(0) {}
    bool readChoice(int lo, int hi, int &out) override {
        if (pos >= actions.size()) return false;
        const InputAction& a = actions[pos++];
        if (lo > hi) { lo = 0; hi = 0; }
        int v = (a.kind == 0) ? a.choice : (lo <= 0 ? 0 : lo);
        if (v < lo) v = lo;
        if (v > hi) v = hi;
        out = v;
        return true;
    }
    bool readToken(std::string &out) override {
        if (pos >= actions.size()) return false;
        const InputAction& a = actions[pos++];
        out = (a.kind == 1) ? a.token : std::string("0");
        return true;
    }
private:
    const std::vector<InputAction>& actions;
    size_t pos;
};

class ScopedConsoleInput {
public:
    explicit ScopedConsoleInput(ConsoleInput* in) : prev(consoleInput()) { setConsoleInput(in); }
    ~ScopedConsoleInput() { setConsoleInput(prev); }
private:
    ConsoleInput* prev;
};

const char* modeKey(int idx) {
    switch (idx) {
    case 0: return "duel";
    case 1: return "barrage";
    case 2: return "team";
    case 3: return "identity5";
    case 4: return "identity8";
    default: return "unknown";
    }
}

int modeFromKey(const string& key) {
    if (key == "duel" || key == "1") return 0;
    if (key == "barrage" || key == "2") return 1;
    if (key == "team" || key == "3") return 2;
    if (key == "identity5" || key == "id5" || key == "4") return 3;
    if (key == "identity8" || key == "id8" || key == "5") return 4;
    return -1;
}

string hexU64(uint64_t v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%016llx", (unsigned long long)v);
    return string(buf);
}

// 用指定输入源运行单局并捕获完整输出；异常只捕获不吞掉语义（返回错误信息）
// input == NULL：全 AI 对弈；input != NULL：由该输入源驱动玩家1（human 路径）
bool runGameWithInput(uint64_t gameSeed, int modeIdx, ConsoleInput* input,
                      string& transcript, string& error) {
    GameMode* m = ModeRegistry::get(modeIdx);
    std::unique_ptr<ScopedConsoleInput> inputGuard;
    if (input != NULL) inputGuard.reset(new ScopedConsoleInput(input));
    ScopedCoutCapture cap;
    bool ok = true;
    try {
        Game game(gameSeed);
        game.modePreset = true;
        game.setMode(m);
        if (input != NULL) {
            game.forceAllAI = false;
            game.p1->isAI = false; // human console path driven by injected input
            game.p2->isAI = true;
        } else {
            game.forceAllAI = true;
            game.p1->isAI = true;
            game.p2->isAI = true;
        }
        game.run();
    } catch (const InvariantViolation& e) {
        ok = false;
        error = string("InvariantViolation: ") + e.what();
    } catch (const std::exception& e) {
        ok = false;
        error = string("std::exception: ") + e.what();
    } catch (...) {
        ok = false;
        error = "unknown exception";
    }
    transcript = cap.text();
    return ok;
}

// 运行单局并捕获完整输出；scriptPolicy=true 时使用 ScriptedInput（随机玩家输入），
// recordedOut 非空时输出本次运行录制的动作序列（失败时用于复现与自动缩小）。
bool runGameCaptured(uint64_t gameSeed, int modeIdx, bool scriptPolicy,
                     string& transcript, string& error,
                     std::vector<InputAction>* recordedOut = NULL) {
    std::unique_ptr<ScriptedInput> scripted;
    if (scriptPolicy) scripted.reset(new ScriptedInput(gameSeed));
    bool ok = runGameWithInput(gameSeed, modeIdx, scripted.get(), transcript, error);
    if (recordedOut != NULL && scripted) *recordedOut = scripted->recorded();
    return ok;
}

// 用录制/缩小后的动作序列重放单局
bool replayActions(uint64_t gameSeed, int modeIdx, const std::vector<InputAction>& actions,
                   string& transcript, string& error) {
    ReplayInput in(actions);
    return runGameWithInput(gameSeed, modeIdx, &in, transcript, error);
}

// 把动作序列序列化成可读文本（失败制品 input.txt / input_min.txt）
std::string formatActions(const std::vector<InputAction>& actions) {
    std::ostringstream os;
    for (size_t i = 0; i < actions.size(); ++i) {
        const InputAction& a = actions[i];
        if (a.kind == 0) os << "choice " << a.choice << "\n";
        else os << "token " << std::quoted(a.token) << "\n";
    }
    return os.str();
}

// 经典 delta-debug（ddmin）：在保持 fails(candidate) 为真的前提下，把动作序列缩到 1-minimal
std::vector<InputAction> shrinkActions(const std::vector<InputAction>& input,
                                       const std::function<bool(const std::vector<InputAction>&)>& fails) {
    std::vector<InputAction> cur = input;
    if (!fails(cur)) return cur; // 原序列都不满足失败谓词：不缩
    int n = 2;
    while ((int)cur.size() > 0) {
        int chunk = ((int)cur.size() + n - 1) / n;
        if (chunk < 1) chunk = 1;
        bool reduced = false;
        for (int start = 0; start < (int)cur.size(); start += chunk) {
            int end = start + chunk;
            if (end > (int)cur.size()) end = (int)cur.size();
            std::vector<InputAction> cand;
            cand.reserve(cur.size() - (size_t)(end - start));
            for (int i = 0; i < start; ++i) cand.push_back(cur[i]);
            for (int i = end; i < (int)cur.size(); ++i) cand.push_back(cur[i]);
            if (cand.size() == cur.size()) continue;
            if (fails(cand)) {
                cur.swap(cand);
                if (n > 2) --n;
                reduced = true;
                break;
            }
        }
        if (!reduced) {
            if (n >= (int)cur.size()) break;
            n *= 2;
            if (n > (int)cur.size()) n = (int)cur.size();
        }
    }
    // 逐条删除补一轮，保证 1-minimal
    bool changed = true;
    while (changed && cur.size() > 1) {
        changed = false;
        for (size_t i = 0; i < cur.size(); ++i) {
            std::vector<InputAction> cand = cur;
            cand.erase(cand.begin() + (long)i);
            if (fails(cand)) { cur.swap(cand); changed = true; break; }
        }
    }
    return cur;
}

// 对脚本输入失败做自动缩小：只接受“同类失败”（InvariantViolation 仍为 InvariantViolation，其他异常仍为其他异常）
bool shrinkFailureActions(uint64_t gameSeed, int modeIdx, const std::vector<InputAction>& recorded,
                          const std::string& baseError, std::vector<InputAction>& outMin) {
    bool baseInv = (baseError.find("InvariantViolation") == 0);
    auto sameFailure = [&](const std::vector<InputAction>& acts) -> bool {
        string t2, e2;
        bool ok2 = replayActions(gameSeed, modeIdx, acts, t2, e2);
        if (ok2) return false;
        bool inv2 = (e2.find("InvariantViolation") == 0);
        return inv2 == baseInv;
    };
    if (!sameFailure(recorded)) return false;
    outMin = shrinkActions(recorded, sameFailure);
    return true;
}

struct FailureArtifact {
    int modeIdx = 0;
    bool scriptPolicy = false;
    uint64_t gameSeed = 0;
    uint64_t masterSeed = 0;
    long long gameIndex = -1;
    string error;
    std::vector<InputAction> actions;    // 原始录制输入（script 策略）
    std::vector<InputAction> minActions; // delta-debug 缩小后的最小复现输入
    bool hasActions = false;
    bool hasMinActions = false;
};

string writeFailureArtifact(const string& outDir, const FailureArtifact& info, const string& transcript) {
    namespace fs = std::filesystem;
    fs::path dir(outDir);
    fs::create_directories(dir);
    string policy = info.scriptPolicy ? "script" : "ai";
    string base = string(modeKey(info.modeIdx)) + "-" + policy + "-" + hexU64(info.gameSeed);
    fs::path artDir = dir / base;
    int suffix = 0;
    while (fs::exists(artDir)) {
        ++suffix;
        artDir = dir / (base + "-" + to_string(suffix));
    }
    fs::create_directories(artDir);
    {
        std::ofstream rep((artDir / "report.txt").string(), std::ios::binary);
        rep << "mode=" << modeKey(info.modeIdx) << "\n";
        rep << "policy=" << policy << "\n";
        rep << "game_seed_decimal=" << info.gameSeed << "\n";
        rep << "game_seed_hex=" << hexU64(info.gameSeed) << "\n";
        rep << "master_seed=" << info.masterSeed << "\n";
        rep << "game_index=" << info.gameIndex << "\n";
        rep << "error=" << info.error << "\n";
        if (info.hasActions) rep << "recorded_actions=" << info.actions.size() << "\n";
        if (info.hasMinActions) rep << "minimized_actions=" << info.minActions.size() << "\n";
        rep << "replay_command=./sgs_selftest --replay " << info.gameSeed
            << " --mode " << modeKey(info.modeIdx) << " --policy " << policy
            << " --out " << outDir << "\n";
    }
    {
        std::ofstream tr((artDir / "transcript.txt").string(), std::ios::binary);
        tr << transcript;
    }
    if (info.hasActions) {
        std::ofstream f((artDir / "input.txt").string(), std::ios::binary);
        f << formatActions(info.actions);
    }
    if (info.hasMinActions) {
        std::ofstream f((artDir / "input_min.txt").string(), std::ios::binary);
        f << formatActions(info.minActions);
    }
    return artDir.string();
}

struct VerifyResult {
    int checks = 0;
    int failures = 0;
    void check(bool cond, const string& name) {
        ++checks;
        if (!cond) {
            ++failures;
            std::cout << "  [FAIL] " << name << "\n";
        }
    }
};

bool expectInvariantFail(const Game& g, const string& needle, VerifyResult& vr, const string& name) {
    string err;
    bool ok = g.validateInvariants(&err);
    vr.check(!ok, name + " (validator should reject)");
    if (!ok) {
        bool matched = err.find(needle) != string::npos;
        vr.check(matched, name + " (error should mention '" + needle + "', got: " + err + ")");
        return matched;
    }
    return false;
}

Card takeFromDraw(Game& g) {
    Card c = g.drawPile.back();
    g.drawPile.pop_back();
    return c;
}

// 快照变形测试专用：在回合边界中断当前主循环（不继承 std::exception，仅作控制流）
struct StopRun {};

struct SnapshotProbe {
    bool ok = true;
    bool stopped = false;
    std::string error;
    std::string transcript;
    std::string snapshot;
};

// 以 AI 对弈跑到第 stopAfterTurns 个“完整回合边界”，保存快照并中断；stopAfterTurns<0 表示不中断
SnapshotProbe runAndSnapshotAtTurn(uint64_t seed, int modeIdx, int stopAfterTurns) {
    SnapshotProbe r;
    ScopedCoutCapture cap;
    try {
        Game game(seed);
        game.modePreset = true;
        game.setMode(ModeRegistry::get(modeIdx));
        game.forceAllAI = true;
        game.p1->isAI = true;
        game.p2->isAI = true;
        int boundaries = 0;
        if (stopAfterTurns > 0) {
            game.turnBoundaryHook = [&](Game& g) {
                ++boundaries;
                if (boundaries == stopAfterTurns) {
                    r.snapshot = g.saveSnapshot();
                    throw StopRun();
                }
            };
        }
        game.run();
    } catch (const StopRun&) {
        r.stopped = true;
    } catch (const InvariantViolation& e) {
        r.ok = false;
        r.error = std::string("InvariantViolation: ") + e.what();
    } catch (const std::exception& e) {
        r.ok = false;
        r.error = std::string("std::exception: ") + e.what();
    } catch (...) {
        r.ok = false;
        r.error = "unknown exception";
    }
    r.transcript = cap.text();
    return r;
}

struct SnapshotResume {
    bool ok = true;
    std::string error;
    std::string transcript;
    bool roundTrip = false;
    bool invariantsOk = false;
};

// 把快照恢复到全新的 Game（刻意用 Game(0)：验证 loadSnapshot 不依赖原对象的初始状态/模式/座位数）
SnapshotResume resumeFromSnapshot(const std::string& snap) {
    SnapshotResume r;
    ScopedCoutCapture cap;
    try {
        Game g(0);
        std::string err;
        if (!g.loadSnapshot(snap, &err)) {
            r.ok = false;
            r.error = "loadSnapshot failed: " + err;
            r.transcript = cap.text();
            return r;
        }
        r.roundTrip = (g.saveSnapshot() == snap);
        std::string ierr;
        r.invariantsOk = g.validateInvariants(&ierr);
        g.turnBoundaryHook = nullptr;
        g.runLoop();
    } catch (const InvariantViolation& e) {
        r.ok = false;
        r.error = std::string("InvariantViolation: ") + e.what();
    } catch (const std::exception& e) {
        r.ok = false;
        r.error = std::string("std::exception: ") + e.what();
    }
    r.transcript = cap.text();
    return r;
}

// 把快照中第二张牌的 uid 改成第一张牌的 uid（构造违反不变量“uid 唯一”的损坏快照）
std::string corruptSnapshotDuplicateUid(const std::string& snap) {
    std::vector<std::string> lines;
    std::string cur;
    for (size_t i = 0; i < snap.size(); ++i) {
        if (snap[i] == '\n') { lines.push_back(cur); cur.clear(); }
        else cur += snap[i];
    }
    if (!cur.empty()) lines.push_back(cur);
    int firstUid = -1;
    for (size_t i = 0; i < lines.size(); ++i) {
        std::istringstream is(lines[i]);
        std::string kw;
        if (!(is >> kw) || kw != "card") continue;
        int type, suit, point, attr, phys, uid, red;
        if (!(is >> type >> suit >> point >> attr >> phys >> uid >> red)) continue;
        if (firstUid < 0) { firstUid = uid; continue; }
        std::ostringstream os;
        os << "card " << type << ' ' << suit << ' ' << point << ' ' << attr << ' '
           << phys << ' ' << firstUid << ' ' << red;
        lines[i] = os.str();
        break;
    }
    std::string out;
    for (size_t i = 0; i < lines.size(); ++i) { out += lines[i]; out += '\n'; }
    return out;
}

// 把快照中第一条 pattr 行的 hp 字段改成指定值（构造解析通过但违反体力不变量的损坏快照）
std::string corruptSnapshotFirstPlayerHp(const std::string& snap, int badHp) {
    std::vector<std::string> lines;
    std::string cur;
    for (size_t i = 0; i < snap.size(); ++i) {
        if (snap[i] == '\n') { lines.push_back(cur); cur.clear(); }
        else cur += snap[i];
    }
    if (!cur.empty()) lines.push_back(cur);
    for (size_t i = 0; i < lines.size(); ++i) {
        std::istringstream is(lines[i]);
        std::string kw;
        if (!(is >> kw) || kw != "pattr") continue;
        int gi = 0, ai = 0, hp = 0, maxHp = 0, seat = 0, team = 0, distMod = 0, defDistMod = 0;
        if (!(is >> gi >> ai >> hp >> maxHp >> seat >> team >> distMod >> defDistMod)) continue;
        std::ostringstream os;
        os << "pattr " << gi << ' ' << ai << ' ' << badHp << ' ' << maxHp << ' '
           << seat << ' ' << team << ' ' << distMod << ' ' << defDistMod;
        lines[i] = os.str();
        break;
    }
    std::string out;
    for (size_t i = 0; i < lines.size(); ++i) { out += lines[i]; out += '\n'; }
    return out;
}

// 修改快照 g 行的牌堆配置位（wm），构造“牌堆配置与牌张数不一致”的损坏快照
std::string corruptSnapshotDeckFlag(const std::string& snap, bool withMounts) {
    std::vector<std::string> lines;
    std::string cur;
    for (size_t i = 0; i < snap.size(); ++i) {
        if (snap[i] == '\n') { lines.push_back(cur); cur.clear(); }
        else cur += snap[i];
    }
    if (!cur.empty()) lines.push_back(cur);
    for (size_t i = 0; i < lines.size(); ++i) {
        std::istringstream is(lines[i]);
        std::string kw;
        if (!(is >> kw) || kw != "g") continue;
        int turnNo = 0, loopIdx = 0, loopRounds = 0, sd = 0, sp = 0, cl = 0, tm = 0, wm = 0;
        int fa = 0, mp = 0, forcedPickIdx = 0, nextCardUid = 0, modeIdx = 0, hd = 0;
        int turnSeat = 0, damageSeat = 0, lordSeat = 0, omni = 0;
        if (!(is >> turnNo >> loopIdx >> loopRounds >> sd >> sp >> cl >> tm >> wm >> fa >> mp
                 >> forcedPickIdx >> nextCardUid >> modeIdx >> hd >> turnSeat >> damageSeat >> lordSeat >> omni))
            continue;
        wm = withMounts ? 1 : 0;
        std::ostringstream os;
        os << "g " << turnNo << ' ' << loopIdx << ' ' << loopRounds << ' '
           << sd << ' ' << sp << ' ' << cl << ' ' << tm << ' '
           << wm << ' ' << fa << ' ' << mp << ' '
           << forcedPickIdx << ' ' << nextCardUid << ' ' << modeIdx << ' ' << hd << ' '
           << turnSeat << ' ' << damageSeat << ' ' << lordSeat << ' ' << omni;
        lines[i] = os.str();
        break;
    }
    std::string out;
    for (size_t i = 0; i < lines.size(); ++i) { out += lines[i]; out += '\n'; }
    return out;
}

template <typename Pred>
Card takeCardMatching(Game& g, Pred pred) {
    for (std::vector<Card>::iterator it = g.drawPile.begin(); it != g.drawPile.end(); ++it) {
        if (pred(*it)) {
            Card c = *it;
            g.drawPile.erase(it);
            return c;
        }
    }
    return Card(); // uid == 0 -> not found
}

General* findGeneral(bool (*pred)(General*)) {
    for (int i = 0; i < GeneralRegistry::count(); ++i) {
        General* gen = GeneralRegistry::get(i);
        if (gen != NULL && pred(gen)) return gen;
    }
    return NULL;
}

bool predJizhi(General* g) { return g->hasJizhi(); }
bool predQingguo(General* g) { return g->isQingguo(); }
bool predZhiheng(General* g) { return g->isZhiheng(); }
bool predJijiu(General* g) { return g->isJijiu(); }
bool predGuicai(General* g) { return g->isGuicai(); }
bool predQixi(General* g) { return g->isQixi(); }
bool predGuose(General* g) { return g->hasGuose(); }
bool predWusheng(General* g) { return g->convertTag() == "武圣"; }
bool predLiuli(General* g) { return g->hasLiuli(); }
bool predGanglie(General* g) { return g->isGanglie(); }
bool predFankui(General* g) { return g->isFankui(); }
bool predFanjian(General* g) { return g->isFanjian(); }
bool predYingzi(General* g) { return g->hasYingzi(); }

bool containsPlayer(const std::vector<Player*>& v, Player* p) {
    for (size_t i = 0; i < v.size(); ++i) if (v[i] == p) return true;
    return false;
}

bool discardHas(const Game& g, const Card& card) {
    for (size_t i = 0; i < g.discardPile.size(); ++i)
        if (samePhysicalCard(g.discardPile[i], card)) return true;
    return false;
}

int runVerify() {
    VerifyResult vr;
    // 1) RNG 确定性与范围
    {
        Rng a(0x123456789ULL), b(0x123456789ULL);
        bool same = true;
        for (int i = 0; i < 256; ++i) if (a.nextU64() != b.nextU64()) same = false;
        vr.check(same, "Rng same seed same sequence");
        Rng c(0x123456789ULL), d(0x123456788ULL);
        vr.check(c.nextU64() != d.nextU64(), "Rng different seed differs");
        Rng e(42);
        bool inRange = true;
        for (int i = 0; i < 2000; ++i) {
            int n = 1 + (i % 97);
            int v = e.below(n);
            if (v < 0 || v >= n) inRange = false;
        }
        vr.check(inRange, "Rng::below in range");
        vr.check(deriveSeed(7, 1) == deriveSeed(7, 1), "deriveSeed deterministic");
        vr.check(deriveSeed(7, 1) != deriveSeed(7, 2), "deriveSeed stream independent");
    }
    // 2) 不变量能够抓出故障注入
    {
        Game g(101);
        string err;
        vr.check(g.validateInvariants(&err), "fresh Game passes invariants (" + err + ")");
    }
    { // 丢失一张牌（牌数守恒）
        Game g(102);
        g.drawPile.pop_back();
        expectInvariantFail(g, "card count mismatch", vr, "fault: missing card");
    }
    { // 重复 uid
        Game g(103);
        Card c = takeFromDraw(g);
        g.p1->gainCard(c, true);
        g.p1->gainCard(c, true);
        expectInvariantFail(g, "duplicate card uid", vr, "fault: duplicate uid");
    }
    { // 账本偏差
        Game g(104);
        g.p1->totalUsed += 1;
        expectInvariantFail(g, "ledger", vr, "fault: ledger counter drift");
    }
    { // 账本分项不一致
        Game g(105);
        g.p1->leftByType[CARD_SHA] += 1;
        expectInvariantFail(g, "ledger", vr, "fault: leftByType drift");
    }
    { // 体力越界
        Game g(106);
        g.p1->hp = g.p1->maxHp + 1;
        expectInvariantFail(g, "hp out of range", vr, "fault: hp out of range");
    }
    { // 过期/幽灵明牌记忆
        Game g(107);
        Card c = g.drawPile.back(); // not in p2's hand
        g.p1->knownOppHand.push_back(c);
        g.p1->knownOppOwner.push_back(g.p2);
        expectInvariantFail(g, "stale known memory", vr, "fault: stale known memory");
    }
    { // 重复明牌记忆
        Game g(108);
        Card c = takeFromDraw(g);
        g.p2->gainCard(c, true);
        g.p1->knownOppHand.push_back(c);
        g.p1->knownOppOwner.push_back(g.p2);
        g.p1->knownOppHand.push_back(c);
        g.p1->knownOppOwner.push_back(g.p2);
        expectInvariantFail(g, "duplicate known memory", vr, "fault: duplicate known memory");
    }
    // 2b) 官方规则回归场景
    { // 【火攻】可以火攻自己（有 >=2 手牌时），对自身造成 1 点火焰伤害
        Game g(0x501);
        General* none = GeneralRegistry::get(0);
        g.p1->setGeneral(none);
        g.p1->isAI = true;
        Card hg = takeCardMatching(g, [](const Card& c) { return c.type == CARD_HUOGONG; });
        Card other = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
        vr.check(hg.uid > 0 && other.uid > 0, "huogong setup cards found");
        g.p1->gainCard(hg, true);
        g.p1->gainCard(other, true);
        std::vector<Player*> tg = g.legalTargets(g.p1, CARD_HUOGONG);
        vr.check(containsPlayer(tg, g.p1), "huogong: self is legal target with >=2 hand cards");
        vr.check(!containsPlayer(tg, g.p2), "huogong: empty-hand opponent is not legal target");
        int hpBefore = g.p1->hp;
        {
            ScopedCoutCapture cap;
            g.useHuogong(g.p1, g.p1);
        }
        vr.check(g.p1->hp == hpBefore - 1, "huogong self: deals 1 fire damage to self");
        vr.check(g.p1->handCards.empty(), "huogong self: revealed card discarded + Fire Attack consumed");
        vr.check(discardHas(g, hg) && discardHas(g, other), "huogong self: both cards in discard pile");
        string err;
        vr.check(g.validateInvariants(&err), "huogong self invariants: " + err);
        std::vector<Player*> tg2 = g.legalTargets(g.p1, CARD_HUOGONG);
        vr.check(!containsPlayer(tg2, g.p1), "huogong: cannot self-target with 0 hand cards");
    }
    { // 【集智】使用【无懈可击】同样触发摸牌（官方 FAQ）
        Game g(0x502);
        General* jz = findGeneral(predJizhi);
        vr.check(jz != NULL, "jizhi general exists");
        if (jz != NULL) {
            g.p1->setGeneral(jz);
            g.p1->isAI = true;
            g.p2->isAI = true;
            g.p2->hp = 1;
            g.currentTurnPlayer = g.p2;
            Card wx = takeCardMatching(g, [](const Card& c) { return c.type == CARD_WUXIE; });
            vr.check(wx.uid > 0, "jizhi wuxie card found");
            g.p1->gainCard(wx, true);
            int drawnBefore = g.p1->totalDrawn;
            {
                ScopedCoutCapture cap;
                g.resolveWuxie(g.p1, CARD_NANMANRUQIN); // 敌方使用的南蛮指向黄月英自己，她才会出无懈
            }
            vr.check(g.p1->handCards.size() == 1, "jizhi on Wuxie: spent 1 and drew 1 (hand stays 1)");
            vr.check(g.p1->totalDrawn == drawnBefore + 1, "jizhi on Wuxie: drew 1 card");
            vr.check(discardHas(g, wx), "jizhi on Wuxie: Wuxie entered discard");
            string err;
            vr.check(g.validateInvariants(&err), "jizhi Wuxie invariants: " + err);
        }
    }
    { // 【洛神】走真正“判定”流程：黑后红停止；司马懿【鬼才】可改判
        Game g(0x503);
        General* zj = findGeneral(predQingguo);
        vr.check(zj != NULL, "luoshen general exists");
        if (zj != NULL) {
            g.p1->setGeneral(zj);
            g.p1->isAI = true;
            g.p2->isAI = true;
            Card black = takeCardMatching(g, [](const Card& c) { return !c.red; });
            Card red = takeCardMatching(g, [](const Card& c) { return c.red && c.type != CARD_WUXIE; });
            vr.check(black.uid > 0 && red.uid > 0, "luoshen setup cards found");
            g.drawPile.push_back(red);   // 第二张：红 -> 停止
            g.drawPile.push_back(black); // 第一张（牌堆顶）：黑 -> 获得并继续
            {
                ScopedCoutCapture cap;
                g.p1->general->onTurnStart(g.p1, g.p2);
            }
            vr.check(g.p1->handCards.size() == 1 && samePhysicalCard(g.p1->handCards[0], black),
                     "luoshen: black judgment card obtained, red stops");
            vr.check(discardHas(g, red), "luoshen: red judgment card stays in discard");
            string err;
            vr.check(g.validateInvariants(&err), "luoshen invariants: " + err);
        }
        Game g2(0x504);
        General* zj2 = findGeneral(predQingguo);
        General* guicai = findGeneral(predGuicai);
        vr.check(zj2 != NULL && guicai != NULL, "guicai + luoshen generals exist");
        if (zj2 != NULL && guicai != NULL) {
            g2.p1->setGeneral(zj2);
            g2.p2->setGeneral(guicai);
            g2.p1->isAI = true;
            g2.p2->isAI = true;
            g2.currentTurnPlayer = g2.p1;
            Card black = takeCardMatching(g2, [](const Card& c) { return !c.red; });
            Card redSha = takeCardMatching(g2, [](const Card& c) { return c.red && c.type == CARD_SHA; });
            vr.check(black.uid > 0 && redSha.uid > 0, "guicai setup cards found");
            g2.p2->gainCard(redSha, true);
            g2.drawPile.push_back(black); // 牌堆顶黑，会被司马懿用红杀改判
            {
                ScopedCoutCapture cap;
                g2.p1->general->onTurnStart(g2.p1, g2.p2);
            }
            vr.check(g2.p1->handCards.empty(), "luoshen + guicai: enemy changes to red, no card gained");
            vr.check(discardHas(g2, black) && discardHas(g2, redSha), "guicai: old judge + new judge in discard");
            string err;
            vr.check(g2.validateInvariants(&err), "luoshen + guicai invariants: " + err);
        }
    }
    { // 【制衡】可以弃置装备区里的牌（含白银狮子回血）
        Game g(0x505);
        General* sq = findGeneral(predZhiheng);
        vr.check(sq != NULL, "zhiheng general exists");
        if (sq != NULL) {
            g.p1->setGeneral(sq);
            g.p1->isAI = true;
            g.p1->hp = 2;
            Card baiyin = takeCardMatching(g, [](const Card& c) { return c.type == CARD_BAIYIN_SHI; });
            vr.check(baiyin.uid > 0, "baiyin card found");
            g.p1->armor = baiyin;
            {
                ScopedCoutCapture cap;
                g.useZhihengSkill(g.p1);
            }
            vr.check(g.p1->hp == 3, "zhiheng Baiyin: discarding armor heals 1");
            vr.check(!g.p1->armor.has_value(), "zhiheng: armor removed");
            vr.check(g.p1->handCards.size() == 1, "zhiheng: drew 1 card for discarded Baiyin");
            vr.check(discardHas(g, baiyin), "zhiheng: Baiyin in discard");
            string err;
            vr.check(g.validateInvariants(&err), "zhiheng invariants: " + err);
        }
    }
    { // 【急救】可用装备区里的红色牌当【桃】
        Game g(0x506);
        General* ht = findGeneral(predJijiu);
        vr.check(ht != NULL, "jijiu general exists");
        if (ht != NULL) {
            g.p1->setGeneral(ht);
            g.p1->isAI = true;
            g.p1->hp = 0;
            g.currentTurnPlayer = g.p2; // 回合外
            Card redEquip = takeCardMatching(g, [](const Card& c) {
                return isEquipCard(c.type) && c.red;
            });
            vr.check(redEquip.uid > 0, "red equipment card found");
            g.p1->weapon = redEquip;
            {
                ScopedCoutCapture cap;
                g.resolveDyingState(g.p1);
            }
            vr.check(!g.p1->isDead && g.p1->hp == 1, "jijiu red equipment: saved from dying");
            vr.check(!g.p1->weapon.has_value(), "jijiu: red equipment consumed");
            vr.check(discardHas(g, redEquip), "jijiu: card in discard");
            string err;
            vr.check(g.validateInvariants(&err), "jijiu invariants: " + err);
        }
    }
    { // 【国色】可用装备区里的方块牌当【乐不思蜀】；离开判定区后还原实体牌
        Game g(0x507);
        General* gs = findGeneral(predGuose);
        vr.check(gs != NULL, "guose general exists");
        if (gs != NULL) {
            g.p1->setGeneral(gs);
            g.p1->isAI = true;
            Card diamondEquip = takeCardMatching(g, [](const Card& c) {
                return isEquipCard(c.type) && c.suit == SUIT_DIAMOND;
            });
            vr.check(diamondEquip.uid > 0, "guose: diamond equipment found");
            g.p1->weapon = diamondEquip;
            int r = g.equipZoneIndex(g.p1, 0);
            {
                ScopedCoutCapture cap;
                g.useGuoseAsLebu(g.p1, g.p2, r);
            }
            vr.check(!g.p1->weapon.has_value(), "guose: equipment card consumed as Indulgence");
            vr.check(g.p2->judgeArea.size() == 1, "guose: Indulgence placed in judge area");
            if (g.p2->judgeArea.size() == 1) {
                vr.check(g.p2->judgeArea[0].type == CARD_LEBUSISHU, "guose equip: behaves as Indulgence");
                vr.check(physicalTypeOf(g.p2->judgeArea[0]) == diamondEquip.type,
                         "guose equip: physical type preserved");
            }
            string err;
            vr.check(g.validateInvariants(&err), "guose equip invariants: " + err);
            {
                ScopedCoutCapture cap;
                g.judgePhase(g.p2, g.p1);
            }
            vr.check(g.p2->judgeArea.empty(), "guose equip: judge area cleared");
            vr.check(discardHas(g, diamondEquip), "guose equip: restored physical equipment card in discard");
            vr.check(g.validateInvariants(&err), "guose equip after judge invariants: " + err);
        }
    }
    { // 【奇袭】可用装备区里的黑色牌当【过河拆桥】
        Game g(0x508);
        General* qx = findGeneral(predQixi);
        vr.check(qx != NULL, "qixi general exists");
        if (qx != NULL) {
            g.p1->setGeneral(qx);
            g.p1->isAI = true;
            Card blackEquip = takeCardMatching(g, [](const Card& c) {
                return isEquipCard(c.type) && !c.red;
            });
            Card victimCard = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
            vr.check(blackEquip.uid > 0 && victimCard.uid > 0, "qixi setup cards found");
            g.p1->weapon = blackEquip;
            g.p2->gainCard(victimCard, true);
            int r = g.equipZoneIndex(g.p1, 0);
            {
                ScopedCoutCapture cap;
                g.useQixiAsGuohe(g.p1, g.p2, r);
            }
            vr.check(!g.p1->weapon.has_value(), "qixi: black equipment consumed");
            vr.check(g.p2->handCards.empty(), "qixi: target's card dismantled");
            vr.check(discardHas(g, blackEquip) && discardHas(g, victimCard),
                     "qixi: both equipment and dismantled card in discard");
            string err;
            vr.check(g.validateInvariants(&err), "qixi equip invariants: " + err);
        }
    }
    // 2c) 快照恢复等价（变形测试）：回合边界快照 → 恢复到全新 Game → 续跑，输出必须与不中断整局逐字节一致
    for (int m = 0; m < ModeRegistry::count(); ++m) {
        uint64_t seed = deriveSeed(0x5A17C0DEULL, (uint64_t)(m + 1));
        std::string full, ferr;
        bool fok = runGameCaptured(seed, m, false, full, ferr);
        vr.check(fok, std::string("snapshot baseline ok (") + modeKey(m) + "): " + ferr);
        int tested = 0;
        for (int stopAt = 1; stopAt <= 3; ++stopAt) {
            SnapshotProbe cut = runAndSnapshotAtTurn(seed, m, stopAt);
            vr.check(cut.ok, std::string("snapshot cut ok (") + modeKey(m) + ",turn=" + std::to_string(stopAt) + "): " + cut.error);
            if (!cut.ok) continue;
            if (!cut.stopped) { // 对局在该边界前已结束：前缀应与整局一致
                vr.check(cut.transcript == full, std::string("snapshot short game prefix equals full (") + modeKey(m) + ")");
                continue;
            }
            SnapshotResume res = resumeFromSnapshot(cut.snapshot);
            std::string tag = std::string(modeKey(m)) + ",turn=" + std::to_string(stopAt);
            vr.check(res.ok, "snapshot resume ok (" + tag + "): " + res.error);
            vr.check(res.roundTrip, "snapshot round-trip stable (" + tag + ")");
            vr.check(res.invariantsOk, "snapshot restored state passes invariants (" + tag + ")");
            vr.check(cut.transcript + res.transcript == full,
                     "snapshot resume equals uninterrupted game (" + tag + ")");
            vr.check(full.find("本 局 结 算") != std::string::npos,
                     "snapshot resumed game reached settlement (" + tag + ")");
            ++tested;
        }
        vr.check(tested >= 1, std::string("snapshot boundary reached (") + modeKey(m) + ")");
    }
    // 2d) 损坏快照必须被 loadSnapshot 拒绝（parse-don't-validate + 不变量校验）
    {
        Game g(0);
        std::string err;
        vr.check(!g.loadSnapshot("not a snapshot", &err), "snapshot rejects garbage");
        vr.check(!g.loadSnapshot("SGS_SNAPSHOT 99\n", &err), "snapshot rejects future version");
        Game gv(0);
        std::string valid = gv.saveSnapshot();
        std::string truncated = valid.substr(0, valid.size() / 2);
        vr.check(!gv.loadSnapshot(truncated, &err), "snapshot rejects truncated text");
        std::string dup = corruptSnapshotDuplicateUid(valid);
        Game gd(0);
        std::string derr;
        vr.check(!gd.loadSnapshot(dup, &derr), "snapshot rejects duplicate card uid");
        vr.check(derr.find("duplicate card uid") != std::string::npos,
                 "duplicate uid error reported: " + derr);
    }
    // 2e) P0-1 回归：不同牌堆配置（153 / 160）的 Game 并存时，牌数统计与不变量互不干扰
    {
        Game a(0x1530), b(0x1600);
        a.initDeck(false);
        b.initDeck(true);
        string aerr, berr;
        vr.check(a.validateInvariants(&aerr), "P0-1: 153-deck game invariants with coexisting 160-deck game: " + aerr);
        vr.check(b.validateInvariants(&berr), "P0-1: 160-deck game invariants with coexisting 153-deck game: " + berr);
        vr.check(a.cardNumTotal == 153 && b.cardNumTotal == 160, "P0-1: per-instance deck totals isolated");
        vr.check(a.cardNum[CARD_CHITU] == 0 && b.cardNum[CARD_CHITU] == 1,
                 "P0-1: per-instance mount counts isolated");
        int poolA[CARD_TYPE_COUNT], poolB[CARD_TYPE_COUNT];
        int totalA = 0, totalB = 0;
        buildUnknownPoolAll(a.p1, a.seatOrder, a.discardPile, a.cardNum, poolA, totalA);
        buildUnknownPoolAll(b.p1, b.seatOrder, b.discardPile, b.cardNum, poolB, totalB);
        vr.check(totalA == 153 && totalB == 160, "P0-1: AI unknown pool uses each instance's deck counts");
        // 反向初始化顺序：先 160 后 153
        Game c(0x1601), d(0x1531);
        c.initDeck(true);
        d.initDeck(false);
        string cerr, derr;
        vr.check(c.validateInvariants(&cerr), "P0-1: reverse-order 160-deck game invariants: " + cerr);
        vr.check(d.validateInvariants(&derr), "P0-1: reverse-order 153-deck game invariants: " + derr);
        vr.check(c.cardNumTotal == 160 && d.cardNumTotal == 153, "P0-1: reverse-order deck totals isolated");
    }
    // 2f) P0-2 回归：loadSnapshot 失败时目标 Game 逐字节不变（含 turnBoundaryHook）
    {
        Game target(0x5A7);
        target.initDeck(false);
        string before = target.saveSnapshot();
        bool hookCalled = false;
        target.turnBoundaryHook = [&](Game&) { hookCalled = true; };
        auto expectRejected = [&](const string& bad, const string& label) {
            string err;
            bool loaded = target.loadSnapshot(bad, &err);
            vr.check(!loaded, "P0-2: rejects " + label);
            vr.check(!err.empty(), "P0-2: error reported for " + label);
            string ierr;
            vr.check(target.validateInvariants(&ierr), "P0-2: target invariants intact after " + label + ": " + ierr);
            vr.check(target.saveSnapshot() == before, "P0-2: target snapshot byte-identical after " + label);
            vr.check((bool)target.turnBoundaryHook, "P0-2: target turnBoundaryHook intact after " + label);
        };
        expectRejected(corruptSnapshotDuplicateUid(before), "duplicate uid");
        expectRejected(before.substr(0, before.size() / 2), "truncated text");
        expectRejected(corruptSnapshotFirstPlayerHp(before, 999), "invalid hp state");
        Game other160(0x160);
        other160.initDeck(true);
        string snap160 = other160.saveSnapshot();
        expectRejected(corruptSnapshotDuplicateUid(snap160), "duplicate uid from 160-deck snapshot");
        expectRejected(corruptSnapshotDeckFlag(snap160, false), "160-card snapshot with 153-deck flag");
        vr.check(!hookCalled, "P0-2: failed loads never invoke target hook");
        target.turnBoundaryHook(target);
        vr.check(hookCalled, "P0-2: original turnBoundaryHook still callable after failed loads");
        // 合法 160 张快照：成功提交，实例牌堆计数随快照更新，旧钩子被清空
        string err;
        vr.check(target.loadSnapshot(snap160, &err), "P0-2: valid 160-deck snapshot loads into 153-deck target: " + err);
        vr.check(target.saveSnapshot() == snap160, "P0-2: loaded target round-trips 160-deck snapshot");
        vr.check(target.cardNumTotal == 160 && target.cardNum[CARD_CHITU] == 1,
                 "P0-2: loaded snapshot commits per-instance deck counts");
        vr.check(!target.turnBoundaryHook, "P0-2: successful load clears stale turnBoundaryHook");
        string ierr;
        vr.check(target.validateInvariants(&ierr), "P0-2: loaded target passes invariants: " + ierr);
    }
    { // 【武圣】可用装备区里的红色牌当【杀】（使用/打出/借刀）；用掉武器本身时不计武器范围与效果
        Game g(0x509);
        g.initDeck(true); // 本场景需要 7 张坐骑牌（赤兔为红色装备牌）
        General* wusheng = findGeneral(predWusheng);
        vr.check(wusheng != NULL, "wusheng general exists");
        if (wusheng != NULL) {
            g.p1->setGeneral(wusheng);
            g.p1->isAI = true;
            g.p2->isAI = true;
            // (a) 赤兔（红色进攻马）当【杀】：武器保留，对 p2 造成伤害
            Card redMount = takeCardMatching(g, [](const Card& c) { return c.type == CARD_CHITU; });
            Card weapon = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QILIN; });
            vr.check(redMount.uid > 0 && weapon.uid > 0, "wusheng equip setup cards found");
            g.p1->weapon = weapon;
            g.p1->offMount = redMount;
            std::vector<int> conv = g.collectConvertSha(g.p1);
            int mountR = -1;
            for (size_t i = 0; i < conv.size(); ++i) {
                Card tmp;
                if (g.ownCardAt(g.p1, conv[i], tmp) && samePhysicalCard(tmp, redMount)) mountR = conv[i];
            }
            vr.check(mountR >= (int)g.p1->handCards.size(), "wusheng: red mount listed as convertible Sha");
            int hp2 = g.p2->hp;
            {
                ScopedCoutCapture cap;
                g.useShaWithCard(g.p1, g.p2, mountR, "武圣");
            }
            vr.check(g.p2->hp == hp2 - 1, "wusheng equip: red mount as Sha deals damage");
            vr.check(!g.p1->offMount.has_value(), "wusheng equip: mount consumed");
            vr.check(g.p1->weapon.has_value(), "wusheng equip: weapon retained when using mount");
            vr.check(discardHas(g, redMount), "wusheng equip: mount in discard");
            string err;
            vr.check(g.validateInvariants(&err), "wusheng equip invariants: " + err);
        }
        Game g2(0x50A);
        General* wusheng2 = findGeneral(predWusheng);
        if (wusheng2 != NULL) {
            g2.p1->setGeneral(wusheng2);
            g2.p1->isAI = true;
            g2.p2->isAI = true;
            // (b) 用【朱雀羽扇】本身当【杀】：离场后不再能把此杀转成火杀，被【藤甲】挡下
            Card zhuque = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_ZHUQUE; });
            Card tengjia = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_TENGJIA; });
            vr.check(zhuque.uid > 0 && tengjia.uid > 0, "zhuque/tengjia setup found");
            g2.p1->weapon = zhuque;
            g2.p2->armor = tengjia;
            int hp2 = g2.p2->hp;
            int r = g2.equipZoneIndex(g2.p1, 0);
            {
                ScopedCoutCapture cap;
                g2.useShaWithCard(g2.p1, g2.p2, r, "武圣");
            }
            vr.check(g2.p2->hp == hp2, "wusheng: using Zhuque itself as Sha cannot convert to fire; Tengjia blocks");
            vr.check(!g2.p1->weapon.has_value(), "wusheng: Zhuque consumed as Sha");
            vr.check(discardHas(g2, zhuque), "wusheng: Zhuque in discard");
            string err;
            vr.check(g2.validateInvariants(&err), "wusheng Zhuque invariants: " + err);
        }
        // (c) 响应【杀】打出（如南蛮入侵/决斗）与【借刀杀人】：只有装备区红牌时也能出杀
        Game g3(0x50B);
        General* wusheng3 = findGeneral(predWusheng);
        if (wusheng3 != NULL) {
            g3.p1->setGeneral(wusheng3);
            g3.p1->isAI = true;
            g3.p2->isAI = true;
            Card redWeapon = takeCardMatching(g3, [](const Card& c) { return c.type == CARD_FANGTIAN; });
            vr.check(redWeapon.uid > 0, "fangtian found for respond test");
            g3.p1->weapon = redWeapon;
            {
                ScopedCoutCapture cap;
                g3.p1->respondOnce(CARD_SHA);
            }
            vr.check(!g3.p1->weapon.has_value(), "wusheng response: equipment card used as Sha");
            vr.check(discardHas(g3, redWeapon), "wusheng response: card entered discard");
            string err;
            vr.check(g3.validateInvariants(&err), "wusheng respond invariants: " + err);
        }
        Game g4(0x50C);
        g4.initDeck(true); // 需要红色坐骑（赤兔）
        General* wusheng4 = findGeneral(predWusheng);
        if (wusheng4 != NULL) {
            g4.p1->setGeneral(wusheng4);
            g4.p1->isAI = true;
            g4.p2->isAI = true;
            Card redMount = takeCardMatching(g4, [](const Card& c) { return c.type == CARD_CHITU; });
            vr.check(redMount.uid > 0, "chitu found for jiedao test");
            g4.p1->offMount = redMount;
            vr.check(g4.hasShaForJiedao(g4.p1, g4.p2), "jiedao: Wusheng equipment counts as available Sha");
            int hp2 = g4.p2->hp;
            {
                ScopedCoutCapture cap;
                g4.useShaByJiedao(g4.p1, g4.p2);
            }
            vr.check(g4.p2->hp == hp2 - 1, "jiedao: Wusheng equipment Sha resolves");
            vr.check(!g4.p1->offMount.has_value(), "jiedao: red mount consumed");
            string err;
            vr.check(g4.validateInvariants(&err), "jiedao wusheng invariants: " + err);
        }
    }
    { // 【流离】弃置武器时按“弃置后”的攻击范围计算可转移目标（官方 FAQ）
        Game g(0x50D);
        g.setMode(ModeRegistry::get(2));
        {
            ScopedCoutCapture cap;
            g.setupTeamSeats();
        }
        General* daqiao = findGeneral(predLiuli);
        vr.check(daqiao != NULL, "liuli general exists");
        if (daqiao != NULL) {
            g.p1->isAI = true;
            g.p2->setGeneral(daqiao); // seat 2 (team 1)
            g.p2->isAI = true;
            Card longWeapon = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QINGLONG_DAO; });
            vr.check(longWeapon.uid > 0, "range-3 weapon found");
            g.p2->weapon = longWeapon; // 攻击范围 3
            Player* p3 = g.seatAt(2);  // seat 3, team 1 ally, distance 1
            Player* p4 = g.seatAt(3);  // seat 4, team 0 enemy, distance 2
            vr.check(p3 != NULL && p4 != NULL, "team seats present");
            int hp2 = g.p2->hp, hp4 = p4->hp;
            {
                ScopedCoutCapture cap;
                g.shaStrike(g.p1, g.p2, 1, false, ELEM_NONE, NULL);
            }
            vr.check(g.p2->hp == hp2 - 1,
                     "liuli weapon-only: cannot transfer to out-of-range enemy after discarding weapon");
            vr.check(p4->hp == hp4 && g.p2->weapon.has_value(), "liuli weapon-only: weapon kept, enemy untouched");
            string err;
            vr.check(g.validateInvariants(&err), "liuli weapon-only invariants: " + err);
        }
        Game g2(0x50E);
        g2.setMode(ModeRegistry::get(2));
        {
            ScopedCoutCapture cap;
            g2.setupTeamSeats();
        }
        General* daqiao2 = findGeneral(predLiuli);
        if (daqiao2 != NULL) {
            g2.p1->isAI = true;
            g2.p2->setGeneral(daqiao2);
            g2.p2->isAI = true;
            Card longWeapon = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_QINGLONG_DAO; });
            Card cheapCard = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_GUOHECHAIQIAO; });
            vr.check(longWeapon.uid > 0 && cheapCard.uid > 0, "liuli test cards found");
            g2.p2->weapon = longWeapon;
            g2.p2->gainCard(cheapCard, true);
            Player* p4 = g2.seatAt(3);
            int hp2 = g2.p2->hp, hp4 = p4->hp;
            {
                ScopedCoutCapture cap;
                g2.shaStrike(g2.p1, g2.p2, 1, false, ELEM_NONE, NULL);
            }
            vr.check(g2.p2->hp == hp2, "liuli with hand card: Da Qiao unharmed");
            vr.check(p4->hp == hp4 - 1, "liuli with hand card: Sha transferred to enemy within range 3");
            vr.check(g2.p2->weapon.has_value(), "liuli with hand card: weapon kept");
            vr.check(g2.p2->handCards.empty(), "liuli with hand card: hand card discarded as cost");
            vr.check(discardHas(g2, cheapCard), "liuli: discarded hand card in discard");
            string err;
            vr.check(g2.validateInvariants(&err), "liuli hand-discard invariants: " + err);
        }
    }
    { // 快照保留：国色虚拟延时锦囊（虚拟牌名/实体牌型）、明牌记忆（牌主指针）、横置、装备/体力
        Game g(0x50F);
        General* gs = findGeneral(predGuose);
        vr.check(gs != NULL, "guose general exists for snapshot test");
        if (gs != NULL) {
            g.p1->setGeneral(gs);
            Card diamondEquip = takeCardMatching(g, [](const Card& c) {
                return isEquipCard(c.type) && c.suit == SUIT_DIAMOND;
            });
            Card tao = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
            vr.check(diamondEquip.uid > 0 && tao.uid > 0, "snapshot setup cards found");
            g.p1->weapon = diamondEquip;
            g.p1->chained = true;
            g.p2->chained = true;
            g.p2->gainCard(tao, true);
            g.noteKnownCard(g.p1, g.p2, tao);
            {
                ScopedCoutCapture cap;
                g.useGuoseAsLebu(g.p1, g.p2, g.equipZoneIndex(g.p1, 0));
            }
            vr.check(g.p2->judgeArea.size() == 1, "snapshot setup: virtual Indulgence in judge area");
            if (g.p2->judgeArea.size() == 1) {
                vr.check(g.p2->judgeArea[0].type == CARD_LEBUSISHU && g.p2->judgeArea[0].name == "乐不思蜀",
                         "virtual Indulgence keeps virtual name");
                vr.check(physicalTypeOf(g.p2->judgeArea[0]) == diamondEquip.type,
                         "virtual Indulgence keeps physical type");
            }
            std::string snap = g.saveSnapshot();
            Game g2(0);
            std::string err;
            vr.check(g2.loadSnapshot(snap, &err), "snapshot complex state loads: " + err);
            vr.check(g2.saveSnapshot() == snap, "snapshot complex state round-trip stable");
            vr.check(g2.p1->chained && g2.p2->chained, "snapshot restores chained flags");
            vr.check(g2.p1->general == gs, "snapshot restores general pointer");
            vr.check(g2.p2->judgeArea.size() == 1 && g2.p2->judgeArea[0].type == CARD_LEBUSISHU
                     && physicalTypeOf(g2.p2->judgeArea[0]) == diamondEquip.type,
                     "snapshot restores virtual Indulgence");
            vr.check(g2.p2->handCards.size() == 1 && samePhysicalCard(g2.p2->handCards[0], tao),
                     "snapshot restores hand card");
            vr.check(g2.p1->knownOppHand.size() == 1 && g2.p1->knownOppOwner.size() == 1
                     && g2.p1->knownOppOwner[0] == g2.p2 && samePhysicalCard(g2.p1->knownOppHand[0], tao),
                     "snapshot restores known-card memory with owner pointer");
            string verr;
            vr.check(g2.validateInvariants(&verr), "snapshot complex state invariants: " + verr);
        }
    }
    { // 【铁索连环】+【藤甲】：火焰伤害 +1 后按“实际受到伤害值”传导给其他横置角色，随后双方重置
        Game g(0x510);
        g.initDeck(true);
        g.p1->isAI = true;
        g.p2->isAI = true;
        Card tengjia = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TENGJIA; });
        vr.check(tengjia.uid > 0, "tengjia card found");
        g.p2->armor = tengjia;
        g.p1->chained = true;
        g.p2->chained = true;
        g.p1->hp = 5; g.p1->maxHp = 5;
        g.p2->hp = 5; g.p2->maxHp = 5;
        {
            ScopedCoutCapture cap;
            g.shaStrike(g.p1, g.p2, 1, false, ELEM_FIRE, NULL);
        }
        vr.check(g.p2->hp == 3, "chain+Tengjia: fire Sha deals 1+1=2 to target");
        vr.check(g.p1->hp == 3, "chain: target's 2 fire damage propagates to chained source");
        vr.check(!g.p1->chained && !g.p2->chained, "chain: both chained players reset after propagation");
        vr.check(!g.chainLock, "chain: propagation lock restored");
        string err;
        vr.check(g.validateInvariants(&err), "chain+Tengjia invariants: " + err);
    }
    { // 伤害来源为自身（火攻自己 / 连环自伤）时【刚烈】【反馈】不发动，避免自我递归
        Game g(0x511);
        General* gl = findGeneral(predGanglie);
        vr.check(gl != NULL, "ganglie general exists");
        if (gl != NULL) {
            g.p1->setGeneral(gl);
            g.p1->isAI = true;
            g.p2->isAI = true;
            int hp1 = g.p1->hp;
            size_t discardBefore = g.discardPile.size();
            {
                ScopedCoutCapture cap;
                DamageSourceGuard dsg(&g, g.p1);
                g.p1->takeDamage(1);
                std::string out = cap.text();
                vr.check(out.find("刚烈") == std::string::npos, "self-source damage does not trigger Ganglie");
            }
            vr.check(g.p1->hp == hp1 - 1, "self-source Ganglie guard: exactly 1 damage taken");
            vr.check(g.discardPile.size() == discardBefore, "self-source Ganglie guard: no judge card flipped");
            string err;
            vr.check(g.validateInvariants(&err), "self-source Ganglie invariants: " + err);
        }
        Game g2(0x512);
        General* fk = findGeneral(predFankui);
        vr.check(fk != NULL, "fankui general exists");
        if (fk != NULL) {
            g2.p1->setGeneral(fk);
            g2.p1->isAI = true;
            g2.p2->isAI = true;
            Card c = takeCardMatching(g2, [](const Card& x) { return x.type == CARD_TAO; });
            vr.check(c.uid > 0, "fankui setup card found");
            g2.p1->gainCard(c, true);
            int hp1 = g2.p1->hp;
            {
                ScopedCoutCapture cap;
                DamageSourceGuard dsg(&g2, g2.p1);
                g2.p1->takeDamage(1);
                std::string out = cap.text();
                vr.check(out.find("反馈") == std::string::npos, "self-source damage does not trigger Fankui");
            }
            vr.check(g2.p1->hp == hp1 - 1, "self-source Fankui guard: exactly 1 damage taken");
            vr.check(g2.p1->handCards.size() == 1, "self-source Fankui guard: own card not stolen");
            string err;
            vr.check(g2.validateInvariants(&err), "self-source Fankui invariants: " + err);
        }
    }
    { // AI 装备区评估：制衡换掉较弱装备 / 奇袭用黑装备当拆 / 国色用方块装备当乐（无手牌时）
        // (a) 孙权【制衡】：装备寒冰剑、手牌麒麟弓 → 弃置较弱武器并摸一张
        Game g(0x513);
        General* sq = findGeneral(predZhiheng);
        vr.check(sq != NULL, "zhiheng general exists (ai equip test)");
        if (sq != NULL) {
            g.p1->setGeneral(sq);
            g.p1->isAI = true;
            g.p2->isAI = true;
            Card weakW = takeCardMatching(g, [](const Card& c) { return c.type == CARD_HANBING_JIAN; });
            Card strongW = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QILIN; });
            vr.check(weakW.uid > 0 && strongW.uid > 0, "zhiheng equip test cards found");
            g.p1->weapon = weakW;
            g.p1->gainCard(strongW, true);
            int r = g.equipZoneIndex(g.p1, 0);
            std::vector<int> picks = g.aiPickZhihengCards(g.p1, g.p2);
            bool pickedOldWeapon = false, pickedNewWeaponInHand = false;
            for (size_t i = 0; i < picks.size(); ++i) {
                if (picks[i] == r) pickedOldWeapon = true;
                if (picks[i] == 0 && g.p1->handCards[0].type == CARD_QILIN) pickedNewWeaponInHand = true;
            }
            vr.check(pickedOldWeapon, "zhiheng AI: discards weaker equipped weapon when hand has better one");
            vr.check(!pickedNewWeaponInHand, "zhiheng AI: keeps the better weapon in hand");
            int handBefore = (int)g.p1->handCards.size();
            {
                ScopedCoutCapture cap;
                g.useZhihengSkill(g.p1);
            }
            vr.check(!g.p1->weapon.has_value(), "zhiheng AI: weak weapon discarded");
            vr.check(discardHas(g, weakW), "zhiheng AI: weak weapon in discard");
            (void)handBefore;
            vr.check(g.p1->handCards.size() == 2 && g.p1->handCards[0].type == CARD_QILIN,
                     "zhiheng AI: keeps stronger weapon and draws one card");
            string err;
            vr.check(g.validateInvariants(&err), "zhiheng AI equip invariants: " + err);
        }
        // (b) 甘宁【奇袭】：只有黑色装备也能拆牌（青釭剑黑桃）
        Game g2(0x514);
        General* qx = findGeneral(predQixi);
        vr.check(qx != NULL, "qixi general exists (ai equip test)");
        if (qx != NULL) {
            g2.p1->setGeneral(qx);
            g2.p1->isAI = true;
            g2.p2->isAI = true;
            Card blackWeapon = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_QINGGANG; });
            Card victimCard = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_TAO; });
            vr.check(blackWeapon.uid > 0 && victimCard.uid > 0, "qixi equip test cards found");
            g2.p1->weapon = blackWeapon;
            g2.p2->gainCard(victimCard, true);
            int r = g2.aiPickQixiCard(g2.p1, g2.p2, false);
            vr.check(r == g2.equipZoneIndex(g2.p1, 0), "qixi AI: picks black equipment when no hand card is cheaper");
            {
                ScopedCoutCapture cap;
                g2.useQixiAsGuohe(g2.p1, g2.p2, r);
            }
            vr.check(!g2.p1->weapon.has_value(), "qixi AI: black weapon consumed");
            vr.check(g2.p2->handCards.empty(), "qixi AI: target card dismantled");
            vr.check(discardHas(g2, blackWeapon) && discardHas(g2, victimCard),
                     "qixi AI: weapon and dismantled card in discard");
            string err;
            vr.check(g2.validateInvariants(&err), "qixi AI equip invariants: " + err);
        }
        // (c) 大乔【国色】：没有手牌时用方块装备当乐不思蜀
        Game g3(0x515);
        General* gs = findGeneral(predGuose);
        vr.check(gs != NULL, "guose general exists (ai equip test)");
        if (gs != NULL) {
            g3.p1->setGeneral(gs);
            g3.p1->isAI = true;
            g3.p2->isAI = true;
            Card diamondWeapon = takeCardMatching(g3, [](const Card& c) { return c.type == CARD_FANGTIAN; });
            Card victimCard = takeCardMatching(g3, [](const Card& c) { return c.type == CARD_TAO; });
            vr.check(diamondWeapon.uid > 0 && victimCard.uid > 0, "guose equip test cards found");
            g3.p1->weapon = diamondWeapon;
            g3.p2->gainCard(victimCard, true);
            int r = g3.aiPickGuoseCard(g3.p1, g3.p2, false);
            vr.check(r == g3.equipZoneIndex(g3.p1, 0), "guose AI: falls back to diamond equipment when no hand card");
            {
                ScopedCoutCapture cap;
                g3.useGuoseAsLebu(g3.p1, g3.p2, r);
            }
            vr.check(!g3.p1->weapon.has_value(), "guose AI: diamond weapon consumed");
            vr.check(g3.p2->judgeArea.size() == 1 && g3.p2->judgeArea[0].type == CARD_LEBUSISHU
                     && physicalTypeOf(g3.p2->judgeArea[0]) == CARD_FANGTIAN,
                     "guose AI: virtual Indulgence in judge area keeps physical type");
            string err;
            vr.check(g3.validateInvariants(&err), "guose AI equip invariants: " + err);
        }
    }
    { // 脚本输入录制/回放 + delta-debug 自动缩小
        for (int m = 0; m < ModeRegistry::count(); ++m) {
            uint64_t seed = deriveSeed(0x5EED1234ULL, (uint64_t)(m + 1));
            std::vector<InputAction> acts;
            string t1, e1, t2, e2;
            bool ok1 = runGameCaptured(seed, m, true, t1, e1, &acts);
            std::string tag = std::string(modeKey(m));
            vr.check(ok1, "recorded scripted run ok (" + tag + "): " + e1);
            vr.check(!acts.empty(), "recorded actions non-empty (" + tag + ") size=" + std::to_string(acts.size()));
            bool ok2 = replayActions(seed, m, acts, t2, e2);
            vr.check(ok2, "replay recorded actions ok (" + tag + "): " + e2);
            vr.check(t2 == t1, "replay recorded actions reproduces transcript byte-for-byte (" + tag + ")");
        }
        // 合成谓词：序列须同时包含 token "z" 与 choice 5；ddmin 应恰好缩到 2 条
        std::vector<InputAction> big;
        for (int i = 0; i < 40; ++i) big.push_back(InputAction{0, (i % 3 == 0 ? 0 : 1), ""});
        big[17] = InputAction{1, 0, "z"};
        big[29] = InputAction{0, 5, ""};
        auto fails = [](const std::vector<InputAction>& v) -> bool {
            bool hasZ = false, has5 = false;
            for (size_t i = 0; i < v.size(); ++i) {
                if (v[i].kind == 1 && v[i].token == "z") hasZ = true;
                if (v[i].kind == 0 && v[i].choice == 5) has5 = true;
            }
            return hasZ && has5;
        };
        vr.check(fails(big), "shrink predicate holds for original action list");
        std::vector<InputAction> minimal = shrinkActions(big, fails);
        vr.check(minimal.size() == 2 && fails(minimal),
                 "shrinkActions: delta-debug reduces to 2 essential actions (size=" + std::to_string(minimal.size()) + ")");
        bool keptZ = false, kept5 = false;
        for (size_t i = 0; i < minimal.size(); ++i) {
            if (minimal[i].kind == 1 && minimal[i].token == "z") keptZ = true;
            if (minimal[i].kind == 0 && minimal[i].choice == 5) kept5 = true;
        }
        vr.check(keptZ && kept5, "shrinkActions: preserves exactly the triggering actions");
    }
    { // 身份局：5 人 / 8 人身份分配、同阵营判定、多人群体锦囊与结算
        // (a) 5 人身份局座位/身份/体力上限
        Game g(0x520);
        g.modePreset = true;
        g.setMode(ModeRegistry::get(3));
        {
            ScopedCoutCapture cap;
            g.setupIdentitySeats();
            g.assignIdentities(5, 1);
        }
        vr.check(g.seatCount() == 5, "identity5: 5 seats created");
        vr.check(g.p1->isLord && g.p1->identity == ID_LORD, "identity5: seat 1 is lord");
        vr.check(g.p1->maxHp == g.p1->general->maxHp() + 1, "identity5: lord maxHp +1");
        int cntLord = 0, cntLoyal = 0, cntRebel = 0, cntRene = 0;
        for (int i = 0; i < g.seatCount(); ++i) {
            Player* p = g.seatAt(i);
            if (p == NULL) continue;
            if (p->identity == ID_LORD) cntLord++;
            else if (p->identity == ID_LOYALIST) cntLoyal++;
            else if (p->identity == ID_REBEL) cntRebel++;
            else if (p->identity == ID_RENEGADE) cntRene++;
        }
        vr.check(cntLord == 1 && cntLoyal == 1 && cntRebel == 2 && cntRene == 1,
                 "identity5: 1 lord, 1 loyalist, 2 rebels, 1 renegade");
        vr.check(g.identityWinner() == IDW_NONE, "identity5: game not over at start");
        // 5 人身份同阵营关系
        Player* loyal = NULL; Player* rebel1 = NULL; Player* rebel2 = NULL; Player* rene = NULL;
        for (int i = 0; i < g.seatCount(); ++i) {
            Player* p = g.seatAt(i);
            if (p->identity == ID_LOYALIST) loyal = p;
            else if (p->identity == ID_REBEL) { if (!rebel1) rebel1 = p; else rebel2 = p; }
            else if (p->identity == ID_RENEGADE) rene = p;
        }
        vr.check(loyal != NULL && rebel1 != NULL && rebel2 != NULL && rene != NULL, "identity5: roles found");
        if (loyal && rebel1 && rebel2 && rene) {
            vr.check(g.sameTeam(g.p1, loyal), "identity: lord and loyalist same side");
            vr.check(!g.sameTeam(g.p1, rebel1), "identity: lord and rebel enemies");
            vr.check(g.sameTeam(rebel1, rebel2), "identity: rebels same side");
            vr.check(!g.sameTeam(rene, g.p1) && !g.sameTeam(rene, rebel1) && !g.sameTeam(loyal, rene),
                     "identity: renegade is alone");
        }
        string ierr;
        vr.check(g.validateInvariants(&ierr), "identity5 setup invariants: " + ierr);
        // (b) 身份局群体锦囊命中除使用者外全部角色
        for (int i = 0; i < g.seatCount(); ++i) { Player* p = g.seatAt(i); if (p) p->isAI = true; }
        g.p1->handCards.clear();
        Card nm = takeCardMatching(g, [](const Card& c) { return c.type == CARD_NANMANRUQIN; });
        vr.check(nm.uid > 0, "identity5: Nanman card found");
        g.p1->gainCard(nm, true);
        int hpBefore[5];
        for (int i = 0; i < 5; ++i) hpBefore[i] = g.seatAt(i)->hp;
        {
            ScopedCoutCapture cap;
            g.useNanman(g.p1, g.seatAt(1));
        }
        for (int i = 1; i < 5; ++i) {
            vr.check(g.seatAt(i)->hp == hpBefore[i] - 1,
                     "identity5 Nanman hits seat " + std::to_string(i + 1));
        }
        vr.check(g.p1->hp == hpBefore[0], "identity5 Nanman does not hit user");
        vr.check(g.validateInvariants(&ierr), "identity5 Nanman invariants: " + ierr);
        // (c) 身份局桃园结义回复所有存活角色
        for (int i = 0; i < g.seatCount(); ++i) {
            Player* p = g.seatAt(i);
            if (p == NULL || p->isDead) continue;
            p->hp = p->maxHp - 1;
        }
        Card ty = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAOYUAN; });
        vr.check(ty.uid > 0, "identity5: Taoyuan card found");
        g.p1->gainCard(ty, true);
        {
            ScopedCoutCapture cap;
            g.useTaoyuan(g.p1, g.seatAt(1));
        }
        for (int i = 0; i < g.seatCount(); ++i) {
            Player* p = g.seatAt(i);
            if (p != NULL && !p->isDead) vr.check(p->hp == p->maxHp, "identity5 Taoyuan heals seat " + std::to_string(i + 1));
        }
        vr.check(g.validateInvariants(&ierr), "identity5 Taoyuan invariants: " + ierr);
    }
    { // 身份局胜负判定口径（主公存活清场 / 主公阵亡 / 仅剩内奸 / 同归于尽）
        Game g(0x525);
        g.setMode(ModeRegistry::get(3));
        {
            ScopedCoutCapture cap;
            g.setupIdentitySeats();
            g.assignIdentities(5, 1);
        }
        Player* rebel = NULL; Player* rene = NULL;
        for (int i = 0; i < g.seatCount(); ++i) {
            Player* p = g.seatAt(i);
            if (p == NULL) continue;
            if (p->identity == ID_REBEL && rebel == NULL) rebel = p;
            if (p->identity == ID_RENEGADE) rene = p;
        }
        vr.check(rebel != NULL && rene != NULL, "identityWinner setup roles found");
        // 主公存活、反贼与内奸全部阵亡 → 主公+忠臣胜
        for (int i = 0; i < g.seatCount(); ++i) {
            Player* p = g.seatAt(i);
            if (p == NULL) continue;
            if (p->identity == ID_REBEL || p->identity == ID_RENEGADE) p->isDead = true;
        }
        vr.check(g.identityWinner() == IDW_LORD_SIDE, "identityWinner: lord side wins when rebels and renegade dead");
        // 主公阵亡且场上仅剩内奸 → 内奸胜
        g.p1->isDead = true;
        for (int i = 0; i < g.seatCount(); ++i) {
            Player* p = g.seatAt(i);
            if (p == NULL) continue;
            p->isDead = (p != rene);
        }
        vr.check(g.identityWinner() == IDW_RENEGADE, "identityWinner: renegade wins when sole survivor");
        // 主公阵亡且另有存活者 → 反贼胜
        Player* other = NULL;
        for (int i = 0; i < g.seatCount(); ++i) {
            Player* p = g.seatAt(i);
            if (p != NULL && p != rene && p != g.p1) { other = p; break; }
        }
        vr.check(other != NULL, "identityWinner: another player found");
        if (other != NULL) other->isDead = false;
        vr.check(g.identityWinner() == IDW_REBELS, "identityWinner: rebels win when lord dead with others alive");
        // 全员阵亡 → 平局
        for (int i = 0; i < g.seatCount(); ++i) { Player* p = g.seatAt(i); if (p) p->isDead = true; }
        vr.check(g.identityWinner() == IDW_NONE, "identityWinner: all dead is a draw");
    }
    { // 身份局 5 人 / 8 人全 AI 对局能完整结算（多种子）
        for (int mi = 3; mi <= 4; ++mi) {
            for (int k = 0; k < 3; ++k) {
                uint64_t seed = deriveSeed(0x1DEA2026ULL, (uint64_t)(mi * 10 + k + 1));
                string t, e;
                bool ok = runGameCaptured(seed, mi, false, t, e);
                string tag = std::string(modeKey(mi)) + "#" + std::to_string(k);
                vr.check(ok, "identity full game ok (" + tag + "): " + e);
                vr.check(t.find("本 局 结 算") != std::string::npos, "identity full game reaches settlement (" + tag + ")");
            }
        }
    }
    { // 【方天画戟】：最后一张手牌【杀】可额外指定至多 2 名目标；非最后手牌不触发
        // (a) 最后一张手牌【杀】：共 3 名角色各受 1 点伤害
        Game g(0x523);
        g.setMode(ModeRegistry::get(3));
        {
            ScopedCoutCapture cap;
            g.setupIdentitySeats();
            g.assignIdentities(5, 1);
        }
        for (int i = 0; i < g.seatCount(); ++i) { Player* p = g.seatAt(i); if (p) p->isAI = true; }
        Card ft = takeCardMatching(g, [](const Card& c) { return c.type == CARD_FANGTIAN; });
        Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
        vr.check(ft.uid > 0 && sha.uid > 0, "fangtian setup cards found");
        g.p1->weapon = ft;
        g.p1->gainCard(sha, true); // 唯一手牌
        int hpBefore[5];
        for (int i = 0; i < 5; ++i) hpBefore[i] = g.seatAt(i)->hp;
        {
            ScopedCoutCapture cap;
            g.useSha(g.p1, g.seatAt(1));
        }
        int damaged = 0;
        for (int i = 1; i < 5; ++i) if (g.seatAt(i)->hp == hpBefore[i] - 1) ++damaged;
        vr.check(g.seatAt(1)->hp == hpBefore[1] - 1, "fangtian: primary target damaged");
        vr.check(damaged == 3, "fangtian: last-hand Sha hits primary + 2 extra targets (damaged=" + std::to_string(damaged) + ")");
        vr.check(g.p1->hp == hpBefore[0], "fangtian: user unharmed");
        vr.check(g.p1->handCards.empty(), "fangtian: last hand card consumed");
        vr.check(discardHas(g, sha), "fangtian: Sha in discard");
        vr.check(g.p1->weapon.has_value() && g.p1->weaponType() == CARD_FANGTIAN, "fangtian: weapon still equipped");
        string err;
        vr.check(g.validateInvariants(&err), "fangtian multi-target invariants: " + err);
        // (b) 手牌还有第二张时：不触发额外目标，只命中主目标
        Game g2(0x524);
        g2.setMode(ModeRegistry::get(3));
        {
            ScopedCoutCapture cap;
            g2.setupIdentitySeats();
            g2.assignIdentities(5, 1);
        }
        for (int i = 0; i < g2.seatCount(); ++i) { Player* p = g2.seatAt(i); if (p) p->isAI = true; }
        Card ft2 = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_FANGTIAN; });
        Card sha2 = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_SHA; });
        Card extra = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_TAO; });
        vr.check(ft2.uid > 0 && sha2.uid > 0 && extra.uid > 0, "fangtian non-last setup cards found");
        g2.p1->weapon = ft2;
        g2.p1->gainCard(sha2, true);
        g2.p1->gainCard(extra, true); // 还有第二张手牌
        int hp2Before[5];
        for (int i = 0; i < 5; ++i) hp2Before[i] = g2.seatAt(i)->hp;
        {
            ScopedCoutCapture cap;
            g2.useSha(g2.p1, g2.seatAt(1));
        }
        int damaged2 = 0;
        for (int i = 1; i < 5; ++i) if (g2.seatAt(i)->hp == hp2Before[i] - 1) ++damaged2;
        vr.check(damaged2 == 1, "fangtian: non-last-hand Sha hits only primary target");
        vr.check(g2.p1->handCards.size() == 1 && g2.p1->handCards[0].type == CARD_TAO,
                 "fangtian: remaining hand card kept");
        vr.check(g2.validateInvariants(&err), "fangtian non-last invariants: " + err);
    }
    { // 周瑜：英姿 / 反间（注册表 + 标准池 + AI/玩家分支 + 快照状态 + 边界）
        // (a) 注册表与标将池
        General* zy = findGeneral(predFanjian);
        vr.check(zy != NULL, "Zhou Yu exists in registry");
        if (zy != NULL) {
            vr.check(zy == findGeneral(predYingzi), "Zhou Yu owns both Yingzi and Fanjian");
            vr.check(zy->inStandardPool(), "Zhou Yu is in standard general pool");
            vr.check(GeneralPoolRegistry::standard()->size() == GeneralRegistry::count() - 1,
                     "standard pool contains all named generals (None excluded)");
            vr.check(zy->name() == "周瑜" && zy->maxHp() == 3 && zy->faction() == 3,
                     "Zhou Yu metadata (name/hp/faction)");
            vr.check(zy->activeSkillKey() == "f" && zy->activeSkillName() == "反间",
                     "Zhou Yu active skill key/name");
        }
        // (b) 英姿：AI 摸牌阶段额外摸 1 张
        {
            Game g(0x530);
            General* zy2 = findGeneral(predYingzi);
            vr.check(zy2 != NULL, "Yingzi general exists");
            if (zy2 != NULL) {
                g.p1->setGeneral(zy2);
                g.p1->isAI = true;
                g.p2->isAI = true;
                g.p1->handCards.clear();
                size_t drawnBefore = g.drawPile.size();
                {
                    ScopedCoutCapture cap;
                    bool took = zy2->onDrawPhase(g.p1, g.p2);
                    vr.check(took, "Yingzi: onDrawPhase takes over draw phase");
                    vr.check(cap.text().find("英姿") != std::string::npos, "Yingzi: AI decision logged");
                }
                vr.check(g.p1->handCards.size() == 3 && g.p1->totalDrawn == 3,
                         "Yingzi: draws 3 cards instead of 2");
                vr.check(g.drawPile.size() == drawnBefore - 3, "Yingzi: draw pile decreased by 3");
                string err;
                vr.check(g.validateInvariants(&err), "Yingzi invariants: " + err);
            }
        }
        // (c) 反间（AI，v1.2.8 非透视）：目标只按公开牌堆花色分布估算（梅花最多 → 选梅花），
        // 周瑜给出保留价值最低的黑桃杀 → 花色不吻合造成 1 点伤害
        {
            Game g(0x531);
            General* zy3 = findGeneral(predFanjian);
            vr.check(zy3 != NULL, "Fanjian general exists");
            if (zy3 != NULL) {
                g.p1->setGeneral(zy3);
                g.p1->isAI = true;
                g.p2->isAI = true;
                g.p1->handCards.clear();
                g.p2->handCards.clear();
                Card spade = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_SHA; });
                Card heart = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART && c.type == CARD_TAO; });
                vr.check(spade.uid > 0 && heart.uid > 0, "Fanjian AI setup cards found");
                g.p1->gainCard(spade, true);
                g.p1->gainCard(heart, true);
                int hp2 = g.p2->hp;
                bool used = false;
                string out;
                {
                    ScopedCoutCapture cap;
                    used = g.useFanjianSkill(g.p1);
                    out = cap.text();
                }
                vr.check(used, "Fanjian AI: skill used");
                vr.check(out.find("AI 决策(反间)") != std::string::npos, "Fanjian AI: decision logged");
                vr.check(out.find("花色不吻合") != std::string::npos, "Fanjian AI: mismatch damage logged");
                vr.check(out.find("花色（梅花）") != std::string::npos,
                         "Fanjian AI: non-omniscient target guesses majority deck suit (club)");
                vr.check(g.p2->hp == hp2 - 1, "Fanjian AI: target takes 1 damage on suit mismatch");
                vr.check(g.p1->fanjianUsed, "Fanjian: usage flag set");
                vr.check(g.p1->handCards.size() == 1 && samePhysicalCard(g.p1->handCards[0], heart),
                         "Fanjian AI: gives lowest-value off-suit card (spade Sha), keeps heart Tao");
                vr.check(g.p2->handCards.size() == 1 && samePhysicalCard(g.p2->handCards[0], spade),
                         "Fanjian AI: target gains and reveals the given card");
                vr.check(g.p1->knownOppHand.size() == 1 && g.p1->knownOppOwner.size() == 1
                         && g.p1->knownOppOwner[0] == g.p2 && samePhysicalCard(g.p1->knownOppHand[0], spade),
                         "Fanjian: source remembers revealed card in target hand");
                {
                    ScopedCoutCapture cap;
                    vr.check(!g.useFanjianSkill(g.p1), "Fanjian: cannot use twice in a turn");
                }
                g.p1->fanjianUsed = false; // 模拟下回合重置
                string err;
                vr.check(g.validateInvariants(&err), "Fanjian AI invariants: " + err);
                g.p1->fanjianUsed = true;
                std::string snap = g.saveSnapshot();
                Game g2(0);
                vr.check(g2.loadSnapshot(snap, &err), "Fanjian snapshot loads: " + err);
                vr.check(g2.p1->fanjianUsed, "Fanjian snapshot restores fanjianUsed");
                vr.check(g2.saveSnapshot() == snap, "Fanjian snapshot round-trip stable");
                vr.check(g2.p1->knownOppHand.size() == 1 && g2.p1->knownOppOwner.size() == 1
                         && g2.p1->knownOppOwner[0] == g2.p2, "Fanjian snapshot restores reveal memory");
            }
        }
        // (d) 反间（玩家驱动，v1.2.8 非透视）：AI 目标按公开分布选梅花，玩家交出梅花杀 → 花色吻合不造成伤害；
        // 另起一局改交红桃桃 → 花色不吻合造成 1 点伤害
        {
            General* zy4 = findGeneral(predFanjian);
            vr.check(zy4 != NULL, "Fanjian general exists (player path)");
            if (zy4 != NULL) {
                Game g(0x532);
                g.p1->setGeneral(zy4);
                g.p1->isAI = false;
                g.p2->isAI = true;
                g.p1->handCards.clear();
                g.p2->handCards.clear();
                Card club = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_CLUB && c.type == CARD_SHA; });
                Card heart = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART && c.type == CARD_TAO; });
                vr.check(club.uid > 0 && heart.uid > 0, "Fanjian player setup cards found");
                g.p1->gainCard(club, true);
                g.p1->gainCard(heart, true);
                int hp2 = g.p2->hp, hp1 = g.p1->hp;
                std::vector<InputAction> acts;
                acts.push_back(InputAction{0, 1, ""}); // 目标：p2
                acts.push_back(InputAction{0, 1, ""}); // 交出第 1 张手牌（梅花杀）
                ReplayInput in(acts);
                ScopedConsoleInput inputGuard(&in);
                bool used = false;
                string out;
                {
                    ScopedCoutCapture cap;
                    used = g.useFanjianSkill(g.p1);
                    out = cap.text();
                }
                vr.check(used, "Fanjian player path: used with scripted choices");
                vr.check(out.find("选择花色: 梅花") != std::string::npos,
                         "Fanjian player path: AI target guesses majority deck suit (club)");
                vr.check(out.find("花色吻合") != std::string::npos, "Fanjian player path: match logged");
                vr.check(out.find("不造成伤害") != std::string::npos, "Fanjian match: no damage logged");
                vr.check(g.p2->hp == hp2 && g.p1->hp == hp1, "Fanjian match: no damage dealt");
                vr.check(g.p2->handCards.size() == 1 && samePhysicalCard(g.p2->handCards[0], club),
                         "Fanjian match: target gains matching-suit card");
                vr.check(g.p1->handCards.size() == 1 && samePhysicalCard(g.p1->handCards[0], heart),
                         "Fanjian match: source keeps other card");
                string err;
                vr.check(g.validateInvariants(&err), "Fanjian player invariants: " + err);

                // 改交红桃桃（与 AI 目标所选梅花不吻合）→ 1 点伤害
                Game g2(0x532);
                g2.p1->setGeneral(zy4);
                g2.p1->isAI = false;
                g2.p2->isAI = true;
                g2.p1->handCards.clear();
                g2.p2->handCards.clear();
                Card club2 = takeCardMatching(g2, [](const Card& c) { return c.suit == SUIT_CLUB && c.type == CARD_SHA; });
                Card heart2 = takeCardMatching(g2, [](const Card& c) { return c.suit == SUIT_HEART && c.type == CARD_TAO; });
                g2.p1->gainCard(club2, true);
                g2.p1->gainCard(heart2, true);
                int hp2b = g2.p2->hp;
                std::vector<InputAction> acts2;
                acts2.push_back(InputAction{0, 1, ""}); // 目标：p2
                acts2.push_back(InputAction{0, 2, ""}); // 交出第 2 张手牌（红桃桃）
                ReplayInput in2(acts2);
                ScopedConsoleInput inputGuard2(&in2);
                bool used2 = false;
                string out2;
                {
                    ScopedCoutCapture cap;
                    used2 = g2.useFanjianSkill(g2.p1);
                    out2 = cap.text();
                }
                vr.check(used2, "Fanjian player mismatch: used with scripted choices");
                vr.check(out2.find("花色不吻合") != std::string::npos, "Fanjian player mismatch: mismatch logged");
                vr.check(g2.p2->hp == hp2b - 1, "Fanjian player mismatch: target takes 1 damage");
                vr.check(g2.p2->handCards.size() == 1 && samePhysicalCard(g2.p2->handCards[0], heart2),
                         "Fanjian player mismatch: target gains the given heart card");
                vr.check(g2.validateInvariants(&err), "Fanjian player mismatch invariants: " + err);
            }
        }
        // (e) 边界：没有手牌无法发动，且不置位
        {
            Game g(0x533);
            General* zy5 = findGeneral(predFanjian);
            if (zy5 != NULL) {
                g.p1->setGeneral(zy5);
                g.p1->isAI = true;
                g.p2->isAI = true;
                g.p1->handCards.clear();
                bool used = true;
                {
                    ScopedCoutCapture cap;
                    used = g.useFanjianSkill(g.p1);
                }
                vr.check(!used, "Fanjian: cannot use without hand cards");
                vr.check(!g.p1->fanjianUsed, "Fanjian: flag stays false when rejected");
                string err;
                vr.check(g.validateInvariants(&err), "Fanjian no-hand invariants: " + err);
            }
        }
    }
    { // 【v1.2.8】AI 公开信息视角：反间非透视 / 身份局 lordStance 信念 / 日志脱敏 / 快照 v3
        // (a) 反间非透视：目标 AI 只按公开信息估算花色，不读取周瑜真实手牌
        {
            General* zyBlind = findGeneral(predFanjian);
            vr.check(zyBlind != NULL, "v128 blind fanjian: Zhou Yu exists");
            if (zyBlind != NULL) {
                Game gA(0x540), gB(0x540);
                gA.p1->isAI = true; gA.p2->isAI = true;
                gB.p1->isAI = true; gB.p2->isAI = true;
                gA.p1->handCards.clear(); gA.p2->handCards.clear();
                gB.p1->handCards.clear(); gB.p2->handCards.clear();
                Card s1 = takeCardMatching(gA, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_SHA; });
                Card s2 = takeCardMatching(gA, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_WUXIE; });
                Card h1 = takeCardMatching(gB, [](const Card& c) { return c.suit == SUIT_HEART && c.type == CARD_SHA; });
                Card h2 = takeCardMatching(gB, [](const Card& c) { return c.suit == SUIT_HEART && c.type == CARD_SHAN; });
                vr.check(s1.uid > 0 && s2.uid > 0 && h1.uid > 0 && h2.uid > 0, "v128 blind fanjian: setup cards found");
                gA.p1->gainCard(s1, true); gA.p1->gainCard(s2, true); // 周瑜真实手牌：两张黑桃
                gB.p1->gainCard(h1, true); gB.p1->gainCard(h2, true); // 周瑜真实手牌：两张红桃
                // 两个对局的公开状态完全相同（观察者空手牌、周瑜手牌张数均为 2、无明牌记忆/装备/弃牌）
                int suitA = gA.aiPickFanjianSuit(gA.p2, gA.p1);
                int suitB = gB.aiPickFanjianSuit(gB.p2, gB.p1);
                vr.check(suitA == suitB, "v128 blind fanjian: guess independent of source's real suits");
                vr.check(suitA == SUIT_CLUB, "v128 blind fanjian: picks majority suit of unknown pool (club)");
                // 明牌偏置：观察者确知周瑜手里有 1 张黑桃后，期望张数 1 + 37/152 远高于梅花 39/152 → 改选黑桃
                gA.noteKnownCard(gA.p2, gA.p1, s1);
                int suitKnown = gA.aiPickFanjianSuit(gA.p2, gA.p1);
                vr.check(suitKnown == SUIT_SPADE, "v128 blind fanjian: revealed card in source hand shifts guess to its suit");
                // 两张都确知（unknownH=0）：确定花色黑桃
                gA.noteKnownCard(gA.p2, gA.p1, s2);
                vr.check(gA.aiPickFanjianSuit(gA.p2, gA.p1) == SUIT_SPADE,
                         "v128 blind fanjian: fully known hand yields its certain suit");
            }
        }
        // (b) 身份局公开信息信念：lordStance 由公开行为更新，AI 按信念选目标/救援
        {
            Game g(0x541);
            g.modePreset = true;
            g.setMode(ModeRegistry::get(3));
            {
                ScopedCoutCapture cap;
                g.setupIdentitySeats();
                g.assignIdentities(5, 1);
            }
            for (int i = 0; i < g.seatCount(); ++i) { Player* p = g.seatAt(i); if (p != NULL) p->isAI = true; }
            Player* lord = g.p1;
            Player* loyal = NULL; Player* rebel1 = NULL; Player* rebel2 = NULL; Player* rene = NULL;
            for (int i = 0; i < g.seatCount(); ++i) {
                Player* p = g.seatAt(i);
                if (p == NULL) continue;
                if (p->identity == ID_LOYALIST) loyal = p;
                else if (p->identity == ID_REBEL) { if (rebel1 == NULL) rebel1 = p; else rebel2 = p; }
                else if (p->identity == ID_RENEGADE) rene = p;
            }
            vr.check(lord != NULL && loyal != NULL && rebel1 != NULL && rebel2 != NULL && rene != NULL,
                     "v128 belief: identity roles found");
            vr.check(!g.omniscientAI, "v128 belief: omniscientAI defaults to false");
            if (loyal && rebel1 && rebel2 && rene) {
                // 开局：所有非主公 lordStance = 0
                vr.check(loyal->lordStance == 0 && rebel1->lordStance == 0 && rene->lordStance == 0,
                         "v128 belief: lordStance starts at 0");
                // 反贼知道主公是敌人；主公/忠臣不知道谁是忠臣（未表明 = 0，可作为目标但不算严格友方）
                vr.check(g.aiHostility(rebel1, lord) > 0, "v128 belief: rebel treats lord as enemy");
                vr.check(g.aiHostility(loyal, lord) < 0, "v128 belief: loyalist treats lord as ally");
                vr.check(g.aiHostility(lord, loyal) == 0, "v128 belief: lord does not know loyalist at start");
                vr.check(!g.aiIsAlly(lord, loyal) && g.aiIsFoe(lord, loyal),
                         "v128 belief: unknown player is a legal target, not a protected ally");
                vr.check(g.aiHostility(rebel1, rebel2) == 0, "v128 belief: rebels do not know each other at start");
                vr.check(g.aiIsAlly(lord, lord) && !g.aiIsFoe(lord, lord), "v128 belief: self is always ally");
                // 反贼攻击主公（真实伤害路径）：lordStance 下降并越过“跳反”阈值
                int lordHpBefore = lord->hp;
                {
                    ScopedCoutCapture cap;
                    DamageSourceGuard dsg(&g, rebel1);
                    lord->takeDamage(1);
                }
                vr.check(lord->hp == lordHpBefore - 1, "v128 belief: rebel damage to lord applied");
                vr.check(rebel1->lordStance <= -10, "v128 belief: attacking lord marks actor as exposed rebel");
                vr.check(g.aiHostility(lord, rebel1) >= 100, "v128 belief: lord now sees attacker as enemy");
                vr.check(g.aiHostility(loyal, rebel1) >= 100, "v128 belief: loyalist now sees attacker as enemy");
                vr.check(g.aiHostility(rene, rebel1) > 0, "v128 belief: renegade now sees attacker as enemy");
                vr.check(g.aiHostility(rebel2, rebel1) < 0, "v128 belief: fellow rebel sees exposed rebel as ally");
                vr.check(g.aiHostility(rebel1, rebel2) == 0, "v128 belief: attacker still doesn't know fellow rebel");
                // 主公选目标：已跳反者优先于身份未明者（【乐不思蜀】无距离限制，覆盖所有其他角色）
                Player* chosen = g.aiPickTarget(lord, CARD_LEBUSISHU);
                vr.check(chosen == rebel1, "v128 belief: lord targets exposed rebel over unknown players");
                // 忠臣 AI 救援主公（真实濒死流程）：lordStance 上升并越过“表忠”阈值
                lord->hp = 0;
                Card tao = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
                vr.check(tao.uid > 0, "v128 belief: Tao card found for rescue");
                loyal->gainCard(tao, true);
                {
                    ScopedCoutCapture cap;
                    g.resolveDyingState(lord);
                }
                vr.check(lord->hp > 0 && !lord->isDead, "v128 belief: loyalist AI rescues dying lord");
                vr.check(loyal->lordStance >= 10, "v128 belief: rescuing lord marks actor as exposed loyalist");
                vr.check(g.aiIsAlly(lord, loyal), "v128 belief: lord now treats rescuer as ally");
                vr.check(g.aiHostility(rebel1, loyal) > 0, "v128 belief: exposed loyalist is enemy to rebels");
                // 全知视角开关：开启后退化为真实身份，关闭后恢复公开信息信念
                g.omniscientAI = true;
                vr.check(g.aiHostility(lord, loyal) < 0 && g.aiHostility(lord, rebel1) > 0,
                         "v128 belief: omniscientAI=true falls back to true identities");
                vr.check(g.aiIsAlly(rebel1, rebel2), "v128 belief: omniscientAI=true rebels see each other as allies");
                g.omniscientAI = false;
                vr.check(g.aiHostility(lord, rebel1) > 0 && !g.aiIsAlly(rebel1, rebel2),
                         "v128 belief: switching back restores public-info beliefs");
            }
        }
        // (c) 身份局 AI 对局日志脱敏：结算（"本 局 结 算"）之前的输出不得泄漏任何身份/阵营判断词
        {
            const char* forbidden[] = { "队友", "敌方", "敌人", "忠臣", "反贼", "内奸", "同阵营", "盟友", "己方" };
            int checkedGames = 0, leakCount = 0;
            string firstLeak;
            for (int mi = 3; mi <= 4; ++mi) {
                for (int k = 0; k < 4; ++k) {
                    uint64_t seed = deriveSeed(0x1D0E2026ULL, (uint64_t)(mi * 100 + k + 1));
                    string t, e;
                    bool ok = runGameCaptured(seed, mi, false, t, e);
                    string tag = string(modeKey(mi)) + "#" + to_string(k);
                    vr.check(ok, "v128 log sanitize: game ok (" + tag + "): " + e);
                    if (!ok) continue;
                    size_t cut = t.find("本 局 结 算");
                    vr.check(cut != string::npos, "v128 log sanitize: settlement marker present (" + tag + ")");
                    string pre = (cut == string::npos) ? t : t.substr(0, cut);
                    ++checkedGames;
                    for (size_t w = 0; w < sizeof(forbidden) / sizeof(forbidden[0]); ++w) {
                        size_t p = pre.find(forbidden[w]);
                        if (p == string::npos) continue;
                        ++leakCount;
                        if (firstLeak.empty()) {
                            size_t ls = pre.rfind('\n', p);
                            size_t le = pre.find('\n', p);
                            size_t from = (ls == string::npos) ? 0 : ls + 1;
                            firstLeak = string("word=") + forbidden[w] + " line="
                                + pre.substr(from, (le == string::npos ? pre.size() : le) - from);
                        }
                    }
                }
            }
            vr.check(checkedGames >= 8, "v128 log sanitize: captured identity games (" + to_string(checkedGames) + ")");
            vr.check(leakCount == 0, "v128 log sanitize: no identity-leaking words before settlement (leaks="
                     + to_string(leakCount) + ", first: " + firstLeak + ")");
        }
        // (d) 快照 v3：保存/恢复 lordStance 与 omniscientAI；拒绝 v2、越界 lordStance 与非法 omniscientAI 标志
        {
            Game g(0x542);
            g.modePreset = true;
            g.setMode(ModeRegistry::get(3));
            {
                ScopedCoutCapture cap;
                g.setupIdentitySeats();
                g.assignIdentities(5, 1);
            }
            g.p1->lordStance = 0;
            g.p2->lordStance = -37;
            g.seatAt(2)->lordStance = 58;
            g.omniscientAI = true;
            string snap = g.saveSnapshot();
            vr.check(snap.compare(0, 15, "SGS_SNAPSHOT 3\n") == 0, "v128 snapshot: header is SGS_SNAPSHOT 3");
            Game g2(0);
            string err;
            vr.check(g2.loadSnapshot(snap, &err), "v128 snapshot: v3 loads: " + err);
            vr.check(g2.omniscientAI, "v128 snapshot: omniscientAI restored");
            vr.check(g2.p2->lordStance == -37 && g2.seatAt(2)->lordStance == 58, "v128 snapshot: lordStance restored");
            vr.check(g2.saveSnapshot() == snap, "v128 snapshot: v3 round-trip stable");
            string ierr;
            vr.check(g2.validateInvariants(&ierr), "v128 snapshot: loaded state invariants: " + ierr);
            // 拒绝旧版本 v2
            string v2 = "SGS_SNAPSHOT 2\n" + snap.substr(snap.find('\n') + 1);
            Game g3(0);
            string err3;
            vr.check(!g3.loadSnapshot(v2, &err3), "v128 snapshot: rejects v2 snapshot");
            vr.check(err3.find("unsupported snapshot version: 2") != string::npos,
                     "v128 snapshot: v2 error message: " + err3);
            // 拒绝越界 lordStance（把首个 pflags 行末位改成 101）
            string bad = snap;
            size_t pf = bad.find("\npflags ");
            size_t lineStart = (pf == string::npos) ? string::npos : pf + 1;
            vr.check(lineStart != string::npos, "v128 snapshot: pflags line located");
            if (lineStart != string::npos) {
                size_t lineEnd = bad.find('\n', lineStart);
                if (lineEnd == string::npos) lineEnd = bad.size();
                string line = bad.substr(lineStart, lineEnd - lineStart);
                size_t lastSp = line.rfind(' ');
                line = line.substr(0, lastSp + 1) + "101";
                bad.replace(lineStart, lineEnd - lineStart, line);
                Game g4(0);
                string err4;
                vr.check(!g4.loadSnapshot(bad, &err4), "v128 snapshot: rejects out-of-range lordStance");
                vr.check(err4.find("lordStance out of range") != string::npos,
                         "v128 snapshot: lordStance error message: " + err4);
            }
            // 拒绝非法 omniscientAI 标志（g 行末位写 2）
            string badG = snap;
            size_t gs = badG.find("\ng ");
            gs = (gs == string::npos) ? string::npos : gs + 1;
            vr.check(gs != string::npos, "v128 snapshot: g line located");
            if (gs != string::npos) {
                size_t ge = badG.find('\n', gs);
                if (ge == string::npos) ge = badG.size();
                string gline = badG.substr(gs, ge - gs);
                size_t lastSp = gline.rfind(' ');
                gline = gline.substr(0, lastSp + 1) + "2";
                badG.replace(gs, ge - gs, gline);
                Game g5(0);
                string err5;
                vr.check(!g5.loadSnapshot(badG, &err5), "v128 snapshot: rejects invalid omniscientAI flag");
                vr.check(err5.find("omniscientAI") != string::npos,
                         "v128 snapshot: omniscientAI error message: " + err5);
            }
        }
    }
    // 3) 同种子同策略重放：输出与终局逐字节一致
    for (int m = 0; m < ModeRegistry::count(); ++m) {
        for (int pol = 0; pol < 2; ++pol) {
            bool scripted = (pol == 1);
            uint64_t seed = deriveSeed(0x5E1F7E57ULL, (uint64_t)(m * 2 + pol + 1));
            string t1, e1, t2, e2;
            bool ok1 = runGameCaptured(seed, m, scripted, t1, e1);
            bool ok2 = runGameCaptured(seed, m, scripted, t2, e2);
            string tag = string(modeKey(m)) + "/" + (scripted ? "script" : "ai");
            vr.check(ok1, "replay run1 ok (" + tag + "): " + e1);
            vr.check(ok2, "replay run2 ok (" + tag + "): " + e2);
            if (ok1 && ok2) {
                vr.check(t1 == t2, "replay deterministic transcript (" + tag + ") size=" + to_string(t1.size()));
                vr.check(t1.find("本 局 结 算") != string::npos, "replay reached settlement (" + tag + ")");
            }
        }
    }
    std::cout << "verify: " << (vr.failures == 0 ? "ALL PASSED" : "FAILED")
              << " (" << vr.checks << " checks, " << vr.failures << " failures)\n";
    return vr.failures == 0 ? 0 : 1;
}

int runFuzz(const string& modeArg, const string& policyArg, int games, uint64_t masterSeed,
            const string& outDir) {
    vector<int> modes;
    if (modeArg == "all") {
        for (int i = 0; i < ModeRegistry::count(); ++i) modes.push_back(i);
    } else {
        int m = modeFromKey(modeArg);
        if (m < 0) { std::cerr << "invalid --mode: " << modeArg << "\n"; return 2; }
        modes.push_back(m);
    }
    bool scripted = false;
    if (policyArg == "script") scripted = true;
    else if (policyArg != "ai") { std::cerr << "invalid --policy: " << policyArg << "\n"; return 2; }
    if (games <= 0) { std::cerr << "--games must be > 0\n"; return 2; }

    auto t0 = std::chrono::steady_clock::now();
    long long total = 0;
    for (size_t mi = 0; mi < modes.size(); ++mi) {
        int m = modes[mi];
        for (int i = 0; i < games; ++i) {
            uint64_t gameSeed = deriveSeed(deriveSeed(masterSeed, (uint64_t)(m + 1)), (uint64_t)(i + 1));
            string transcript, error;
            std::vector<InputAction> recorded;
            bool ok = runGameCaptured(gameSeed, m, scripted, transcript, error,
                                      scripted ? &recorded : NULL);
            ++total;
            if (!ok) {
                FailureArtifact info;
                info.modeIdx = m;
                info.scriptPolicy = scripted;
                info.gameSeed = gameSeed;
                info.masterSeed = masterSeed;
                info.gameIndex = i;
                info.error = error;
                if (scripted && !recorded.empty()) {
                    info.actions = recorded;
                    info.hasActions = true;
                    // 自动缩小：对录制输入做 delta-debug，只保留触发同类失败所需的最少动作
                    std::vector<InputAction> minActs;
                    if (shrinkFailureActions(gameSeed, m, recorded, error, minActs)) {
                        info.minActions = minActs;
                        info.hasMinActions = true;
                    }
                }
                string art = writeFailureArtifact(outDir, info, transcript);
                std::cerr << "SELFTEST FAILURE mode=" << modeKey(m) << " policy=" << policyArg
                          << " game=" << i << " seed=" << gameSeed << " error=" << error << "\n"
                          << (info.hasMinActions ? ("minimized input actions: " + std::to_string(info.minActions.size()) + " (from " + std::to_string(info.actions.size()) + ")\n") : string())
                          << "artifact: " << art << "\n";
                return 1;
            }
        }
    }
    auto t1 = std::chrono::steady_clock::now();
    long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
    std::cout << "selftest OK: " << total << " games (mode=" << modeArg << ", policy=" << policyArg
              << ", masterSeed=" << masterSeed << ", " << ms << " ms)\n";
    return 0;
}

void printUsage() {
    std::cout << "sgs_selftest - deterministic fuzz / replay / invariant oracle\n"
              << "Usage://n"
              << "  sgs_selftest --verify\n"
              << "  sgs_selftest --fuzz [--games N] [--mode all|duel|barrage|team|identity5|identity8] [--policy ai|script] [--seed S] [--out DIR]\n"
              << "  sgs_selftest --replay <gameSeedDecimal> [--mode duel|barrage|team|identity5|identity8] [--policy ai|script] [--out DIR]\n";
}

} // namespace

int main(int argc, char** argv) {
    if (argc <= 1) { printUsage(); return 0; }
    bool doVerify = false;
    bool doFuzz = false;
    bool doReplay = false;
    int games = 20;
    string modeArg = "all";
    string policyArg = "ai";
    uint64_t seed = 1;
    string outDir = "failures";
    uint64_t replaySeed = 0;

    for (int i = 1; i < argc; ++i) {
        string a = argv[i];
        if (a == "--verify") doVerify = true;
        else if (a == "--fuzz") doFuzz = true;
        else if (a == "--replay") {
            doReplay = true;
            if (i + 1 >= argc) { std::cerr << "--replay requires <gameSeed>\n"; return 2; }
            replaySeed = std::strtoull(argv[++i], NULL, 10);
        } else if (a == "--games" && i + 1 < argc) games = std::atoi(argv[++i]);
        else if (a == "--mode" && i + 1 < argc) modeArg = argv[++i];
        else if (a == "--policy" && i + 1 < argc) policyArg = argv[++i];
        else if (a == "--seed" && i + 1 < argc) seed = std::strtoull(argv[++i], NULL, 10);
        else if (a == "--out" && i + 1 < argc) outDir = argv[++i];
        else if (a == "--help" || a == "-h") { printUsage(); return 0; }
        else { std::cerr << "unknown/invalid argument: " << a << "\n"; printUsage(); return 2; }
    }
    if (doVerify) return runVerify();
    if (doReplay) {
        int m = modeFromKey(modeArg == "all" ? "duel" : modeArg);
        if (m < 0) { std::cerr << "invalid --mode: " << modeArg << "\n"; return 2; }
        bool scripted = false;
        if (policyArg == "script") scripted = true;
        else if (policyArg != "ai") { std::cerr << "invalid --policy: " << policyArg << "\n"; return 2; }
        string transcript, error;
        std::vector<InputAction> recorded;
        bool ok = runGameCaptured(replaySeed, m, scripted, transcript, error,
                                  scripted ? &recorded : NULL);
        if (ok) {
            std::cout << "replay OK: mode=" << modeKey(m) << " policy=" << policyArg
                      << " seed=" << replaySeed << " transcriptBytes=" << transcript.size() << "\n";
            return 0;
        }
        FailureArtifact info;
        info.modeIdx = m;
        info.scriptPolicy = scripted;
        info.gameSeed = replaySeed;
        info.masterSeed = replaySeed;
        info.gameIndex = -1;
        info.error = error;
        if (scripted && !recorded.empty()) {
            info.actions = recorded;
            info.hasActions = true;
            std::vector<InputAction> minActs;
            if (shrinkFailureActions(replaySeed, m, recorded, error, minActs)) {
                info.minActions = minActs;
                info.hasMinActions = true;
            }
        }
        string art = writeFailureArtifact(outDir, info, transcript);
        std::cerr << "REPLAY FAILED: " << error << "\n"
                  << (info.hasMinActions ? ("minimized input actions: " + std::to_string(info.minActions.size()) + " (from " + std::to_string(info.actions.size()) + ")\n") : string())
                  << "artifact: " << art << "\n";
        return 1;
    }
    if (doFuzz) {
        if (modeArg != "all" && modeFromKey(modeArg) < 0) {
            std::cerr << "invalid --mode: " << modeArg << "\n"; return 2;
        }
        return runFuzz(modeArg, policyArg, games, seed, outDir);
    }
    printUsage();
    return 0;
}
