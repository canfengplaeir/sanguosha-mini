// Basic regression tests for sanguosha-mini (ASCII-only source, encoding neutral).
#include "game.h"
#include "ai.h"
#include "console.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond) do { \
    ++g_checks; \
    if (!(cond)) { \
        ++g_failures; \
        std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    } \
} while (0)

static void countAdd(const Card& c, int cnt[CARD_TYPE_COUNT]) {
    cnt[(int)physicalTypeOf(c)]++;
}

static void collectAllCards(Game& g, int cnt[CARD_TYPE_COUNT]) {
    for (int i = 0; i < CARD_TYPE_COUNT; ++i) cnt[i] = 0;
    for (size_t i = 0; i < g.drawPile.size(); ++i) countAdd(g.drawPile[i], cnt);
    for (size_t i = 0; i < g.discardPile.size(); ++i) countAdd(g.discardPile[i], cnt);
    for (size_t s = 0; s < g.seatOrder.size(); ++s) {
        Player* p = g.seatOrder[s];
        if (p == NULL) continue;
        for (size_t i = 0; i < p->handCards.size(); ++i) countAdd(p->handCards[i], cnt);
        if (p->weapon) countAdd(*p->weapon, cnt);
        if (p->armor) countAdd(*p->armor, cnt);
        if (p->offMount) countAdd(*p->offMount, cnt);
        if (p->defMount) countAdd(*p->defMount, cnt);
        for (size_t i = 0; i < p->judgeArea.size(); ++i) countAdd(p->judgeArea[i], cnt);
    }
}

static void checkDeckConserved(Game& g) {
    int cnt[CARD_TYPE_COUNT];
    collectAllCards(g, cnt);
    for (int i = 0; i < CARD_TYPE_COUNT; ++i) {
        if (cnt[i] != g.cardNum[i]) {
            ++g_failures;
            std::printf("FAIL deck conservation type=%d actual=%d expected=%d\n", i, cnt[i], g.cardNum[i]);
            return;
        }
    }
    std::string err;
    if (!g.validateInvariants(&err)) {
        ++g_failures;
        std::printf("FAIL invariant check: %s\n", err.c_str());
        return;
    }
    ++g_checks;
}

static General* findGeneral(bool (*pred)(General*)) {
    for (int i = 0; i < GeneralRegistry::count(); ++i) {
        General* gen = GeneralRegistry::get(i);
        if (gen != NULL && pred(gen)) return gen;
    }
    return NULL;
}

static bool predGuose(General* g) { return g->hasGuose(); }
static bool predFankui(General* g) { return g->isFankui(); }

static void testDeckSize() {
    Game g;
    g.initDeck(false);
    CHECK(g.drawPile.size() == 153);
    CHECK(g.discardPile.empty());
    CHECK(g.cardNumTotal == 153);
    g.initDeck(true);
    CHECK(g.drawPile.size() == 160);
    CHECK(g.cardNumTotal == 160);
}

static void testWinnerRules() {
    Game g;
    g.setMode(ModeRegistry::get(0));
    // Simultaneous death must be a draw, not a win for a dead player.
    g.p1->isDead = true;
    g.p2->isDead = true;
    CHECK(g.mode->pickWinner(&g) == NULL);
    g.p2->isDead = false;
    CHECK(g.mode->pickWinner(&g) == g.p2);
    g.p1->isDead = false;
    g.p2->isDead = true;
    CHECK(g.mode->pickWinner(&g) == g.p1);
    // Team mode: both teams wiped -> draw.
    g.setMode(ModeRegistry::get(2));
    g.teamMode = true;
    g.p1->isDead = true;
    g.p2->isDead = true;
    CHECK(g.mode->pickWinner(&g) == NULL);
}

static void testPhysicalCardHelpers() {
    Card original(CARD_SHA, SUIT_DIAMOND, 5, ELEM_NONE);
    CHECK(physicalTypeOf(original) == CARD_SHA);
    Card virtualCard = original;
    virtualCard.physType = (int)original.type;
    virtualCard.type = CARD_LEBUSISHU;
    CHECK(virtualCard.type == CARD_LEBUSISHU);
    CHECK(physicalTypeOf(virtualCard) == CARD_SHA);
    Card restored = physicalCard(virtualCard);
    CHECK(restored.type == CARD_SHA);
    CHECK(restored.physType == -1);
    CHECK(restored.suit == SUIT_DIAMOND && restored.point == 5);
}

