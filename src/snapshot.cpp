// ==================== 状态快照 / 恢复（Snapshot / Restore） ====================
// 设计目标：
//   · 纯标准库、无第三方依赖；文本格式可读、可 diff、跨平台字节一致；
//   · parse-don't-validate：先完整解析到临时结构并校验，再整体覆盖 Game 状态；
//   · 加载完成后立即执行 validateInvariants（牌数守恒 / uid 唯一 / 账本 / 明牌记忆），
//     不满足即视为损坏快照并返回 false；
//   · 快照粒度：完整回合边界（Game::runLoop 每次调用 turnBoundaryHook 时）。
//     该时刻没有任何规则结算栈在运行，恢复后从下一座位继续 runLoop 即可逐字节复现后续对局。
// 版本：SGS_SNAPSHOT 5（v1.4.0：在 v4 键值格式基础上，pflags 新增 aiDifficulty 字段持久化 3 档 AI 难度
//       ∈ {0 休闲, 1 标准, 2 高手}；g 行 18 键与 pflags 其余 25 键格式不变。旧版本 1/2/3/4 与未来版本均被拒绝）。
#include "game.h"
#include <climits>
#include <iomanip>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

namespace {

struct SnapPlayerData {
    string name;
    int generalIdx = 0;
    bool isAI = false;
    int hp = 1, maxHp = 1;
    int seat = 0, team = 0, distMod = 0, defDistMod = 0;
    int identity = 0;
    bool isLord = false;
    int lordStance = 0;
    bool hasUsedJiu = false, isJiuActive = false, luoyiActive = false;
    bool usedShaThisTurn = false;
    int aiDifficulty = 2; // AI 难度（默认 AI_TACTICAL）
    int rendenGiven = 0;
    bool rendenHealed = false, jieyinUsed = false, qingnangUsed = false;
    bool lijianUsed = false, fanjianUsed = false, jijiangTried = false;
    int aiTriedMask = 0, shaUsedCount = 0;
    bool zhihengUsed = false, chained = false, ignoreArmorNow = false;
    bool isDead = false, handFresh = false;
    int shownCount = 0, totalDrawn = 0, totalUsed = 0, gainedCount = 0;
    int leftByType[CARD_TYPE_COUNT];
    int consumedByType[CARD_TYPE_COUNT];
    std::optional<Card> weapon, armor, offMount, defMount;
    std::vector<Card> hand, judge, known;
    std::vector<int> knownOwnerSeat;
    SnapPlayerData() {
        for (int i = 0; i < CARD_TYPE_COUNT; ++i) { leftByType[i] = 0; consumedByType[i] = 0; }
    }
};

struct SnapGameData {
    uint64_t rngS[4] = { 0, 0, 0, 0 };
    int turnNo = 0, loopIdx = 0, loopRounds = 0;
    bool skipDrawPhase = false, skipPlayPhase = false, chainLock = false;
    bool teamMode = false, deckWithMounts = false, forceAllAI = false, modePreset = false;
    int forcedPickIdx = -1, nextCardUid = 1, modeIdx = 0;
    bool hasDamageCard = false;
    Card damageCard;
    int currentTurnSeat = 0, currentDamageSourceSeat = 0, lordSeat = 0;
    bool omniscientAI = false;
    std::vector<Card> drawPile, discardPile;
    std::vector<SnapPlayerData> players;
};

void writeCard(ostringstream& os, const Card& c) {
    os << (int)c.type << ' ' << c.suit << ' ' << c.point << ' ' << c.attr << ' '
       << c.physType << ' ' << c.uid << ' ' << (c.red ? 1 : 0);
}

// 解析一行中的 7 个牌字段；成功返回 true
bool readCardFields(istringstream& is, Card& c, string& err) {
    int type = 0, suit = 0, point = 0, attr = 0, phys = 0, uid = 0, red = 0;
    if (!(is >> type >> suit >> point >> attr >> phys >> uid >> red)) { err = "card fields missing"; return false; }
    if (type < 0 || type >= CARD_TYPE_COUNT) { err = "card type out of range"; return false; }
    if (suit < -1 || suit > 3) { err = "card suit out of range"; return false; }
    if (point < 0 || point > 13) { err = "card point out of range"; return false; }
    if (attr < 0 || attr > 2) { err = "card attr out of range"; return false; }
    if (phys < -1 || phys >= CARD_TYPE_COUNT) { err = "card physType out of range"; return false; }
    if (uid < 0) { err = "card uid out of range"; return false; }
    if (red != 0 && red != 1) { err = "card red flag invalid"; return false; }
    c = Card((CardType)type, suit, point, attr);
    c.physType = phys;
    c.uid = uid;
    c.red = (red != 0);
    c.name = cardNameOf(c.type, c.attr);
    return true;
}

// ==================== 键值字段读写辅助（v1.2.12 SGS_SNAPSHOT 4） ====================
// g 行与 pflags 行使用自描述的 key=value 字段，替代易错的位置下标数组（旧 int b[20]）：
//   · 写入统一经 KvOut：按调用顺序输出 ` key=value`，布尔输出 0/1；
//   · 读取统一经 KvIn：解析为 map 并记录已消费键：
//       - 每个 token 必须是 key=value（键/值非空、值中不含 '='），否则报错；
//       - 同一键重复出现立即报错（duplicate field）；未知键由 finish() 报错（unknown field）；
//       - 必填键缺失由 readInt/readBool 报错（missing field）；
//       - 布尔字段严格限定 "0"/"1"；整型字段严格十进制解析（拒绝非数字/溢出）。
class KvOut {
public:
    explicit KvOut(const char* kw) { os << kw; }
    void i(const char* key, int v) { os << ' ' << key << '=' << v; }
    void u64(const char* key, unsigned long long v) { os << ' ' << key << '=' << v; }
    void b(const char* key, bool v) { os << ' ' << key << '=' << (v ? 1 : 0); }
    std::string str() const { return os.str(); }
private:
    std::ostringstream os;
};

bool parseStrictLongLong(const std::string& s, long long& out) {
    if (s.empty()) return false;
    size_t i = 0;
    bool neg = false;
    if (s[i] == '-') { neg = true; ++i; if (i >= s.size()) return false; }
    const unsigned long long posLimit = 9223372036854775807ULL;
    const unsigned long long negLimit = posLimit + 1ULL;
    const unsigned long long limit = neg ? negLimit : posLimit;
    unsigned long long acc = 0;
    for (; i < s.size(); ++i) {
        char ch = s[i];
        if (ch < '0' || ch > '9') return false;
        unsigned d = (unsigned)(ch - '0');
        if (acc > (limit - d) / 10ULL) return false;
        acc = acc * 10ULL + d;
    }
    if (neg) out = (acc == negLimit) ? (-9223372036854775807LL - 1LL) : -(long long)acc;
    else out = (long long)acc;
    return true;
}

class KvIn {
public:
    bool parse(istringstream& is, const std::string& ctx, std::string& err) {
        vals.clear();
        used.clear();
        std::string tok;
        while (is >> tok) {
            size_t eq = tok.find('=');
            if (eq == std::string::npos || eq == 0 || eq == tok.size() - 1 || tok.find('=', eq + 1) != std::string::npos) {
                err = ctx + ": field is not key=value: " + tok;
                return false;
            }
            std::string k = tok.substr(0, eq);
            std::string v = tok.substr(eq + 1);
            if (vals.count(k) != 0) {
                err = ctx + ": duplicate field: " + k;
                return false;
            }
            vals[k] = v;
        }
        return true;
    }
    bool readInt(const char* key, int& out, const std::string& ctx, std::string& err) {
        std::map<std::string, std::string>::const_iterator it = vals.find(key);
        if (it == vals.end()) { err = ctx + ": missing field: " + key; return false; }
        used.insert(key);
        long long v = 0;
        if (!parseStrictLongLong(it->second, v) || v < (long long)INT_MIN || v > (long long)INT_MAX) {
            err = ctx + ": field " + key + " is not a valid integer: " + it->second;
            return false;
        }
        out = (int)v;
        return true;
    }
    bool readBool(const char* key, bool& out, const std::string& ctx, std::string& err) {
        std::map<std::string, std::string>::const_iterator it = vals.find(key);
        if (it == vals.end()) { err = ctx + ": missing field: " + key; return false; }
        used.insert(key);
        if (it->second != "0" && it->second != "1") {
            if (std::string(key) == "omniscientAI") err = ctx + ": omniscientAI flag must be 0/1";
            else err = ctx + ": field " + key + " must be 0/1";
            return false;
        }
        out = (it->second == "1");
        return true;
    }
    bool finish(const std::string& ctx, std::string& err) const {
        for (std::map<std::string, std::string>::const_iterator it = vals.begin(); it != vals.end(); ++it) {
            if (used.count(it->first) == 0) {
                err = ctx + ": unknown field: " + it->first;
                return false;
            }
        }
        return true;
    }
private:
    std::map<std::string, std::string> vals;
    std::set<std::string> used;
};

} // namespace

