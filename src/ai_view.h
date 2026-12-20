#pragma once
// ==================== 编译期防透视只读公开视图 PublicGameView（v1.4.0） ====================
// 设计目的：
//   · PublicPlayerView 只承载牌桌上“公开可见”的字段：座次、武将、体力、装备区、判定区、
//     横置/裸衣等公开状态、公开立场 lordStance、手牌【张数】与揭示身份；
//   · 结构体绝不包含存活他人的 handCards 牌面，也不包含隐藏 identity（仅主公/已阵亡/观察者自己可见真实身份，
//     其余一律固定为 ID_NONE）；
//   · PublicGameView 围绕 (const Game*, const Player* observer) 提供纯公开访问：自己的手牌与明牌记忆、
//     公开牌区（弃牌堆/装备/判定）、距离与射程、未知牌池统计、身份信念（RoleBelief 缓存）等。
//   · 核心 AI 公开信息估算（estimateRedCardProb / aiPickFanjianSuit / aiHuogongKnownSuit 等）经由本视图读取数据，
//     从类型层面根除“误读隐藏手牌/隐藏身份”的透视可能。
// 说明：seat 参数一律为 0 起始的 seatOrder 下标（与 Game::seatOrder / computeRoleBeliefs 返回值对齐）。
#include "game.h"

struct PublicPlayerView {
    int seat = -1;           // 0 起始 seatOrder 下标（无效时为 -1）
    int seatNumber = 0;      // 1 起始界面座位号（Player::seat）
    std::string name;
    int team = 0;
    General* general = nullptr;
    int hp = 0;
    int maxHp = 0;
    bool isDead = false;
    bool isLord = false;
    bool chained = false;
    bool luoyiActive = false;
    bool isSelf = false;
    int lordStance = 0;      // 公开站边信念（[-100,100]）
    int handCount = 0;       // 手牌【张数】——不是牌面
    std::optional<Card> weapon;
    std::optional<Card> armor;
    std::optional<Card> offMount;
    std::optional<Card> defMount;
    std::vector<Card> judgeArea;
    Identity revealedIdentity = ID_NONE; // 仅主公/已阵亡/观察者自己为真实身份；其余固定 ID_NONE

    bool hasWeapon() const { return weapon.has_value(); }
    bool hasArmor() const { return armor.has_value(); }
    bool hasOffMount() const { return offMount.has_value(); }
    bool hasDefMount() const { return defMount.has_value(); }
    int weaponType() const { return weapon ? (int)weapon->type : -1; }
    int armorType() const { return armor ? (int)armor->type : -1; }
    int offMountType() const { return offMount ? (int)offMount->type : -1; }
    int defMountType() const { return defMount ? (int)defMount->type : -1; }
    bool hasJudgeCard(CardType t) const {
        for (size_t i = 0; i < judgeArea.size(); ++i) if (judgeArea[i].type == t) return true;
        return false;
    }
};

class PublicGameView {
public:
    PublicGameView(const Game* game, const Player* observer) : g_(game), observer_(observer) {}

