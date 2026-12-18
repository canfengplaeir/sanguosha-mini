// ==================== 状态快照 / 恢复（Snapshot / Restore） ====================
// 设计目标：
//   · 纯标准库、无第三方依赖；文本格式可读、可 diff、跨平台字节一致；
//   · parse-don't-validate：先完整解析到临时结构并校验，再整体覆盖 Game 状态；
//   · 加载完成后立即执行 validateInvariants（牌数守恒 / uid 唯一 / 账本 / 明牌记忆），
//     不满足即视为损坏快照并返回 false；
//   · 快照粒度：完整回合边界（Game::runLoop 每次调用 turnBoundaryHook 时）。
//     该时刻没有任何规则结算栈在运行，恢复后从下一座位继续 runLoop 即可逐字节复现后续对局。
// 版本：SGS_SNAPSHOT 3（在 v2 基础上新增身份局公开信息信念 lordStance 与全知视角开关 omniscientAI；
//       字段增减必须同时提升版本号，旧版本快照将被拒绝加载）。
#include "game.h"
#include <iomanip>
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

} // namespace

string Game::saveSnapshot() const {
    ostringstream os;
    os << "SGS_SNAPSHOT 3\n";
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
    os << "g " << turnNo << ' ' << loopIdx << ' ' << loopRounds << ' '
       << (skipDrawPhase ? 1 : 0) << ' ' << (skipPlayPhase ? 1 : 0) << ' '
       << (chainLock ? 1 : 0) << ' ' << (teamMode ? 1 : 0) << ' '
       << (deckWithMounts ? 1 : 0) << ' ' << (forceAllAI ? 1 : 0) << ' '
       << (modePreset ? 1 : 0) << ' ' << forcedPickIdx << ' ' << nextCardUid << ' '
       << modeIdx << ' ' << (hasDamageCard ? 1 : 0) << ' '
       << seatOf(currentTurnPlayer) << ' ' << seatOf(currentDamageSource) << ' '
       << seatOf(lordPlayer) << ' ' << (omniscientAI ? 1 : 0) << "\n";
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
        os << "pflags " << (int)p->identity << ' ' << (p->isLord ? 1 : 0) << ' '
           << (p->hasUsedJiu ? 1 : 0) << ' ' << (p->isJiuActive ? 1 : 0) << ' '
           << (p->luoyiActive ? 1 : 0) << ' ' << (p->usedShaThisTurn ? 1 : 0) << ' '
           << p->rendenGiven << ' ' << (p->rendenHealed ? 1 : 0) << ' '
           << (p->jieyinUsed ? 1 : 0) << ' ' << (p->qingnangUsed ? 1 : 0) << ' '
           << (p->lijianUsed ? 1 : 0) << ' ' << (p->fanjianUsed ? 1 : 0) << ' '
           << (p->jijiangTried ? 1 : 0) << ' '
           << p->aiTriedMask << ' ' << p->shaUsedCount << ' '
           << (p->zhihengUsed ? 1 : 0) << ' ' << (p->chained ? 1 : 0) << ' '
           << (p->ignoreArmorNow ? 1 : 0) << ' ' << (p->isDead ? 1 : 0) << ' '
           << (p->handFresh ? 1 : 0) << ' ' << p->shownCount << ' '
           << p->totalDrawn << ' ' << p->totalUsed << ' ' << p->gainedCount << ' '
           << p->lordStance << "\n";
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
        if (version != 3) return fail("unsupported snapshot version: " + to_string(version));
    }
    {
        istringstream is;
        if (!expect("rng", is) || !(is >> d.rngS[0] >> d.rngS[1] >> d.rngS[2] >> d.rngS[3]))
            return fail("bad rng line");
    }
    {
        istringstream is;
        int sd = 0, sp = 0, cl = 0, tm = 0, wm = 0, fa = 0, mp = 0, hd = 0, omni = 0;
        if (!expect("g", is)) return fail("missing g line");
        if (!(is >> d.turnNo >> d.loopIdx >> d.loopRounds >> sd >> sp >> cl >> tm >> wm >> fa >> mp
                 >> d.forcedPickIdx >> d.nextCardUid >> d.modeIdx >> hd
                 >> d.currentTurnSeat >> d.currentDamageSourceSeat >> d.lordSeat >> omni))
            return fail("bad g line fields");
        if (omni != 0 && omni != 1) return fail("omniscientAI flag must be 0/1");
        d.skipDrawPhase = (sd != 0); d.skipPlayPhase = (sp != 0); d.chainLock = (cl != 0);
        d.teamMode = (tm != 0); d.deckWithMounts = (wm != 0); d.forceAllAI = (fa != 0);
        d.modePreset = (mp != 0); d.hasDamageCard = (hd != 0);
        d.omniscientAI = (omni != 0);
        if (d.modeIdx < 0 || d.modeIdx >= ModeRegistry::count()) return fail("mode index out of range");
        if (d.nextCardUid < 1) return fail("nextCardUid out of range");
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
            int id = 0, b[20];
            if (!(is >> id >> b[0] >> b[1] >> b[2] >> b[3] >> b[4] >> p.rendenGiven >> b[5]
                     >> b[6] >> b[7] >> b[8] >> b[9] >> b[10] >> p.aiTriedMask >> p.shaUsedCount
                     >> b[11] >> b[12] >> b[13] >> b[14] >> b[15] >> p.shownCount
                     >> p.totalDrawn >> p.totalUsed >> p.gainedCount >> p.lordStance))
                return fail("bad pflags fields");
            if (p.lordStance < -100 || p.lordStance > 100) return fail("lordStance out of range");
            for (int i = 0; i < 16; ++i) if (b[i] != 0 && b[i] != 1) return fail("pflags bool must be 0/1");
            p.identity = id;
            p.isLord = b[0]; p.hasUsedJiu = b[1]; p.isJiuActive = b[2]; p.luoyiActive = b[3];
            p.usedShaThisTurn = b[4]; p.rendenHealed = b[5]; p.jieyinUsed = b[6]; p.qingnangUsed = b[7];
            p.lijianUsed = b[8]; p.fanjianUsed = b[9]; p.jijiangTried = b[10]; p.zhihengUsed = b[11];
            p.chained = b[12]; p.ignoreArmorNow = b[13]; p.isDead = b[14]; p.handFresh = b[15];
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
    Game staging(0);
    staging.seatOrder.clear();
    staging.extraOwners.clear();
    staging.p1Owner.reset();
    staging.p2Owner.reset();
    staging.p1 = NULL;
    staging.p2 = NULL;
    staging.currentTurnPlayer = NULL;
    staging.currentDamageSource = NULL;
    staging.lordPlayer = NULL;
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
    return true;
}