string Game::saveSnapshot() const {
    ostringstream os;
    os << "SGS_SNAPSHOT 5\n";
    os << "rng " << rng.s[0] << ' ' << rng.s[1] << ' ' << rng.s[2] << ' ' << rng.s[3] << "\n";
    int modeIdx = 0;
    for (int i = 0; i < ModeRegistry::count(); ++i) {
        if (ModeRegistry::get(i) == mode) { modeIdx = i; break; }
    }
    auto seatOf = [this](Player* p) -> int {
        if (p == NULL) return 0;
        for (size_t i = 0; i < seatOrder.size(); ++i) if (seatOrder[i] == p) return (int)i + 1;
        return 0;
    };
    KvOut gv("g");
    gv.i("turnNo", turnNo);
    gv.i("loopIdx", loopIdx);
    gv.i("loopRounds", loopRounds);
    gv.b("skipDrawPhase", skipDrawPhase);
    gv.b("skipPlayPhase", skipPlayPhase);
    gv.b("chainLock", chainLock);
    gv.b("teamMode", teamMode);
    gv.b("deckWithMounts", deckWithMounts);
    gv.b("forceAllAI", forceAllAI);
    gv.b("modePreset", modePreset);
    gv.i("forcedPickIdx", forcedPickIdx);
    gv.i("nextCardUid", nextCardUid);
    gv.i("modeIdx", modeIdx);
    gv.b("hasDamageCard", hasDamageCard);
    gv.i("currentTurnSeat", seatOf(currentTurnPlayer));
    gv.i("currentDamageSourceSeat", seatOf(currentDamageSource));
    gv.i("lordSeat", seatOf(lordPlayer));
    gv.b("omniscientAI", omniscientAI);
    os << gv.str() << "\n";
    os << "damagecard ";
    writeCard(os, currentDamageCard);
    os << "\n";
    os << "drawpile " << drawPile.size() << "\n";
    for (size_t i = 0; i < drawPile.size(); ++i) { os << "card "; writeCard(os, drawPile[i]); os << "\n"; }
    os << "discardpile " << discardPile.size() << "\n";
    for (size_t i = 0; i < discardPile.size(); ++i) { os << "card "; writeCard(os, discardPile[i]); os << "\n"; }
    os << "seats " << seatOrder.size() << "\n";
    for (size_t s = 0; s < seatOrder.size(); ++s) {
        const Player* p = seatOrder[s];
        os << "player " << std::quoted(p->name) << "\n";
        int gi = 0;
        for (int i = 0; i < GeneralRegistry::count(); ++i) {
            if (GeneralRegistry::get(i) == p->general) { gi = i; break; }
        }
        os << "pattr " << gi << ' ' << (p->isAI ? 1 : 0) << ' ' << p->hp << ' ' << p->maxHp << ' '
           << p->seat << ' ' << p->team << ' ' << p->distMod << ' ' << p->defDistMod << "\n";
        KvOut pv("pflags");
        pv.i("identity", (int)p->identity);
        pv.b("isLord", p->isLord);
        pv.b("hasUsedJiu", p->hasUsedJiu);
        pv.b("isJiuActive", p->isJiuActive);
        pv.b("luoyiActive", p->luoyiActive);
        pv.b("usedShaThisTurn", p->usedShaThisTurn);
        pv.i("rendenGiven", p->rendenGiven);
        pv.b("rendenHealed", p->rendenHealed);
        pv.b("jieyinUsed", p->jieyinUsed);
        pv.b("qingnangUsed", p->qingnangUsed);
        pv.b("lijianUsed", p->lijianUsed);
        pv.b("fanjianUsed", p->fanjianUsed);
        pv.b("jijiangTried", p->jijiangTried);
        pv.i("aiTriedMask", p->aiTriedMask);
        pv.i("shaUsedCount", p->shaUsedCount);
        pv.b("zhihengUsed", p->zhihengUsed);
        pv.b("chained", p->chained);
        pv.b("ignoreArmorNow", p->ignoreArmorNow);
        pv.b("isDead", p->isDead);
        pv.b("handFresh", p->handFresh);
        pv.i("shownCount", p->shownCount);
        pv.i("totalDrawn", p->totalDrawn);
        pv.i("totalUsed", p->totalUsed);
        pv.i("gainedCount", p->gainedCount);
        pv.i("lordStance", p->lordStance);
        pv.i("aiDifficulty", (int)p->aiDifficulty);
        os << pv.str() << "\n";
        os << "pcounts";
        for (int t = 0; t < CARD_TYPE_COUNT; ++t) os << ' ' << p->leftByType[t];
        os << "\n";
        os << "pcounts";
        for (int t = 0; t < CARD_TYPE_COUNT; ++t) os << ' ' << p->consumedByType[t];
        os << "\n";
        const std::optional<Card>* slots[4] = { &p->weapon, &p->armor, &p->offMount, &p->defMount };
        for (int k = 0; k < 4; ++k) {
            os << "equip " << k << ' ' << (slots[k]->has_value() ? 1 : 0) << ' ';
            writeCard(os, slots[k]->has_value() ? **slots[k] : Card());
            os << "\n";
        }
        os << "hand " << p->handCards.size() << "\n";
        for (size_t i = 0; i < p->handCards.size(); ++i) { os << "card "; writeCard(os, p->handCards[i]); os << "\n"; }
        os << "judge " << p->judgeArea.size() << "\n";
        for (size_t i = 0; i < p->judgeArea.size(); ++i) { os << "card "; writeCard(os, p->judgeArea[i]); os << "\n"; }
        os << "known " << p->knownOppHand.size() << "\n";
        for (size_t i = 0; i < p->knownOppHand.size(); ++i) {
            os << "knowncard ";
            writeCard(os, p->knownOppHand[i]);
            os << ' ' << seatOf((i < p->knownOppOwner.size()) ? p->knownOppOwner[i] : NULL) << "\n";
        }
    }
    return os.str();
}

