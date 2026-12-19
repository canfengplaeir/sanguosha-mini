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
#include "selftest_common.h"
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
    // 2b) 规则场景矩阵（已迁出至 tests/selftest_rules.cpp / selftest_rules_faq.cpp / selftest_identity.cpp）
    runVerifyRules(vr);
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
    // 2e) 官方 FAQ 扩展矩阵与身份局矩阵
    runVerifyFaqRules(vr);
    runVerifyIdentity(vr);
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