static void testGuoseKeepsDeckConsistent() {
    Game g;
    g.initDeck(false);
    General* guose = findGeneral(predGuose);
    CHECK(guose != NULL);
    if (guose == NULL) return;
    Player* user = g.p1;
    Player* target = g.p2;
    user->setGeneral(guose);
    user->handCards.clear();
    target->handCards.clear();
    target->judgeArea.clear();
    // Move a real physical diamond Sha from the draw pile into the hand (keeps deck totals intact).
    Card src;
    bool foundSrc = false;
    for (std::vector<Card>::iterator it = g.drawPile.begin(); it != g.drawPile.end(); ++it) {
        if (it->type == CARD_SHA && it->suit == SUIT_DIAMOND) {
            src = *it;
            g.drawPile.erase(it);
            foundSrc = true;
            break;
        }
    }
    CHECK(foundSrc);
    user->gainCard(src, true); // use the real card-entry API so the hand ledger stays consistent
    checkDeckConserved(g);
    {
        ScopedCoutCapture cap;
        g.useGuoseAsLebu(user, target, 0);
    }
    CHECK(target->judgeArea.size() == 1);
    if (target->judgeArea.size() == 1) {
        const Card& j = target->judgeArea[0];
        CHECK(j.type == CARD_LEBUSISHU);        // behaves as Indulgence while in judge area
        CHECK(physicalTypeOf(j) == CARD_SHA);   // but is still physically a Sha
        CHECK(j.suit == src.suit && j.point == src.point);
    }
    checkDeckConserved(g);
    {
        ScopedCoutCapture cap;
        g.judgePhase(target, user);
    }
    CHECK(target->judgeArea.empty());
    checkDeckConserved(g);
    int lebuOnly = 0;
    bool foundOriginal = false;
    for (size_t i = 0; i < g.discardPile.size(); ++i) {
        const Card& c = g.discardPile[i];
        if (c.type == CARD_LEBUSISHU) ++lebuOnly;
        if (c.type == src.type && c.suit == src.suit && c.point == src.point) foundOriginal = true;
        CHECK(!(c.type == CARD_LEBUSISHU && c.physType >= 0));
    }
    CHECK(lebuOnly <= g.cardNum[CARD_LEBUSISHU]); // no extra virtual Indulgence left behind
    CHECK(foundOriginal);
    checkDeckConserved(g);
}

static void testFankuiBaiyinShiHeal() {
    Game g;
    g.initDeck(false);
    General* simayi = findGeneral(predFankui);
    CHECK(simayi != NULL);
    if (simayi == NULL) return;
    Player* victim = g.p1;
    Player* source = g.p2;
    victim->setGeneral(simayi);
    victim->isAI = true; // automatic skill decisions, no stdin needed
    victim->handCards.clear();
    victim->weapon.reset(); victim->armor.reset(); victim->offMount.reset(); victim->defMount.reset();
    source->handCards.clear();
    source->weapon.reset(); source->offMount.reset(); source->defMount.reset();
    source->hp = 2;
    source->maxHp = 5;
    // Move a real physical Baiyin Shi from the draw pile into the source's armor slot.
    bool foundBaiyin = false;
    for (std::vector<Card>::iterator it = g.drawPile.begin(); it != g.drawPile.end(); ++it) {
        if (it->type == CARD_BAIYIN_SHI) {
            source->armor = *it;
            g.drawPile.erase(it);
            foundBaiyin = true;
            break;
        }
    }
    CHECK(foundBaiyin);
    {
        ScopedCoutCapture cap;
        DamageSourceGuard dsg(&g, source);
        victim->general->onDamaged(victim, 1, ELEM_NONE);
    }
    CHECK(source->hp == 3);                 // Baiyin Shi heals its owner when it leaves equipment area
    CHECK(!source->hasArmor());
    CHECK(victim->handCards.size() == 1);       // Feedback puts the stolen equipment card into hand
    CHECK(victim->handCards.size() == 1 && victim->handCards[0].type == CARD_BAIYIN_SHI);
    checkDeckConserved(g);
}