    // —— 观察者自己：规则上可见自己的手牌/真实身份/明牌记忆 ——
    const std::vector<Card>& selfHand() const { return observer_ ? observer_->handCards : emptyCards(); }
    const std::vector<Card>& knownOppHand() const { return observer_ ? observer_->knownOppHand : emptyCards(); }
    int selfIdentityValue() const { return observer_ ? (int)observer_->identity : (int)ID_NONE; }
    Identity selfIdentity() const { return observer_ ? observer_->identity : ID_NONE; }
    const std::vector<Card>& selfJudgeArea() const { return observer_ ? observer_->judgeArea : emptyCards(); }
    // 明牌记忆中某张牌记录的主人座位（0 起始；未知主人返回 -1）
    int knownOppOwnerSeat(size_t i) const {
        if (!observer_ || i >= observer_->knownOppOwner.size()) return -1;
        return seatOfPlayer(observer_->knownOppOwner[i]);
    }
    // 公开明牌统计：aboutSeat<0 表示不区分牌主；否则只统计确定在 about 手里的明牌
    int knownOppTotal(int aboutSeat = -1) const {
        if (!observer_) return 0;
        int n = 0;
        for (size_t i = 0; i < observer_->knownOppHand.size(); ++i) {
            if (aboutSeat >= 0 && i < observer_->knownOppOwner.size() && observer_->knownOppOwner[i] != NULL
                && seatOfPlayer(observer_->knownOppOwner[i]) != aboutSeat) continue;
            ++n;
        }
        return n;
    }
    int knownOppCountType(int aboutSeat, CardType need) const {
        if (!observer_) return 0;
        int n = 0;
        for (size_t i = 0; i < observer_->knownOppHand.size(); ++i) {
            if (aboutSeat >= 0 && i < observer_->knownOppOwner.size() && observer_->knownOppOwner[i] != NULL
                && seatOfPlayer(observer_->knownOppOwner[i]) != aboutSeat) continue;
            if (observer_->knownOppHand[i].type == need) ++n;
        }
        return n;
    }

    // —— 座位索引与公开玩家视图 ——
    int seatCount() const { return (g_ != NULL) ? (int)g_->seatOrder.size() : 0; }
    int selfSeat() const { return observer_ ? seatOfPlayer(observer_) : -1; }
    int seatOfPlayer(const Player* p) const {
        if (g_ == NULL || p == NULL) return -1;
        for (size_t i = 0; i < g_->seatOrder.size(); ++i) if (g_->seatOrder[i] == p) return (int)i;
        return -1;
    }
    PublicPlayerView playerBySeat(int seat) const {
        PublicPlayerView v;
        if (g_ == NULL || seat < 0 || seat >= (int)g_->seatOrder.size()) return v;
        const Player* p = g_->seatOrder[(size_t)seat];
        if (p == NULL) return v;
        v.seat = seat;
        v.seatNumber = p->seat;
        v.name = p->name;
        v.team = p->team;
        v.general = p->general;
        v.hp = p->hp;
        v.maxHp = p->maxHp;
        v.isDead = p->isDead;
        v.isLord = p->isLord;
        v.chained = p->chained;
        v.luoyiActive = p->luoyiActive;
        v.isSelf = (p == observer_);
        v.lordStance = p->lordStance;
        v.handCount = (int)p->handCards.size(); // 只暴露张数
        v.weapon = p->weapon;
        v.armor = p->armor;
        v.offMount = p->offMount;
        v.defMount = p->defMount;
        v.judgeArea = p->judgeArea;
        // 编译期防透视核心：真实身份仅在主公 / 已阵亡揭示 / 观察者自己时可见
        bool reveal = (p->isLord || p == g_->lordPlayer || p->isDead || p == observer_);
        v.revealedIdentity = reveal ? p->identity : ID_NONE;
        return v;
    }
    PublicPlayerView self() const { return playerBySeat(selfSeat()); }
    std::vector<PublicPlayerView> allPlayers() const {
        std::vector<PublicPlayerView> out;
        int n = seatCount();
        out.reserve((size_t)n);
        for (int i = 0; i < n; ++i) out.push_back(playerBySeat(i));
        return out;
    }

    // —— 公开牌区与牌堆信息 ——
    const std::vector<Card>& discardPile() const {
        return (g_ != NULL) ? g_->discardPile : emptyCards();
    }
    int cardNumOf(CardType t) const {
        if (g_ == NULL || (int)t < 0 || (int)t >= CARD_TYPE_COUNT) return 0;
        return g_->cardNum[(int)t];
    }
    int cardNumTotal() const { return (g_ != NULL) ? g_->cardNumTotal : 0; }
    bool deckWithMounts() const { return g_ != NULL && g_->deckWithMounts; }
    bool isIdentityMode() const { return g_ != NULL && g_->isIdentityMode(); }
    bool isMultiPlayerMode() const { return g_ != NULL && g_->isMultiPlayerMode(); }
    bool omniscientAI() const { return g_ != NULL && g_->omniscientAI; }

