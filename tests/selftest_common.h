#pragma once
// ==================== 自检系统 sgs_selftest · 公共夹具与辅助函数（v1.2.11 拆分）====================
// 供 tests/selftest.cpp（CLI/核心）、selftest_rules.cpp、selftest_rules_faq.cpp、selftest_identity.cpp 共用；
// 所有自由函数为 inline，模板函数天然 inline。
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

inline const char* modeKey(int idx) {
    switch (idx) {
    case 0: return "duel";
    case 1: return "barrage";
    case 2: return "team";
    case 3: return "identity5";
    case 4: return "identity8";
    default: return "unknown";
    }
}

inline int modeFromKey(const string& key) {
    if (key == "duel" || key == "1") return 0;
    if (key == "barrage" || key == "2") return 1;
    if (key == "team" || key == "3") return 2;
    if (key == "identity5" || key == "id5" || key == "4") return 3;
    if (key == "identity8" || key == "id8" || key == "5") return 4;
    return -1;
}

inline string hexU64(uint64_t v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%016llx", (unsigned long long)v);
    return string(buf);
}

// 用指定输入源运行单局并捕获完整输出；异常只捕获不吞掉语义（返回错误信息）
// input == NULL：全 AI 对弈；input != NULL：由该输入源驱动玩家1（human 路径）
inline bool runGameWithInput(uint64_t gameSeed, int modeIdx, ConsoleInput* input,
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
inline bool runGameCaptured(uint64_t gameSeed, int modeIdx, bool scriptPolicy,
                     string& transcript, string& error,
                     std::vector<InputAction>* recordedOut = NULL) {
    std::unique_ptr<ScriptedInput> scripted;
    if (scriptPolicy) scripted.reset(new ScriptedInput(gameSeed));
    bool ok = runGameWithInput(gameSeed, modeIdx, scripted.get(), transcript, error);
    if (recordedOut != NULL && scripted) *recordedOut = scripted->recorded();
    return ok;
}

// 零开销静默运行单局（v1.4.0）：不捕获输出文本（ScopedSilentOutput），仅返回是否成功与错误信息；
// 失败时由调用方（runFuzz）再用 runGameCaptured 重跑一次获取完整 transcript 落盘。
inline bool runGameSilent(uint64_t gameSeed, int modeIdx, bool scriptPolicy, string& error,
                          std::vector<InputAction>* recordedOut = NULL) {
    std::unique_ptr<ScriptedInput> scripted;
    if (scriptPolicy) scripted.reset(new ScriptedInput(gameSeed));
    std::unique_ptr<ScopedConsoleInput> inputGuard;
    if (scripted) inputGuard.reset(new ScopedConsoleInput(scripted.get()));
    ScopedSilentOutput silent;
    bool ok = true;
    try {
        Game game(gameSeed);
        game.modePreset = true;
        game.setMode(ModeRegistry::get(modeIdx));
        if (scripted) {
            game.forceAllAI = false;
            game.p1->isAI = false;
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
    if (recordedOut != NULL && scripted) *recordedOut = scripted->recorded();
    return ok;
}

// 用录制/缩小后的动作序列重放单局
inline bool replayActions(uint64_t gameSeed, int modeIdx, const std::vector<InputAction>& actions,
                   string& transcript, string& error) {
    ReplayInput in(actions);
    return runGameWithInput(gameSeed, modeIdx, &in, transcript, error);
}

// 把动作序列序列化成可读文本（失败制品 input.txt / input_min.txt）
inline std::string formatActions(const std::vector<InputAction>& actions) {
    std::ostringstream os;
    for (size_t i = 0; i < actions.size(); ++i) {
        const InputAction& a = actions[i];
        if (a.kind == 0) os << "choice " << a.choice << "\n";
        else os << "token " << std::quoted(a.token) << "\n";
    }
    return os.str();
}

// 经典 delta-debug（ddmin）：在保持 fails(candidate) 为真的前提下，把动作序列缩到 1-minimal
inline std::vector<InputAction> shrinkActions(const std::vector<InputAction>& input,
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
inline bool shrinkFailureActions(uint64_t gameSeed, int modeIdx, const std::vector<InputAction>& recorded,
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

inline string writeFailureArtifact(const string& outDir, const FailureArtifact& info, const string& transcript) {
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

inline bool expectInvariantFail(const Game& g, const string& needle, VerifyResult& vr, const string& name) {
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

inline Card takeFromDraw(Game& g) {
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
inline SnapshotProbe runAndSnapshotAtTurn(uint64_t seed, int modeIdx, int stopAfterTurns) {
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
inline SnapshotResume resumeFromSnapshot(const std::string& snap) {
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

// —— v1.2.12 SGS_SNAPSHOT 4 键值行辅助：g / pflags 行为自描述 key=value 字段 ——
inline std::vector<std::string> snapshotSplitLines(const std::string& snap) {
    std::vector<std::string> lines;
    std::string cur;
    for (size_t i = 0; i < snap.size(); ++i) {
        if (snap[i] == '\n') { lines.push_back(cur); cur.clear(); }
        else cur += snap[i];
    }
    if (!cur.empty()) lines.push_back(cur);
    return lines;
}

inline std::string snapshotJoinLines(const std::vector<std::string>& lines) {
    std::string out;
    for (size_t i = 0; i < lines.size(); ++i) { out += lines[i]; out += '\n'; }
    return out;
}

// 在第一条以 lineKw 开头的行（如 "g" / "pflags"）中替换 key=value；键不存在则追加到行尾
inline std::string snapshotReplaceField(const std::string& snap, const std::string& lineKw,
                                        const std::string& key, const std::string& newValue) {
    std::vector<std::string> lines = snapshotSplitLines(snap);
    for (size_t i = 0; i < lines.size(); ++i) {
        std::istringstream is(lines[i]);
        std::string kw;
        if (!(is >> kw) || kw != lineKw) continue;
        std::vector<std::string> toks;
        std::string tok;
        while (is >> tok) toks.push_back(tok);
        std::string prefix = key + "=";
        bool replaced = false;
        for (size_t k = 0; k < toks.size(); ++k) {
            if (toks[k].compare(0, prefix.size(), prefix) == 0) {
                toks[k] = prefix + newValue;
                replaced = true;
                break;
            }
        }
        if (!replaced) toks.push_back(prefix + newValue);
        std::string rebuilt = kw;
        for (size_t k = 0; k < toks.size(); ++k) rebuilt += " " + toks[k];
        lines[i] = rebuilt;
        break;
    }
    return snapshotJoinLines(lines);
}

// 在第一条以 lineKw 开头的行中删除 key=value 字段（构造“缺失必填键”的损坏快照）
inline std::string snapshotRemoveField(const std::string& snap, const std::string& lineKw, const std::string& key) {
    std::vector<std::string> lines = snapshotSplitLines(snap);
    for (size_t i = 0; i < lines.size(); ++i) {
        std::istringstream is(lines[i]);
        std::string kw;
        if (!(is >> kw) || kw != lineKw) continue;
        std::string prefix = key + "=";
        std::string rebuilt = kw;
        std::string tok;
        while (is >> tok) {
            if (tok.compare(0, prefix.size(), prefix) == 0) continue;
            rebuilt += " " + tok;
        }
        lines[i] = rebuilt;
        break;
    }
    return snapshotJoinLines(lines);
}

// 在第一条以 lineKw 开头的行尾追加一个原始 token（可构造重复键 / 未知键 / 非 key=value 等损坏快照）
inline std::string snapshotAppendField(const std::string& snap, const std::string& lineKw, const std::string& token) {
    std::vector<std::string> lines = snapshotSplitLines(snap);
    for (size_t i = 0; i < lines.size(); ++i) {
        std::istringstream is(lines[i]);
        std::string kw;
        if (!(is >> kw) || kw != lineKw) continue;
        lines[i] += " " + token;
        break;
    }
    return snapshotJoinLines(lines);
}

// 替换快照首行版本号（如 "3" / "2" / "99"）
inline std::string snapshotSetVersion(const std::string& snap, const std::string& versionToken) {
    std::vector<std::string> lines = snapshotSplitLines(snap);
    if (!lines.empty()) lines[0] = "SGS_SNAPSHOT " + versionToken;
    return snapshotJoinLines(lines);
}

// 把快照中第二张牌的 uid 改成第一张牌的 uid（构造违反不变量“uid 唯一”的损坏快照）
inline std::string corruptSnapshotDuplicateUid(const std::string& snap) {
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
inline std::string corruptSnapshotFirstPlayerHp(const std::string& snap, int badHp) {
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

// 修改快照 g 行的牌堆配置键 deckWithMounts（v4 键值格式），构造“牌堆配置与牌张数不一致”的损坏快照
inline std::string corruptSnapshotDeckFlag(const std::string& snap, bool withMounts) {
    return snapshotReplaceField(snap, "g", "deckWithMounts", withMounts ? "1" : "0");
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

inline General* findGeneral(bool (*pred)(General*)) {
    for (int i = 0; i < GeneralRegistry::count(); ++i) {
        General* gen = GeneralRegistry::get(i);
        if (gen != NULL && pred(gen)) return gen;
    }
    return NULL;
}

inline bool predJizhi(General* g) { return g->hasJizhi(); }
inline bool predQingguo(General* g) { return g->isQingguo(); }
inline bool predZhiheng(General* g) { return g->isZhiheng(); }
inline bool predJijiu(General* g) { return g->isJijiu(); }
inline bool predGuicai(General* g) { return g->isGuicai(); }
inline bool predQixi(General* g) { return g->isQixi(); }
inline bool predGuose(General* g) { return g->hasGuose(); }
inline bool predWusheng(General* g) { return g->convertTag() == "武圣"; }
inline bool predLiuli(General* g) { return g->hasLiuli(); }
inline bool predGanglie(General* g) { return g->isGanglie(); }
inline bool predFankui(General* g) { return g->isFankui(); }
inline bool predFanjian(General* g) { return g->isFanjian(); }
inline bool predYingzi(General* g) { return g->hasYingzi(); }
// v1.2.9 规则边界回归新增谓词
inline bool predJianxiong(General* g) { return g->isJianxiong(); }
inline bool predYiji(General* g) { return g->hasYiji(); }
inline bool predLianying(General* g) { return g->hasLianying(); }
inline bool predKongcheng(General* g) { return g->hasKongcheng(); }
inline bool predLongdan(General* g) { return g->convertTag() == "龙胆"; }
inline bool predJijiang(General* g) { return g->hasJijiang(); }
inline bool predHujia(General* g) { return g->hasHujia(); }
inline bool predJiuyuan(General* g) { return g->hasJiuyuan(); }
inline bool predWeidi(General* g) { return g->hasWeidi(); }
inline bool predZhangFei(General* g) { return g->name() == "张飞"; }
inline bool predGanNing(General* g) { return g->name() == "甘宁"; }
inline bool predGuoJia(General* g) { return g->name() == "郭嘉"; }
inline bool predXiaoji(General* g) { return g->hasXiaoji(); }

inline bool containsPlayer(const std::vector<Player*>& v, Player* p) {
    for (size_t i = 0; i < v.size(); ++i) if (v[i] == p) return true;
    return false;
}

inline bool discardHas(const Game& g, const Card& card) {
    for (size_t i = 0; i < g.discardPile.size(); ++i)
        if (samePhysicalCard(g.discardPile[i], card)) return true;
    return false;
}

// v1.2.9 测试辅助：建立 5 人身份局（全 AI、全知视角、清空手牌）；1 号位为主公，2~5 号位按参数设置身份
inline void setupIdentity5(Game& g, Identity id2, Identity id3, Identity id4, Identity id5) {
    g.modePreset = true;
    g.setMode(ModeRegistry::get(3));
    {
        ScopedCoutCapture cap;
        g.setupIdentitySeats();
        g.assignIdentities(5, 1);
    }
    for (int i = 0; i < g.seatCount(); ++i) {
        Player* p = g.seatAt(i);
        if (p != NULL) { p->isAI = true; p->handCards.clear(); }
    }
    Identity ids[4] = { id2, id3, id4, id5 };
    for (int i = 0; i < 4; ++i) {
        Player* p = g.seatAt(i + 1);
        if (p != NULL) { p->identity = ids[i]; p->lordStance = 0; }
    }
    g.omniscientAI = true;
}

// v1.2.9 测试辅助：建立 8 人身份局（全 AI、全知视角、清空手牌）；1 主、2~3 忠、4~7 反、8 内
inline void setupIdentity8(Game& g) {
    g.modePreset = true;
    g.setMode(ModeRegistry::get(4));
    {
        ScopedCoutCapture cap;
        g.setupIdentitySeats();
        g.assignIdentities(8, 1);
    }
    for (int i = 0; i < g.seatCount(); ++i) {
        Player* p = g.seatAt(i);
        if (p != NULL) { p->isAI = true; p->handCards.clear(); }
    }
    Identity ids[7] = { ID_LOYALIST, ID_LOYALIST, ID_REBEL, ID_REBEL, ID_REBEL, ID_REBEL, ID_RENEGADE };
    for (int i = 0; i < 7; ++i) {
        Player* p = g.seatAt(i + 1);
        if (p != NULL) { p->identity = ids[i]; p->lordStance = 0; }
    }
    g.omniscientAI = true;
}

// 规则子套件入口（分别定义于 tests/selftest_rules.cpp / selftest_rules_faq.cpp / selftest_identity.cpp / selftest_ai.cpp / selftest_audit.cpp）
void runVerifyRules(VerifyResult& vr);
void runVerifyFaqRules(VerifyResult& vr);
void runVerifyIdentity(VerifyResult& vr);
void runVerifyAi(VerifyResult& vr);
void runVerifyAudit(VerifyResult& vr);
void runVerifyArch(VerifyResult& vr);
