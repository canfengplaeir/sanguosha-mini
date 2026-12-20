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
            std::string tag = std::string(modeKey(m)) + ",turn=" + std::to_string(stopAt);
            vr.check(cut.snapshot.compare(0, 15, "SGS_SNAPSHOT 5\n") == 0,
                     "snapshot boundary header is SGS_SNAPSHOT 5 (" + tag + ")");
            SnapshotResume res = resumeFromSnapshot(cut.snapshot);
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
    // 2g) SGS_SNAPSHOT 4 键值快照专项（v1.2.12）：全字段 round-trip、严格键值校验、版本拒绝
    {
        // (a) 全持久化字段 round-trip：bool=1、非零计数、lordStance、omniscientAI、装备/手牌/判定/明牌记忆
        Game g(0x5401);
        {
            ScopedCoutCapture cap;
            g.modePreset = true;
            g.setMode(ModeRegistry::get(3));
            g.setupIdentitySeats();
            g.assignIdentities(5, 1);
        }
        for (int i = 0; i < g.seatCount(); ++i) {
            Player* p = g.seatAt(i);
            if (p != NULL) { p->isAI = true; p->handCards.clear(); }
        }
        Player* p1 = g.p1;
        Player* p2 = g.p2;
        Player* p5 = g.seatAt(4);
        // 手牌账本：摸 2 张 + 获得 2 张 - 离手 1 张 == 手牌 3 张
        Card d1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
        Card d2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
        Card g1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
        Card usedC = takeCardMatching(g, [](const Card& c) { return c.type == CARD_GUOHECHAIQIAO; });
        Card wep = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QINGLONG_DAO; });
        Card arm = takeCardMatching(g, [](const Card& c) { return c.type == CARD_BAGUA_ZHEN; });
        Card off = takeCardMatching(g, [](const Card& c) { return c.type == CARD_CHITU; });
        Card def = takeCardMatching(g, [](const Card& c) { return c.type == CARD_JUEYING; });
        Card judge = takeCardMatching(g, [](const Card& c) { return c.type == CARD_LEBUSISHU; });
        Card knownCard = takeCardMatching(g, [](const Card& c) { return c.type == CARD_WUZHONGSHENGYOU; });
        vr.check(d1.uid > 0 && d2.uid > 0 && g1.uid > 0 && usedC.uid > 0 && wep.uid > 0 && arm.uid > 0
                 && off.uid > 0 && def.uid > 0 && judge.uid > 0 && knownCard.uid > 0,
                 "v1212 snapshot4 setup: cards found");
        p1->gainCard(d1, true);
        p1->gainCard(d2, true);
        p1->gainCard(g1, false);
        p1->gainCard(usedC, false);
        p1->takeHandCardAt(3, true); // usedC 离手：totalUsed=1、left/consumed 计数非零
        p1->weapon = wep; p1->armor = arm; p1->offMount = off; p1->defMount = def;
        p2->judgeArea.push_back(judge);
        p2->gainCard(knownCard, true);
        g.noteKnownCard(p1, p2, knownCard);
        // p1：各类 bool=1 与非零计数
        p1->hasUsedJiu = true;
        p1->isJiuActive = true;
        p1->luoyiActive = true;
        p1->usedShaThisTurn = true;
        p1->rendenGiven = 2;
        p1->rendenHealed = true;
        p1->jieyinUsed = true;
        p1->qingnangUsed = true;
        p1->lijianUsed = true;
        p1->fanjianUsed = true;
        p1->jijiangTried = true;
        p1->aiTriedMask = 31;
        p1->shaUsedCount = 2;
        p1->zhihengUsed = true;
        p1->chained = true;
        p1->ignoreArmorNow = true;
        p1->handFresh = true;
        p1->shownCount = 3;
        p2->lordStance = -37;
        g.seatAt(2)->lordStance = 58;
        g.seatAt(3)->lordStance = 100;
        p5->isDead = true;
        p5->hp = 0; // 阵亡（isDead=1 持久化）
        // Game 级字段
        g.omniscientAI = true;
        g.forceAllAI = true;
        g.turnNo = 7; g.loopIdx = 2; g.loopRounds = 7;
        g.skipDrawPhase = true; g.skipPlayPhase = true; g.chainLock = true;
        g.forcedPickIdx = 0;
        g.hasDamageCard = true;
        g.currentDamageCard = d1;
        g.currentTurnPlayer = p1;
        g.currentDamageSource = p2;
        p1->aiDifficulty = AI_CASUAL;
        p2->aiDifficulty = AI_STANDARD;
        string snap = g.saveSnapshot();
        vr.check(snap.compare(0, 15, "SGS_SNAPSHOT 5\n") == 0, "v140 snapshot5: header is SGS_SNAPSHOT 5");
        vr.check(snap.find("g turnNo=7 loopIdx=2 loopRounds=7 ") != string::npos
                 && snap.find(" omniscientAI=1") != string::npos
                 && snap.find(" hasDamageCard=1 ") != string::npos
                 && snap.find(" currentTurnSeat=1 ") != string::npos
                 && snap.find(" currentDamageSourceSeat=2 ") != string::npos
                 && snap.find(" lordSeat=1 ") != string::npos
                 && snap.find(" modeIdx=3 ") != string::npos,
                 "v1212 snapshot4: g line uses self-describing key=value fields");
        vr.check(snap.find("pflags identity=1 isLord=1 ") != string::npos,
                 "v1212 snapshot4: pflags line starts with key=value identity/isLord");
        vr.check(snap.find(" isJiuActive=1 ") != string::npos && snap.find(" aiTriedMask=31 ") != string::npos
                 && snap.find(" lordStance=-37 aiDifficulty=1\n") != string::npos
                 && snap.find(" lordStance=100 aiDifficulty=2\n") != string::npos
                 && snap.find(" aiDifficulty=0\n") != string::npos
                 && snap.find(" isDead=1 ") != string::npos,
                 "v140 snapshot5: pflags carries bool/count/lordStance/aiDifficulty/dead fields");
        Game g2(0);
        string err;
        vr.check(g2.loadSnapshot(snap, &err), "v1212 snapshot4: full-field snapshot loads: " + err);
        vr.check(g2.saveSnapshot() == snap, "v1212 snapshot4: full-field round-trip byte-identical");
        vr.check(g2.validateInvariants(&err), "v1212 snapshot4: loaded state passes invariants: " + err);
        vr.check(g2.turnNo == 7 && g2.loopIdx == 2 && g2.loopRounds == 7 && g2.skipDrawPhase && g2.skipPlayPhase
                 && g2.chainLock && g2.forceAllAI && g2.modePreset && g2.omniscientAI && g2.hasDamageCard
                 && g2.forcedPickIdx == 0 && g2.currentTurnPlayer == g2.p1 && g2.currentDamageSource == g2.p2
                 && g2.lordPlayer == g2.p1 && samePhysicalCard(g2.currentDamageCard, d1),
                 "v1212 snapshot4: g fields restored");
        Player* q1 = g2.p1; Player* q2 = g2.p2; Player* q5 = g2.seatAt(4);
        vr.check(q1->hasUsedJiu && q1->isJiuActive && q1->luoyiActive && q1->usedShaThisTurn && q1->rendenHealed
                 && q1->jieyinUsed && q1->qingnangUsed && q1->lijianUsed && q1->fanjianUsed && q1->jijiangTried
                 && q1->zhihengUsed && q1->chained && q1->ignoreArmorNow && q1->handFresh,
                 "v1212 snapshot4: player bool flags restored");
        vr.check(q1->rendenGiven == 2 && q1->aiTriedMask == 31 && q1->shaUsedCount == 2 && q1->shownCount == 3
                 && q1->totalDrawn == 2 && q1->totalUsed == 1 && q1->gainedCount == 2
                 && q1->leftByType[CARD_GUOHECHAIQIAO] == 1 && q1->consumedByType[CARD_GUOHECHAIQIAO] == 1,
                 "v1212 snapshot4: player counters/ledgers restored");
        vr.check(q2->lordStance == -37 && g2.seatAt(2)->lordStance == 58 && g2.seatAt(3)->lordStance == 100,
                 "v1212 snapshot4: lordStance values restored");
        vr.check(q1->aiDifficulty == AI_CASUAL && q2->aiDifficulty == AI_STANDARD && q5->aiDifficulty == AI_TACTICAL,
                 "v140 snapshot5: per-seat aiDifficulty restored (0/1/2)");
        vr.check(q5->isDead && q5->hp == 0, "v1212 snapshot4: dead flag restored");
        vr.check(q1->weapon.has_value() && samePhysicalCard(*q1->weapon, wep)
                 && q1->armor.has_value() && samePhysicalCard(*q1->armor, arm)
                 && q1->offMount.has_value() && samePhysicalCard(*q1->offMount, off)
                 && q1->defMount.has_value() && samePhysicalCard(*q1->defMount, def),
                 "v1212 snapshot4: equipment restored");
        vr.check(q1->handCards.size() == 3 && samePhysicalCard(q1->handCards[0], d1)
                 && samePhysicalCard(q1->handCards[1], d2) && samePhysicalCard(q1->handCards[2], g1),
                 "v1212 snapshot4: hand cards restored");
        vr.check(q2->judgeArea.size() == 1 && samePhysicalCard(q2->judgeArea[0], judge),
                 "v1212 snapshot4: judge area restored");
        vr.check(q1->knownOppHand.size() == 1 && samePhysicalCard(q1->knownOppHand[0], knownCard)
                 && q1->knownOppOwner.size() == 1 && q1->knownOppOwner[0] == q2,
                 "v1212 snapshot4: known-card memory restored");

        // (b) 严格键值校验：缺失/重复/未知/非 key=value/非法布尔/非法范围 → 拒绝且目标 Game 逐字节不变
        auto expectLoadFail = [&](const string& bad, const string& needle, const string& label) {
            Game t(0x777);
            string before = t.saveSnapshot();
            string lerr;
            bool loaded = t.loadSnapshot(bad, &lerr);
            vr.check(!loaded, "v1212 snapshot4 rejects " + label);
            vr.check(lerr.find(needle) != string::npos,
                     "v1212 snapshot4 " + label + " error contains '" + needle + "': " + lerr);
            vr.check(t.saveSnapshot() == before, "v1212 snapshot4 " + label + " leaves target unchanged");
        };
        expectLoadFail(snapshotRemoveField(snap, "g", "turnNo"), "missing", "missing g field");
        expectLoadFail(snapshotRemoveField(snap, "pflags", "lordStance"), "missing", "missing pflags field");
        expectLoadFail(snapshotAppendField(snap, "g", "turnNo=1"), "duplicate", "duplicate g field");
        expectLoadFail(snapshotAppendField(snap, "pflags", "isLord=1"), "duplicate", "duplicate pflags field");
        expectLoadFail(snapshotAppendField(snap, "g", "bogus=7"), "unknown", "unknown g field");
        expectLoadFail(snapshotAppendField(snap, "pflags", "bogus=7"), "unknown", "unknown pflags field");
        expectLoadFail(snapshotAppendField(snap, "g", "turnNo"), "key=value", "malformed g token");
        expectLoadFail(snapshotAppendField(snap, "pflags", "=1"), "key=value", "malformed pflags token");
        expectLoadFail(snapshotReplaceField(snap, "pflags", "isLord", "2"), "must be 0/1", "illegal bool isLord=2");
        expectLoadFail(snapshotReplaceField(snap, "pflags", "isLord", "-1"), "must be 0/1", "illegal bool isLord=-1");
        expectLoadFail(snapshotReplaceField(snap, "g", "skipDrawPhase", "2"), "must be 0/1", "illegal g bool skipDrawPhase=2");
        expectLoadFail(snapshotReplaceField(snap, "g", "omniscientAI", "2"), "omniscientAI", "illegal omniscientAI=2");
        expectLoadFail(snapshotReplaceField(snap, "pflags", "lordStance", "101"), "lordStance out of range", "lordStance=101");
        expectLoadFail(snapshotReplaceField(snap, "pflags", "lordStance", "-101"), "lordStance out of range", "lordStance=-101");
        expectLoadFail(snapshotReplaceField(snap, "pflags", "aiDifficulty", "3"), "aiDifficulty out of range", "aiDifficulty=3");
        expectLoadFail(snapshotReplaceField(snap, "pflags", "aiDifficulty", "-1"), "aiDifficulty out of range", "aiDifficulty=-1");
        expectLoadFail(snapshotRemoveField(snap, "pflags", "aiDifficulty"), "missing", "missing aiDifficulty");
        expectLoadFail(snapshotReplaceField(snap, "pflags", "identity", "99"), "identity out of range", "identity=99");
        expectLoadFail(snapshotReplaceField(snap, "g", "modeIdx", "99"), "mode index out of range", "modeIdx=99");
        expectLoadFail(snapshotReplaceField(snap, "g", "nextCardUid", "0"), "nextCardUid out of range", "nextCardUid=0");
        expectLoadFail(snapshotReplaceField(snap, "g", "turnNo", "abc"), "not a valid integer", "non-integer turnNo=abc");
        expectLoadFail(snapshotReplaceField(snap, "pflags", "totalDrawn", "-1"), "non-negative", "negative ledger totalDrawn=-1");
        expectLoadFail(snapshotReplaceField(snap, "g", "turnNo", "99999999999999999999"), "not a valid integer", "overflowing turnNo");

        // (c) 版本拒绝：旧版 1/2/3/4 与未来版 99（v1.4.0：快照升级 SGS_SNAPSHOT 5）
        const char* badVersions[] = { "1", "2", "3", "4", "99" };
        for (int i = 0; i < 5; ++i) {
            string badV = snapshotSetVersion(snap, badVersions[i]);
            Game tv(0);
            string verr;
            vr.check(!tv.loadSnapshot(badV, &verr), string("v1212 snapshot4 rejects SGS_SNAPSHOT ") + badVersions[i]);
            vr.check(verr.find(string("unsupported snapshot version: ") + badVersions[i]) != string::npos,
                     string("v1212 snapshot4 version error for ") + badVersions[i] + ": " + verr);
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
    // 2e) 官方 FAQ 扩展矩阵、身份局矩阵、v1.2.13 AI 策略套件与 v1.2.14 深度审计套件
    runVerifyFaqRules(vr);
    runVerifyIdentity(vr);
    runVerifyAi(vr);
    runVerifyAudit(vr);
    runVerifyArch(vr);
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
            string error;
            std::vector<InputAction> recorded;
            // v1.4.0：正常路径走零开销静默输出（ScopedSilentOutput / NullStreambuf），不拼接巨型 transcript
            bool ok = runGameSilent(gameSeed, m, scripted, error, scripted ? &recorded : NULL);
            ++total;
            if (!ok) {
                // 失败重放：仍走 ScopedCoutCapture 保留完整复现日志 transcript.txt
                string transcript, capErr;
                std::vector<InputAction> recorded2;
                runGameCaptured(gameSeed, m, scripted, transcript, capErr, scripted ? &recorded2 : NULL);
                if (scripted && recorded.empty()) recorded = recorded2;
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

int runBench(const string& modeArg, int games, uint64_t masterSeed, bool omniscient) {
    vector<int> modes;
    if (modeArg == "all") {
        for (int i = 0; i < ModeRegistry::count(); ++i) modes.push_back(i);
    } else {
        int m = modeFromKey(modeArg);
        if (m < 0) { std::cerr << "invalid --mode: " << modeArg << "\n"; return 2; }
        modes.push_back(m);
    }
    if (games <= 0) { std::cerr << "--games must be > 0\n"; return 2; }

    auto totalT0 = std::chrono::steady_clock::now();
    long long totalGames = 0;
    std::cout << "=== sgs_selftest --bench (games/mode=" << games
              << ", mode=" << modeArg
              << ", seed=" << masterSeed
              << ", omniscient=" << (omniscient ? "true" : "false") << ") ===\n";
    std::cout << std::fixed << std::setprecision(1);

    for (size_t mi = 0; mi < modes.size(); ++mi) {
        int m = modes[mi];
        auto modeT0 = std::chrono::steady_clock::now();
        int winA = 0, winB = 0, winC = 0, draws = 0;
        long long sumTurns = 0;
        for (int i = 0; i < games; ++i) {
            uint64_t gameSeed = deriveSeed(deriveSeed(masterSeed, (uint64_t)(m + 1)), (uint64_t)(i + 1));
            ScopedSilentOutput cap;
            try {
                Game game(gameSeed);
                game.modePreset = true;
                game.setMode(ModeRegistry::get(m));
                game.forceAllAI = true;
                game.p1->isAI = true;
                game.p2->isAI = true;
                game.omniscientAI = omniscient;
                Player* winner = game.run();
                sumTurns += game.loopRounds;
                if (m == 0 || m == 1) {
                    if (winner == game.p1) ++winA;
                    else if (winner == game.p2) ++winB;
                    else ++draws;
                } else if (m == 2) {
                    if (winner != NULL && winner->team == 0) ++winA;
                    else if (winner != NULL && winner->team == 1) ++winB;
                    else ++draws;
                } else {
                    int iw = game.identityWinner();
                    if (iw == IDW_LORD_SIDE) ++winA;
                    else if (iw == IDW_REBELS) ++winB;
                    else if (iw == IDW_RENEGADE) ++winC;
                    else ++draws;
                }
            } catch (const InvariantViolation& e) {
                std::cerr << "BENCH FAILURE mode=" << modeKey(m) << " game=" << i
                          << " seed=" << gameSeed << " InvariantViolation: " << e.what() << "\n";
                return 1;
            } catch (const std::exception& e) {
                std::cerr << "BENCH FAILURE mode=" << modeKey(m) << " game=" << i
                          << " seed=" << gameSeed << " std::exception: " << e.what() << "\n";
                return 1;
            } catch (...) {
                std::cerr << "BENCH FAILURE mode=" << modeKey(m) << " game=" << i
                          << " seed=" << gameSeed << " unknown exception\n";
                return 1;
            }
            ++totalGames;
        }
        auto modeT1 = std::chrono::steady_clock::now();
        long long modeMs = std::chrono::duration_cast<std::chrono::milliseconds>(modeT1 - modeT0).count();
        double avgTurns = (double)sumTurns / (double)games;
        double pctA = 100.0 * (double)winA / (double)games;
        double pctB = 100.0 * (double)winB / (double)games;
        double pctC = 100.0 * (double)winC / (double)games;
        double pctD = 100.0 * (double)draws / (double)games;
        std::cout << "  [" << std::left << std::setw(9) << modeKey(m) << std::right << "] "
                  << "games=" << games << " | ";
        if (m == 0 || m == 1) {
            std::cout << "P1(first)=" << winA << " (" << pctA << "%) "
                      << "P2(second)=" << winB << " (" << pctB << "%) "
                      << "draw=" << draws << " (" << pctD << "%)";
        } else if (m == 2) {
            std::cout << "Blue(1/4)=" << winA << " (" << pctA << "%) "
                      << "Red(2/3)=" << winB << " (" << pctB << "%) "
                      << "draw=" << draws << " (" << pctD << "%)";
        } else {
            std::cout << "LordSide=" << winA << " (" << pctA << "%) "
                      << "Rebels=" << winB << " (" << pctB << "%) "
                      << "Renegade=" << winC << " (" << pctC << "%) "
                      << "draw=" << draws << " (" << pctD << "%)";
        }
        std::cout << " | avgTurns=" << avgTurns << " | " << modeMs << " ms\n";
    }
    auto totalT1 = std::chrono::steady_clock::now();
    long long totalMs = std::chrono::duration_cast<std::chrono::milliseconds>(totalT1 - totalT0).count();
    std::cout << "bench OK: " << totalGames << " games total, " << totalMs << " ms\n";
    return 0;
}

// ==================== 镜像对称 A/B 评测 --bench-ab（v1.4.0） ====================
// 对每个派生种子跑镜像两局（局 A：高手在 1 号位/蓝队；局 B：完全同种子同选将同发牌，仅互换双方难度配置），
// 消除先手与选将随机方差，用硬数据验证 AI_TACTICAL 相对 AI_CASUAL / AI_STANDARD 的实力梯度。
int runBenchAb(const string& modeArg, int games, uint64_t masterSeed) {
    int m = modeFromKey(modeArg);
    if (m != 0 && m != 2) { std::cerr << "--bench-ab supports --mode duel|team\n"; return 2; }
    if (games <= 0) { std::cerr << "--games must be > 0\n"; return 2; }
    bool team = (m == 2);
    auto totalT0 = std::chrono::steady_clock::now();
    struct AbOutcome { int strongWins = 0; int weakWins = 0; int draws = 0; };
    AbOutcome outs[2];
    auto runOne = [&](uint64_t gameSeed, AiDifficulty strongDiff, AiDifficulty weakDiff,
                      bool strongIsSeat1, string& err) -> int {
        // 返回 1=高手方胜 2=弱方胜 0=平局 -1=异常
        try {
            ScopedSilentOutput silent;
            Game game(gameSeed);
            game.modePreset = true;
            game.setMode(ModeRegistry::get(m));
            game.forceAllAI = true;
            game.p1->isAI = true;
            game.p2->isAI = true;
            AiDifficulty blue = strongIsSeat1 ? strongDiff : weakDiff;
            AiDifficulty red = strongIsSeat1 ? weakDiff : strongDiff;
            if (team) {
                // setupTeamSeats 按 seatOrder 下标应用预设：0=1号位/蓝, 1=2号位/红, 2=3号位/红, 3=4号位/蓝
                AiDifficulty preset[4] = { blue, red, red, blue };
                game.seatDifficultyPreset.assign(preset, preset + 4);
            } else {
                game.p1->aiDifficulty = blue;
                game.p2->aiDifficulty = red;
            }
            Player* winner = game.run();
            int winnerSide = -1;
            if (winner != NULL) {
                if (team) winnerSide = (winner->team == 0) ? 0 : 1;
                else winnerSide = (winner == game.p1) ? 0 : 1;
            }
            if (winnerSide < 0) return 0;
            bool strongWon = strongIsSeat1 ? (winnerSide == 0) : (winnerSide == 1);
            return strongWon ? 1 : 2;
        } catch (const InvariantViolation& e) {
            err = string("InvariantViolation: ") + e.what(); return -1;
        } catch (const std::exception& e) {
            err = string("std::exception: ") + e.what(); return -1;
        } catch (...) {
            err = "unknown exception"; return -1;
        }
    };
    const AiDifficulty strong = AI_TACTICAL;
    const AiDifficulty weaks[2] = { AI_CASUAL, AI_STANDARD };
    const char* labels[2] = { "TACTICAL vs CASUAL", "TACTICAL vs STANDARD" };
    long long totalGames = 0;
    for (int i = 0; i < games; ++i) {
        uint64_t gameSeed = deriveSeed(deriveSeed(masterSeed, (uint64_t)(m + 1)), (uint64_t)(i + 1));
        for (int w = 0; w < 2; ++w) {
            for (int side = 0; side < 2; ++side) {
                string err;
                int r = runOne(gameSeed, strong, weaks[w], side == 0, err);
                if (r < 0) {
                    std::cerr << "BENCH-AB FAILURE mode=" << modeKey(m) << " game=" << i
                              << " seed=" << gameSeed << " " << err << "\n";
                    return 1;
                }
                if (r == 1) outs[w].strongWins++;
                else if (r == 2) outs[w].weakWins++;
                else outs[w].draws++;
                ++totalGames;
            }
        }
    }
    auto totalT1 = std::chrono::steady_clock::now();
    long long totalMs = std::chrono::duration_cast<std::chrono::milliseconds>(totalT1 - totalT0).count();
    std::cout << "=== sgs_selftest --bench-ab (mirrored paired, games/pair=" << games
              << ", mode=" << modeKey(m) << ", seed=" << masterSeed << ") ===\n";
    std::cout << std::fixed << std::setprecision(1);
    for (int w = 0; w < 2; ++w) {
        int n = outs[w].strongWins + outs[w].weakWins + outs[w].draws;
        double rate = (n > 0) ? 100.0 * outs[w].strongWins / n : 0.0;
        int net = outs[w].strongWins - outs[w].weakWins;
        std::cout << "  [" << labels[w] << "] strongWins=" << outs[w].strongWins << " (" << rate << "%)"
                  << " weakWins=" << outs[w].weakWins << " draw=" << outs[w].draws
                  << " netDiff=" << (net >= 0 ? "+" : "") << net << " / " << n << " games\n";
    }
    std::cout << "bench-ab OK: " << totalGames << " games total, " << totalMs << " ms\n";
    return 0;
}

void printUsage() {
    std::cout << "sgs_selftest - deterministic fuzz / replay / bench / invariant oracle\n"
              << "Usage:\n"
              << "  sgs_selftest --verify\n"
              << "  sgs_selftest --fuzz [--games N] [--mode all|duel|barrage|team|identity5|identity8] [--policy ai|script] [--seed S] [--out DIR]\n"
              << "  sgs_selftest --bench [--games N] [--mode all|duel|barrage|team|identity5|identity8] [--seed S] [--omniscient]\n"
              << "  sgs_selftest --bench-ab [--games N] [--mode duel|team] [--seed S]   (mirrored difficulty A/B)\n"
              << "  sgs_selftest --replay <gameSeedDecimal> [--mode duel|barrage|team|identity5|identity8] [--policy ai|script] [--out DIR]\n";
}

} // namespace

int main(int argc, char** argv) {
    if (argc <= 1) { printUsage(); return 0; }
    bool doVerify = false;
    bool doFuzz = false;
    bool doBench = false;
    bool doBenchAb = false;
    bool doReplay = false;
    bool modeSet = false;
    bool omniscient = false;
    bool gamesSet = false;
    bool seedSet = false;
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
        else if (a == "--bench") doBench = true;
        else if (a == "--bench-ab") doBenchAb = true;
        else if (a == "--omniscient") omniscient = true;
        else if (a == "--replay") {
            doReplay = true;
            if (i + 1 >= argc) { std::cerr << "--replay requires <gameSeed>\n"; return 2; }
            replaySeed = std::strtoull(argv[++i], NULL, 10);
        } else if (a == "--games" && i + 1 < argc) { games = std::atoi(argv[++i]); gamesSet = true; }
        else if (a == "--mode" && i + 1 < argc) { modeArg = argv[++i]; modeSet = true; }
        else if (a == "--policy" && i + 1 < argc) policyArg = argv[++i];
        else if (a == "--seed" && i + 1 < argc) { seed = std::strtoull(argv[++i], NULL, 10); seedSet = true; }
        else if (a == "--out" && i + 1 < argc) outDir = argv[++i];
        else if (a == "--help" || a == "-h") { printUsage(); return 0; }
        else { std::cerr << "unknown/invalid argument: " << a << "\n"; printUsage(); return 2; }
    }
    if (doVerify) return runVerify();
    if (doBench) {
        if (!gamesSet) games = 100;
        if (!seedSet) seed = 20261300ULL;
        if (modeArg != "all" && modeFromKey(modeArg) < 0) {
            std::cerr << "invalid --mode: " << modeArg << "\n"; return 2;
        }
        return runBench(modeArg, games, seed, omniscient);
    }
    if (doBenchAb) {
        if (!gamesSet) games = 200;
        if (!seedSet) seed = 20261400ULL;
        return runBenchAb(modeSet ? modeArg : string("duel"), games, seed);
    }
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