    // —— 距离 / 射程（公开规则计算）——
    int distanceBetween(int seatA, int seatB) const {
        if (g_ == NULL || seatA < 0 || seatB < 0 || seatA >= seatCount() || seatB >= seatCount()) return 0;
        return g_->distanceBetween(g_->seatOrder[(size_t)seatA], g_->seatOrder[(size_t)seatB]);
    }
    int attackRange(int seat) const {
        if (g_ == NULL || seat < 0 || seat >= seatCount()) return 1;
        return g_->attackRange(g_->seatOrder[(size_t)seat]);
    }
    bool inShaRange(int seatA, int seatB) const {
        if (g_ == NULL || seatA < 0 || seatB < 0 || seatA >= seatCount() || seatB >= seatCount()) return false;
        return g_->inShaRange(g_->seatOrder[(size_t)seatA], g_->seatOrder[(size_t)seatB]);
    }

    // —— 身份局公开信息：贝叶斯 3 维身份信念（命中 Game 的 beliefEpoch 缓存）——
    const std::vector<RoleBelief>& roleBeliefs() const {
        return (g_ != NULL) ? g_->cachedRoleBeliefs(observer_) : emptyBeliefs();
    }
    int aiHostilityToward(int seat) const {
        if (g_ == NULL || seat < 0 || seat >= seatCount()) return 0;
        return g_->aiHostility(observer_, g_->seatOrder[(size_t)seat]);
    }

    // 从公开视图构建未知牌池的花色分布（与 buildUnknownPoolBySuitAll 完全等价）：
    // 官方牌表总花色分布 - 观察者手牌 - 所有角色装备区/判定区 - 弃牌堆。
    void buildUnknownSuitPool(int suitPool[4], int& poolTotal) const {
        for (int i = 0; i < 4; ++i) suitPool[i] = 0;
        for (int i = 0; i < DECK_SIZE; ++i) suitPool[DECK[i].suit]++;
        if (deckWithMounts()) {
            for (int i = 0; i < MOUNT_DECK_SIZE; ++i) suitPool[MOUNT_DECK[i].suit]++;
        }
        const std::vector<Card>& selfH = selfHand();
        for (size_t i = 0; i < selfH.size(); ++i) {
            int su = selfH[i].suit;
            if (su >= 0 && su < 4) suitPool[su]--;
        }
        std::vector<PublicPlayerView> all = allPlayers();
        for (size_t k = 0; k < all.size(); ++k) {
            const PublicPlayerView& p = all[k];
            if (p.weapon && p.weapon->suit >= 0) suitPool[p.weapon->suit]--;
            if (p.armor && p.armor->suit >= 0) suitPool[p.armor->suit]--;
            if (p.offMount && p.offMount->suit >= 0) suitPool[p.offMount->suit]--;
            if (p.defMount && p.defMount->suit >= 0) suitPool[p.defMount->suit]--;
            for (size_t i = 0; i < p.judgeArea.size(); ++i) {
                int su = p.judgeArea[i].suit;
                if (su >= 0 && su < 4) suitPool[su]--;
            }
        }
        const std::vector<Card>& disc = discardPile();
        for (size_t i = 0; i < disc.size(); ++i) {
            int su = disc[i].suit;
            if (su >= 0 && su < 4) suitPool[su]--;
        }
        poolTotal = 0;
        for (int i = 0; i < 4; ++i) {
            if (suitPool[i] < 0) suitPool[i] = 0;
            poolTotal += suitPool[i];
        }
    }

private:
    static const std::vector<Card>& emptyCards() {
        static const std::vector<Card> empty;
        return empty;
    }
    static const std::vector<RoleBelief>& emptyBeliefs() {
        static const std::vector<RoleBelief> empty;
        return empty;
    }
    const Game* g_;
    const Player* observer_;
};