static void testUniqueCardIdentity() {
    Game g;
    g.initDeck(false);
    std::string err;
    CHECK(g.validateInvariants(&err));
    // every physical card gets a positive unique uid, even with identical faces in the deck
    bool dupUid = false, dupFaceFound = false;
    for (size_t i = 0; i < g.drawPile.size(); ++i) {
        CHECK(g.drawPile[i].uid > 0);
        for (size_t j = i + 1; j < g.drawPile.size(); ++j) {
            if (g.drawPile[i].uid == g.drawPile[j].uid) dupUid = true;
            if (g.drawPile[i].type == g.drawPile[j].type && g.drawPile[i].suit == g.drawPile[j].suit
                && g.drawPile[i].point == g.drawPile[j].point) dupFaceFound = true;
        }
    }
    CHECK(!dupUid);
    CHECK(dupFaceFound); // deck contains identical face cards (e.g. two spade-8 Sha)
    // samePhysicalCard distinguishes two identical-face cards by uid
    Card a(CARD_SHA, SUIT_SPADE, 8, ELEM_NONE);
    Card b = a;
    CHECK(samePhysicalCard(a, b)); // fallback by face for temporary cards (uid = 0)
    a.uid = 1; b.uid = 2;
    CHECK(!samePhysicalCard(a, b));

    // known-card memory: dedupe + exact uid pruning + no stale entries
    Game h;
    h.initDeck(false);
    Card keep[CARD_TYPE_COUNT];
    Card c1, c2;
    bool got1 = false, got2 = false;
    for (std::vector<Card>::iterator it = h.drawPile.begin(); it != h.drawPile.end(); ) {
        if (it->type == CARD_SHA && it->suit == SUIT_SPADE && it->point == 8 && !got1) {
            c1 = *it; got1 = true; it = h.drawPile.erase(it);
        } else if (it->type == CARD_SHA && it->suit == SUIT_SPADE && it->point == 8 && !got2) {
            c2 = *it; got2 = true; it = h.drawPile.erase(it);
        } else {
            ++it;
        }
    }
    (void)keep;
    CHECK(got1 && got2);
    CHECK(c1.uid != c2.uid);
    h.p2->gainCard(c1, true);
    h.p2->gainCard(c2, true);
    h.noteKnownCard(h.p1, h.p2, c1);
    h.noteKnownCard(h.p1, h.p2, c1); // duplicate observation must be ignored
    CHECK(h.p1->knownOppHand.size() == 1);
    CHECK(h.validateInvariants(&err));
    // Removing the other identical-face card must NOT erase the known record of c1.
    Card removed2 = h.p2->takeHandCardAt(1, true);
    CHECK(samePhysicalCard(removed2, c2));
    CHECK(h.p1->knownOppHand.size() == 1);
    CHECK(samePhysicalCard(h.p1->knownOppHand[0], c1));
    CHECK(h.validateInvariants(&err));
    // Removing c1 prunes its memory entry.
    Card removed1 = h.p2->takeHandCardAt(0, true);
    CHECK(samePhysicalCard(removed1, c1));
    CHECK(h.p1->knownOppHand.empty());
    CHECK(h.validateInvariants(&err));
}

static void testBoundsSafety() {
    Game g;
    g.initDeck(false);
    std::string err;
    Player* p = g.p1;
    std::vector<int> badCandidates;
    badCandidates.push_back(-1);
    badCandidates.push_back(100000);
    badCandidates.push_back((int)p->handCards.size());
    CHECK(g.playerPickHandCard(p, badCandidates, "ignored", true) == -1);
    CHECK(!g.takeCardByIndex(NULL, 0, false, p));
    CHECK(!g.takeCardByIndex(p, -5, false, p));
    CHECK(!g.takeCardByIndex(p, 100000, false, p));
    size_t handBefore = p->handCards.size();
    {
        ScopedCoutCapture cap;
        g.equipCard(p, -1);
        g.equipCard(p, 99999);
        g.discardOwnCardAt(p, -1);
        g.discardOwnCardAt(p, 99999);
    }
    CHECK(p->handCards.size() == handBefore);
    CHECK(g.validateInvariants(&err));
}

int main() {
    testDeckSize();
    testWinnerRules();
    testPhysicalCardHelpers();
    testGuoseKeepsDeckConsistent();
    testFankuiBaiyinShiHeal();
    testUniqueCardIdentity();
    testBoundsSafety();
    if (g_failures == 0) {
        std::printf("ALL TESTS PASSED (%d checks)\n", g_checks);
        return 0;
    }
    std::printf("TESTS FAILED: %d failure(s) / %d checks\n", g_failures, g_checks);
    return 1;
}