bool Game::loadSnapshot(const string& text, string* error) {
    auto fail = [&](const string& msg) {
        if (error != NULL) *error = msg;
        return false;
    };
    vector<string> lines;
    {
        size_t start = 0;
        while (start <= text.size()) {
            size_t nl = text.find('\n', start);
            string line = (nl == string::npos) ? text.substr(start) : text.substr(start, nl - start);
            if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
            if (nl == string::npos) { if (!line.empty()) lines.push_back(line); break; }
            if (!line.empty()) lines.push_back(line);
            start = nl + 1;
        }
    }
    size_t pos = 0;
    auto next = [&](istringstream& is) -> bool {
        if (pos >= lines.size()) return false;
        is.clear();
        is.str(lines[pos++]);
        return true;
    };
    auto expect = [&](const char* kw, istringstream& is) -> bool {
        if (!next(is)) return false;
        string k;
        return (is >> k) && k == kw;
    };

    SnapGameData d;
    int version = 0;
    {
        istringstream is;
        if (!expect("SGS_SNAPSHOT", is) || !(is >> version)) return fail("bad snapshot header");
        if (version != 5) return fail("unsupported snapshot version: " + to_string(version));
    }
    {
        istringstream is;
        if (!expect("rng", is) || !(is >> d.rngS[0] >> d.rngS[1] >> d.rngS[2] >> d.rngS[3]))
            return fail("bad rng line");
    }
    {
        istringstream is;
        if (!expect("g", is)) return fail("missing g line");
        KvIn kv;
        string kerr;
        if (!kv.parse(is, "g", kerr)) return fail(kerr);
        bool ok = true;
        ok = ok && kv.readInt("turnNo", d.turnNo, "g", kerr);
        ok = ok && kv.readInt("loopIdx", d.loopIdx, "g", kerr);
        ok = ok && kv.readInt("loopRounds", d.loopRounds, "g", kerr);
        ok = ok && kv.readBool("skipDrawPhase", d.skipDrawPhase, "g", kerr);
        ok = ok && kv.readBool("skipPlayPhase", d.skipPlayPhase, "g", kerr);
        ok = ok && kv.readBool("chainLock", d.chainLock, "g", kerr);
        ok = ok && kv.readBool("teamMode", d.teamMode, "g", kerr);
        ok = ok && kv.readBool("deckWithMounts", d.deckWithMounts, "g", kerr);
        ok = ok && kv.readBool("forceAllAI", d.forceAllAI, "g", kerr);
        ok = ok && kv.readBool("modePreset", d.modePreset, "g", kerr);
        ok = ok && kv.readInt("forcedPickIdx", d.forcedPickIdx, "g", kerr);
        ok = ok && kv.readInt("nextCardUid", d.nextCardUid, "g", kerr);
        ok = ok && kv.readInt("modeIdx", d.modeIdx, "g", kerr);
        ok = ok && kv.readBool("hasDamageCard", d.hasDamageCard, "g", kerr);
        ok = ok && kv.readInt("currentTurnSeat", d.currentTurnSeat, "g", kerr);
        ok = ok && kv.readInt("currentDamageSourceSeat", d.currentDamageSourceSeat, "g", kerr);
        ok = ok && kv.readInt("lordSeat", d.lordSeat, "g", kerr);
        ok = ok && kv.readBool("omniscientAI", d.omniscientAI, "g", kerr);
        if (!ok) return fail(kerr);
        if (d.turnNo < 0) return fail("g: turnNo out of range");
        if (d.loopIdx < 0) return fail("g: loopIdx out of range");
        if (d.loopRounds < 0) return fail("g: loopRounds out of range");
        if (d.forcedPickIdx < -1) return fail("g: forcedPickIdx out of range");
        if (d.nextCardUid < 1) return fail("g: nextCardUid out of range");
        if (d.modeIdx < 0 || d.modeIdx >= ModeRegistry::count()) return fail("g: mode index out of range");
        if (!kv.finish("g", kerr)) return fail(kerr);
    }
    {
        istringstream is;
        if (!expect("damagecard", is)) return fail("missing damagecard line");
        string err;
        if (!readCardFields(is, d.damageCard, err)) return fail("damagecard: " + err);
    }
    auto readPile = [&](const char* kw, vector<Card>& pile) -> bool {
        istringstream is;
        if (!expect(kw, is)) return fail(string("missing ") + kw + " line");
        long long n = -1;
        if (!(is >> n) || n < 0 || n > 100000) return fail(string("bad ") + kw + " size");
        pile.reserve((size_t)n);
        for (long long i = 0; i < n; ++i) {
            istringstream cs;
            if (!expect("card", cs)) return fail(string(kw) + ": missing card line");
            Card c; string err;
            if (!readCardFields(cs, c, err)) return fail(string(kw) + ": " + err);
            pile.push_back(c);
        }
        return true;
    };
    if (!readPile("drawpile", d.drawPile)) return false;
    if (!readPile("discardpile", d.discardPile)) return false;
    int seatN = 0;
    {
        istringstream is;
        if (!expect("seats", is) || !(is >> seatN) || seatN < 1 || seatN > 16)
            return fail("bad seats line");
    }
    d.players.resize((size_t)seatN);
    for (int s = 0; s < seatN; ++s) {
        SnapPlayerData& p = d.players[s];
        {
            istringstream is;
            if (!expect("player", is) || !(is >> std::quoted(p.name))) return fail("bad player line");
            if (p.name.empty()) return fail("empty player name");
        }
        {
            istringstream is;
            int ai = 0;
            if (!expect("pattr", is)) return fail("missing pattr line");
            if (!(is >> p.generalIdx >> ai >> p.hp >> p.maxHp >> p.seat >> p.team >> p.distMod >> p.defDistMod))
                return fail("bad pattr fields");
            if (p.generalIdx < 0 || p.generalIdx >= GeneralRegistry::count()) return fail("general index out of range");
            p.isAI = (ai != 0);
            if (p.seat != s + 1) return fail("seat numbers must be consecutive from 1");
        }
        {
            istringstream is;
            if (!expect("pflags", is)) return fail("missing pflags line");
            KvIn kv;
            string kerr;
            if (!kv.parse(is, "pflags", kerr)) return fail(kerr);
            int id = 0;
            bool ok = true;
            ok = ok && kv.readInt("identity", id, "pflags", kerr);
            ok = ok && kv.readBool("isLord", p.isLord, "pflags", kerr);
            ok = ok && kv.readBool("hasUsedJiu", p.hasUsedJiu, "pflags", kerr);
            ok = ok && kv.readBool("isJiuActive", p.isJiuActive, "pflags", kerr);
            ok = ok && kv.readBool("luoyiActive", p.luoyiActive, "pflags", kerr);
            ok = ok && kv.readBool("usedShaThisTurn", p.usedShaThisTurn, "pflags", kerr);
            ok = ok && kv.readInt("rendenGiven", p.rendenGiven, "pflags", kerr);
            ok = ok && kv.readBool("rendenHealed", p.rendenHealed, "pflags", kerr);
            ok = ok && kv.readBool("jieyinUsed", p.jieyinUsed, "pflags", kerr);
            ok = ok && kv.readBool("qingnangUsed", p.qingnangUsed, "pflags", kerr);
            ok = ok && kv.readBool("lijianUsed", p.lijianUsed, "pflags", kerr);
            ok = ok && kv.readBool("fanjianUsed", p.fanjianUsed, "pflags", kerr);
            ok = ok && kv.readBool("jijiangTried", p.jijiangTried, "pflags", kerr);
            ok = ok && kv.readInt("aiTriedMask", p.aiTriedMask, "pflags", kerr);
            ok = ok && kv.readInt("shaUsedCount", p.shaUsedCount, "pflags", kerr);
            ok = ok && kv.readBool("zhihengUsed", p.zhihengUsed, "pflags", kerr);
            ok = ok && kv.readBool("chained", p.chained, "pflags", kerr);
            ok = ok && kv.readBool("ignoreArmorNow", p.ignoreArmorNow, "pflags", kerr);
            ok = ok && kv.readBool("isDead", p.isDead, "pflags", kerr);
            ok = ok && kv.readBool("handFresh", p.handFresh, "pflags", kerr);
            ok = ok && kv.readInt("shownCount", p.shownCount, "pflags", kerr);
            ok = ok && kv.readInt("totalDrawn", p.totalDrawn, "pflags", kerr);
            ok = ok && kv.readInt("totalUsed", p.totalUsed, "pflags", kerr);
            ok = ok && kv.readInt("gainedCount", p.gainedCount, "pflags", kerr);
            ok = ok && kv.readInt("lordStance", p.lordStance, "pflags", kerr);
            ok = ok && kv.readInt("aiDifficulty", p.aiDifficulty, "pflags", kerr);
            if (!ok) return fail(kerr);
            if (id < (int)ID_NONE || id > (int)ID_RENEGADE) return fail("pflags: identity out of range");
            if (p.lordStance < -100 || p.lordStance > 100) return fail("pflags: lordStance out of range");
            if (p.aiDifficulty < (int)AI_CASUAL || p.aiDifficulty > (int)AI_TACTICAL)
                return fail("pflags: aiDifficulty out of range");
            if (p.rendenGiven < 0) return fail("pflags: rendenGiven must be non-negative");
            if (p.aiTriedMask < 0) return fail("pflags: aiTriedMask must be non-negative");
            if (p.shaUsedCount < 0) return fail("pflags: shaUsedCount must be non-negative");
            if (p.shownCount < -1) return fail("pflags: shownCount out of range");
            if (p.totalDrawn < 0 || p.totalUsed < 0 || p.gainedCount < 0)
                return fail("pflags: ledger counters must be non-negative");
            if (!kv.finish("pflags", kerr)) return fail(kerr);
            p.identity = id;
        }
        for (int arr = 0; arr < 2; ++arr) {
            istringstream is;
            if (!expect("pcounts", is)) return fail("missing pcounts line");
            for (int t = 0; t < CARD_TYPE_COUNT; ++t) {
                int v = 0;
                if (!(is >> v)) return fail("pcounts truncated");
                if (v < 0) return fail("negative pcounts value");
                if (arr == 0) p.leftByType[t] = v; else p.consumedByType[t] = v;
            }
        }
        std::optional<Card>* slots[4] = { &p.weapon, &p.armor, &p.offMount, &p.defMount };
        for (int k = 0; k < 4; ++k) {
            istringstream is;
            if (!expect("equip", is)) return fail("missing equip line");
            int slot = -1, has = 0;
            if (!(is >> slot >> has) || slot != k) return fail("bad equip slot");
            if (has != 0 && has != 1) return fail("equip flag must be 0/1");
            Card c; string err;
            if (!readCardFields(is, c, err)) return fail("equip: " + err);
            if (has == 1) *slots[k] = c; else slots[k]->reset();
        }
        auto readCardBlock = [&](const char* kw, vector<Card>& v) -> bool {
            istringstream is;
            if (!expect(kw, is)) return fail(string("missing ") + kw + " line");
            long long n = -1;
            if (!(is >> n) || n < 0 || n > 100000) return fail(string("bad ") + kw + " size");
            v.reserve((size_t)n);
            for (long long i = 0; i < n; ++i) {
                istringstream cs;
                if (!expect("card", cs)) return fail(string(kw) + ": missing card line");
                Card c; string err;
                if (!readCardFields(cs, c, err)) return fail(string(kw) + ": " + err);
                v.push_back(c);
            }
            return true;
        };
        if (!readCardBlock("hand", p.hand)) return false;
        if (!readCardBlock("judge", p.judge)) return false;
        {
            istringstream is;
            if (!expect("known", is)) return fail("missing known line");
            long long n = -1;
            if (!(is >> n) || n < 0 || n > 100000) return fail("bad known size");
            for (long long i = 0; i < n; ++i) {
                istringstream cs;
                if (!expect("knowncard", cs)) return fail("known: missing knowncard line");
                Card c; string err;
                if (!readCardFields(cs, c, err)) return fail("knowncard: " + err);
                int ownerSeat = 0;
                if (!(cs >> ownerSeat)) return fail("knowncard: missing owner seat");
                if (ownerSeat < 1 || ownerSeat > seatN) return fail("knowncard: owner seat out of range");
                if (ownerSeat == p.seat) return fail("knowncard: owner cannot be observer");
                p.known.push_back(c);
                p.knownOwnerSeat.push_back(ownerSeat);
            }
        }
    }
    if (d.currentTurnSeat < 0 || d.currentTurnSeat > seatN
        || d.currentDamageSourceSeat < 0 || d.currentDamageSourceSeat > seatN
        || d.lordSeat < 0 || d.lordSeat > seatN)
        return fail("player reference seat out of range");

    // ---------- 在临时 Game 中构建完整状态并校验，全部通过后才提交到 *this ----------
    // 这样解析失败 / 不变量校验失败时，目标 Game（含 turnBoundaryHook）逐字节保持不变。
    // v1.2.12：使用轻量 staging 构造（不创建默认 Player、不构建/洗牌牌堆），显著降低每次加载开销。
    Game staging(SnapshotStagingTag{});
    for (int s = 0; s < seatN; ++s) {
        const SnapPlayerData& sp = d.players[s];
        std::unique_ptr<Player> owned(new Player(sp.name, sp.maxHp, sp.isAI, &staging));
        Player* p = owned.get();
        p->hp = sp.hp;
        p->maxHp = sp.maxHp;
        p->seat = sp.seat;
        p->team = sp.team;
        p->distMod = sp.distMod;
        p->defDistMod = sp.defDistMod;
        p->identity = (Identity)sp.identity;
        p->isLord = sp.isLord;
        p->lordStance = sp.lordStance;
        p->aiDifficulty = (AiDifficulty)sp.aiDifficulty;
        p->hasUsedJiu = sp.hasUsedJiu;
        p->isJiuActive = sp.isJiuActive;
        p->luoyiActive = sp.luoyiActive;
        p->usedShaThisTurn = sp.usedShaThisTurn;
        p->rendenGiven = sp.rendenGiven;
        p->rendenHealed = sp.rendenHealed;
        p->jieyinUsed = sp.jieyinUsed;
        p->qingnangUsed = sp.qingnangUsed;
        p->lijianUsed = sp.lijianUsed;
        p->fanjianUsed = sp.fanjianUsed;
        p->jijiangTried = sp.jijiangTried;
        p->aiTriedMask = sp.aiTriedMask;
        p->shaUsedCount = sp.shaUsedCount;
        p->zhihengUsed = sp.zhihengUsed;
        p->chained = sp.chained;
        p->ignoreArmorNow = sp.ignoreArmorNow;
        p->isDead = sp.isDead;
        p->handFresh = sp.handFresh;
        p->shownCount = sp.shownCount;
        p->totalDrawn = sp.totalDrawn;
        p->totalUsed = sp.totalUsed;
        p->gainedCount = sp.gainedCount;
        for (int t = 0; t < CARD_TYPE_COUNT; ++t) {
            p->leftByType[t] = sp.leftByType[t];
            p->consumedByType[t] = sp.consumedByType[t];
        }
        p->weapon = sp.weapon;
        p->armor = sp.armor;
        p->offMount = sp.offMount;
        p->defMount = sp.defMount;
        p->handCards = sp.hand;
        p->judgeArea = sp.judge;
        p->knownOppHand = sp.known;
        p->general = GeneralRegistry::get(sp.generalIdx);
        p->game = &staging;
        if (s == 0) { staging.p1Owner = std::move(owned); staging.p1 = p; }
        else if (s == 1) { staging.p2Owner = std::move(owned); staging.p2 = p; }
        else { staging.extraOwners.push_back(std::move(owned)); }
        staging.seatOrder.push_back(p);
    }
    for (int s = 0; s < seatN; ++s) {
        Player* p = staging.seatOrder[s];
        p->knownOppOwner.clear();
        for (size_t i = 0; i < d.players[s].knownOwnerSeat.size(); ++i) {
            p->knownOppOwner.push_back(staging.seatOrder[(size_t)d.players[s].knownOwnerSeat[i] - 1]);
        }
    }
    for (int i = 0; i < 4; ++i) staging.rng.s[i] = d.rngS[i];
    staging.turnNo = d.turnNo;
    staging.loopIdx = d.loopIdx;
    staging.loopRounds = d.loopRounds;
    staging.skipDrawPhase = d.skipDrawPhase;
    staging.skipPlayPhase = d.skipPlayPhase;
    staging.chainLock = d.chainLock;
    staging.teamMode = d.teamMode;
    staging.deckWithMounts = d.deckWithMounts;
    staging.forceAllAI = d.forceAllAI;
    staging.modePreset = d.modePreset;
    staging.omniscientAI = d.omniscientAI;
    staging.forcedPickIdx = d.forcedPickIdx;
    staging.nextCardUid = d.nextCardUid;
    staging.mode = ModeRegistry::get(d.modeIdx);
    staging.hasDamageCard = d.hasDamageCard;
    staging.currentDamageCard = d.damageCard;
    staging.currentTurnPlayer = (d.currentTurnSeat > 0) ? staging.seatOrder[(size_t)d.currentTurnSeat - 1] : NULL;
    staging.currentDamageSource = (d.currentDamageSourceSeat > 0) ? staging.seatOrder[(size_t)d.currentDamageSourceSeat - 1] : NULL;
    staging.lordPlayer = (d.lordSeat > 0) ? staging.seatOrder[(size_t)d.lordSeat - 1] : NULL;
    staging.drawPile = d.drawPile;
    staging.discardPile = d.discardPile;
    computeCardCounts(staging.deckWithMounts, staging.cardNum, staging.cardNumTotal);

    string verr;
    if (!staging.validateInvariants(&verr)) {
        if (error != NULL) *error = "snapshot invariants: " + verr;
        return false;
    }

    // ---------- 校验通过：把 staging 的完整状态整体提交到 *this ----------
    p1Owner = std::move(staging.p1Owner);
    p2Owner = std::move(staging.p2Owner);
    p1 = p1Owner.get();
    p2 = p2Owner.get();
    extraOwners = std::move(staging.extraOwners);
    seatOrder = std::move(staging.seatOrder);
    for (size_t i = 0; i < seatOrder.size(); ++i) {
        if (seatOrder[i] != NULL) seatOrder[i]->game = this;
    }
    rng = staging.rng;
    turnNo = staging.turnNo;
    loopIdx = staging.loopIdx;
    loopRounds = staging.loopRounds;
    skipDrawPhase = staging.skipDrawPhase;
    skipPlayPhase = staging.skipPlayPhase;
    chainLock = staging.chainLock;
    teamMode = staging.teamMode;
    deckWithMounts = staging.deckWithMounts;
    forceAllAI = staging.forceAllAI;
    modePreset = staging.modePreset;
    omniscientAI = staging.omniscientAI;
    forcedPickIdx = staging.forcedPickIdx;
    nextCardUid = staging.nextCardUid;
    mode = staging.mode;
    hasDamageCard = staging.hasDamageCard;
    currentDamageCard = staging.currentDamageCard;
    currentTurnPlayer = (d.currentTurnSeat > 0) ? seatOrder[(size_t)d.currentTurnSeat - 1] : NULL;
    currentDamageSource = (d.currentDamageSourceSeat > 0) ? seatOrder[(size_t)d.currentDamageSourceSeat - 1] : NULL;
    lordPlayer = (d.lordSeat > 0) ? seatOrder[(size_t)d.lordSeat - 1] : NULL;
    drawPile = std::move(staging.drawPile);
    discardPile = std::move(staging.discardPile);
    for (int i = 0; i < CARD_TYPE_COUNT; ++i) cardNum[i] = staging.cardNum[i];
    cardNumTotal = staging.cardNumTotal;
    turnBoundaryHook = nullptr; // 快照不保存测试钩子；旧对局的回调不应延续到恢复后的对局
    invalidateRoleBeliefCache(); // 快照提交后公开身份状态已整体替换：清空旧信念缓存
    return true;
}
