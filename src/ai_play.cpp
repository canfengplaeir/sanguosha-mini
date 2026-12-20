// ==================== AI 出牌阶段主循环与武将主动技能 AI 决策（v1.2.13 从 ai.cpp 拆出） ====================
// 包含：aiShouldDuel（决斗）、aiShouldKurou（苦肉）、aiPickZhihengCards（制衡）、aiPickQixiCard（奇袭）、aiPlayPhase（出牌阶段优先级主循环）。
#include "game.h"
#include "console.h"
#include "ai.h"
using namespace std;

// AI 是否应该发起【决斗】：
// 1) 决斗由对手先出【杀】，双方杀数相同时 AI 占优（对手先耗尽）；
// 2) 只有估算对手持有的【杀】超过自己时才可能反伤，超过容忍度就不打；
// 3) 对手装备【八卦阵】/【仁王盾】时，决斗不依赖【闪】也不受黑杀无效影响，可适当积极。
bool Game::aiShouldDuel(Player* current, Player* opponent, int pSha) {
    // 【AI 适配·裸衣】对手许褚已发动【裸衣】：决斗中他造成的伤害+1，残血 AI 不主动决斗
    if (opponent->general != NULL && opponent->general->isLuoyi() && opponent->luoyiActive
        && opponent->hp > 1 && current->hp <= 2) {
        cout << "AI 顾忌【裸衣】：对手是已发动【裸衣】的许褚，自己体力仅 " << current->hp
        << " 点，决斗反伤可能直接致死，暂不决斗。" << endl;
        return false;
    }
    // 【AI 适配·刚烈】对手是夏侯惇且未濒死：每次决斗伤害都会触发【刚烈】反制，体力/手牌不足时不决斗
    if (opponent->general != NULL && opponent->general->isGanglie() && opponent->hp > 1) {
        int after = (int)current->handCards.size() - 2; // 打出【决斗】后还要留至少两张牌应对刚烈
        if (current->hp <= 2 || after < 2) {
            cout << "AI 顾忌【刚烈】：对手是夏侯惇，自己体力 " << current->hp << "、手牌 "
            << current->handCards.size() << " 张，不足以承受刚烈反制，不与 " << opponent->name
            << " 决斗。" << endl;
            return false;
        }
    }
    int ownSha = current->countCard(CARD_SHA);
    // 【AI 优化】把武将技能可转化的【杀】（武圣/龙胆）与【丈八蛇矛】的虚拟杀也算作自己的弹药
    if (current->general != NULL) ownSha += (int)collectConvertSha(current).size();
    if (current->weaponType() == CARD_ZHANGBA_MAO) ownSha += (int)current->handCards.size() / 2;
    // 【无双】适配：与吕布【决斗】的一方每次需打出两张【杀】
    int needSelf = duelResponseNeed(current, opponent);   // 自己每次要打几张【杀】
    int needOpp = duelResponseNeed(opponent, current);    // 对手每次要打几张【杀】
    int oppHand = (int)opponent->handCards.size();
    if (oppHand == 0) return true;
    // 【明牌记牌】确知对手全部手牌且没有【杀】→ 决斗白赚 1 点伤害
    {
        int knownTotal = 0;
        int knownSha = knownOppCount(current, CARD_SHA, knownTotal, opponent);
        if (knownTotal > 0 && oppHand <= knownTotal && knownSha == 0) {
            cout << "AI 明牌(决斗)：已知 " << opponent->name << " 全部手牌中没有【杀】，决斗必胜。" << endl;
            return true;
        }
    }
    // 对手大概率没有杀：决斗几乎白赚 1 点伤害（对手每次要两张杀时门槛放宽）
    if (pSha <= (needOpp == 2 ? 55 : 35)) return true;
    // 自己弹药不足一次完整响应：对手只要能响应就会反伤
    int ownUnits = ownSha / needSelf;
    if (ownUnits <= 0) return (needSelf == 1) && (pSha <= 40);
    // 对手至少要能响应 ownUnits+1 次才会让 AI 先出完而受伤
    int pOppMore = estimateResponseAtLeast(current, opponent, CARD_SHA, (ownUnits + 1) * needOpp);
    int riskLimit = 40;
    if (opponent->armorType() == CARD_BAGUA_ZHEN || opponent->armorType() == CARD_RENWANG_DUN) riskLimit = 50;
    if (needOpp == 2) riskLimit += 15; // 对手每次要两张【杀】，决斗风险明显更低
    if (current->general != NULL && current->general->isLuoyi() && current->luoyiActive) riskLimit += 10; // 自己裸衣决斗伤害+1
    if (current->hp <= 1) {
        riskLimit = 15; // 自己残血，决斗反伤可能直接致死，严格保守
    } else if (opponent->hp <= 1) {
        riskLimit += 5; // 对手残血，决斗成功即可斩杀，可略积极
    }
    return pOppMore <= riskLimit;
}

// ==================== 标准版扩展武将 AI 加强 ====================
// 【黄盖·苦肉】是否应该发动：综合体力 / 手牌数 / 手里是否有【桃】自救
bool Game::aiShouldKurou(Player* current, Player* opponent) {
(void)opponent;
if (current == NULL || current->isDead || current->general == NULL || !current->general->isKurou()) return false;
int hp = current->hp;
int hand = (int)current->handCards.size();
if (hp <= 0) return false;
if (hp == 1) {
// 1 血：手里有【桃】且手牌 ≤ 2 张 → 苦肉进濒死用【桃】自救回到 1 血，再摸 2 张新牌（用桃换 2 张牌继续爆发）
return (current->findCard(CARD_TAO) != -1 && hand <= 2);
}
if (hp == 2) {
return hand < 2; // 2 血：只在手牌 0~1 张时苦肉补牌
}
// 3 血以上：手牌不多于体力就苦肉（保持进攻压力，把手牌补到体力+2）
return hand <= hp;
}

// 【孙权·制衡】挑出值得换掉的牌：
// 1) 低价值牌（保留价值 < 55：铁索/闪电/劣质装备等）；
// 2) 多余的【杀】：本回合已经打不出有效【杀】时只留 1 张，其余换掉；
// 3) 多余的【闪】：超过 2 张时，多出来的换掉；
// 4) 没有【杀】可配合的【酒】：换掉；能组成【酒杀】时保留。
vector<int> Game::aiPickZhihengCards(Player* current, Player* opponent) {
vector<int> picks;
if (current == NULL) return picks;
int shaCnt = current->countCard(CARD_SHA);
bool canShaNow = canUseShaCount(current);
bool shaUseful = (opponent != NULL && canShaNow && inShaRange(current, opponent) && aiHasEffectiveSha(current, opponent));
bool jiuCombo = (opponent != NULL && canShaNow && !current->hasUsedJiu && inShaRange(current, opponent)
&& aiHasEffectiveSha(current, opponent) && opponent->armorType() != CARD_BAIYIN_SHI
&& shaCnt > 0);
int keptSha = 0, keptShan = 0;
for (size_t i = 0; i < current->handCards.size(); ++i) {
const Card& c = current->handCards[i];
CardType t = c.type;
int v = aiKeepValue(current, t);
bool swap = false;
if (t == CARD_SHAN) {
++keptShan;
if (keptShan > 2) swap = true; // 保留 2 张【闪】足够
} else if (t == CARD_SHA) {
++keptSha;
if (!shaUseful && keptSha > 1) swap = true; // 打不出去的杀：只留 1 张，其余换掉
} else if (t == CARD_JIU) {
if (!jiuCombo) swap = true; // 没有杀可配合的酒换掉
} else if (v < 55) {
swap = true;
}
if (swap) picks.push_back((int)i);
}
// 【官方规则】制衡可弃置装备区的牌（AI 对装备区的评估）：
// 1) 自己受伤且装备【白银狮子】：弃置回血 + 过牌；
// 2) 手中有同槽位更强装备（武器/防具按 weaponRank/armorRank）：弃置当前较弱装备腾位并白赚一张牌。
if (current->hp < current->maxHp && current->armorType() == CARD_BAIYIN_SHI) {
picks.push_back(equipZoneIndex(current, 1));
}
if (current->hasWeapon()) {
int curRank = weaponRank((CardType)current->weaponType());
bool hasBetter = false;
for (size_t i = 0; i < current->handCards.size(); ++i) {
if (isWeaponCard(current->handCards[i].type) && weaponRank(current->handCards[i].type) > curRank) {
hasBetter = true; break;
}
}
if (hasBetter) picks.push_back(equipZoneIndex(current, 0));
}
if (current->hasArmor()) {
int curRank = armorRank((CardType)current->armorType());
bool hasBetter = false;
for (size_t i = 0; i < current->handCards.size(); ++i) {
if (isArmorCard(current->handCards[i].type) && armorRank(current->handCards[i].type) > curRank) {
hasBetter = true; break;
}
}
if (hasBetter) {
int r = equipZoneIndex(current, 1);
bool already = false;
for (size_t k = 0; k < picks.size(); ++k) if (picks[k] == r) already = true;
if (!already) picks.push_back(r);
}
}
sort(picks.begin(), picks.end());
picks.erase(unique(picks.begin(), picks.end()), picks.end());
return picks;
}

// 【甘宁·奇袭】挑一张最适合当【过河拆桥】的黑色手牌；没有合适的返回 -1
// 保命牌（桃/闪/无懈）绝不转化；能输出的唯一【杀】、能配合的【酒】尽量保留；
// 打不出去的"死杀"（无次数/无距离/被防具克制）、多余的杀、无配合的酒、低价值黑牌优先转化。
int Game::aiPickQixiCard(Player* current, Player* opponent, bool targetingAllyJudge) {
if (current == NULL) return -1;
int shaCnt = current->countCard(CARD_SHA);
bool canShaNow = canUseShaCount(current);
bool shaInRangeNow = (opponent != NULL && inShaRange(current, opponent));
bool effectiveSha = (opponent != NULL && aiHasEffectiveSha(current, opponent));
bool jiuCombo = (opponent != NULL && canShaNow && !current->hasUsedJiu && shaInRangeNow
&& effectiveSha && opponent->armorType() != CARD_BAIYIN_SHI && shaCnt > 0);
int best = -1, bestCost = 100000;
for (size_t i = 0; i < current->handCards.size(); ++i) {
const Card& c = current->handCards[i];
if (c.red) continue; // 【奇袭】只能转化黑色牌
CardType t = c.type;
if (t == CARD_TAO || t == CARD_SHAN || t == CARD_WUXIE) continue; // 保命牌不拿去奇袭
int cost = aiKeepValue(current, t);
if (t == CARD_SHA) {
if (!canShaNow || !shaInRangeNow || !effectiveSha) cost = 30; // 本回合打不出去的杀
else if (shaCnt >= 2) cost = 48;                              // 多余的杀
else cost = 65;                                               // 留着输出的唯一杀
} else if (t == CARD_JIU) {
cost = jiuCombo ? 58 : 34;                                    // 能酒杀则保留，否则可转化
} else if (t == CARD_WUZHONGSHENGYOU) {
cost = 42;
}
if (cost < bestCost) { bestCost = cost; best = (int)i; }
}
// 【官方规则】奇袭可用装备区里的黑色牌当【过河拆桥】：按装备槽位评估保留价值
const std::optional<Card>* slots[4] = { &current->weapon, &current->armor, &current->offMount, &current->defMount };
for (int k = 0; k < 4; ++k) {
if (!slots[k]->has_value()) continue;
if ((**slots[k]).red) continue;
int r = equipZoneIndex(current, k);
int cost = aiEquippedCardKeepValue(current, k, **slots[k]);
if (cost < bestCost) { bestCost = cost; best = r; }
}
int threshold = targetingAllyJudge ? 60 : 55;
return (bestCost < threshold) ? best : -1;
}

// ==================== 候选动作期望评分器结构（v1.3.0） ====================
namespace {

enum AiActionKind {
    AI_ACT_NONE = 0,
    AI_ACT_KUROU,         // 黄盖【苦肉】
    AI_ACT_TAO,           // 【桃】回血
    AI_ACT_WUZHONG,       // 【无中生有】
    AI_ACT_ZHIHENG,       // 孙权【制衡】
    AI_ACT_WUGU,          // 【五谷丰登】
    AI_ACT_TAOYUAN,       // 【桃园结义】
    AI_ACT_EQUIP,         // 装备（武器/防具/坐骑，arg1=handIdx）
    AI_ACT_SHUNSHOU,      // 【顺手牵羊】
    AI_ACT_GUOHE,         // 【过河拆桥】（arg1=1 表示解友方判定区）
    AI_ACT_QIXI,          // 甘宁【奇袭】（arg1=ownCardIdx）
    AI_ACT_LEBU,          // 【乐不思蜀】
    AI_ACT_BINGLIANG,     // 【兵粮寸断】
    AI_ACT_GUOSE,         // 大乔【国色】（arg1=ownCardIdx）
    AI_ACT_TIESUO_CHAIN,  // 【铁索连环】横置目标
    AI_ACT_TIESUO_RECAST, // 【铁索连环】重铸过牌
    AI_ACT_JIEDAO,        // 【借刀杀人】
    AI_ACT_NANMAN,        // 【南蛮入侵】（arg1=1 表示安全防弃触发）
    AI_ACT_WANJIAN,       // 【万箭齐发】（arg1=1 表示安全防弃触发）
    AI_ACT_HUOGONG,       // 【火攻】
    AI_ACT_JIU_SHA,       // 【酒】+【杀】连招
    AI_ACT_DUEL,          // 【决斗】
    AI_ACT_SHA,           // 【杀】
    AI_ACT_ZHANGBA,       // 【丈八蛇矛】
    AI_ACT_CONVERT_SHA,   // 【武圣】/【龙胆】转化杀（arg1=ownCardIdx）
    AI_ACT_RENDE,         // 刘备【仁德】
    AI_ACT_JIEYIN,        // 孙尚香【结姻】
    AI_ACT_QINGNANG,      // 华佗【青囊】
    AI_ACT_LIJIAN,        // 貂蝉【离间】
    AI_ACT_FANJIAN,       // 周瑜【反间】
    AI_ACT_JIJIANG,       // 主公技【激将】
    AI_ACT_SHANDIAN,      // 【闪电】（arg1=1 表示安全防弃触发）
    AI_ACT_KONGCHENG      // 诸葛亮【空城】清手（arg1: 1=酒 2=乐 3=兵）
};

struct AiCandidate {
    AiActionKind kind = AI_ACT_NONE;
    int score = 0;
    int arg1 = 0;
    Player* target = NULL;
};

inline void considerAction(AiCandidate& best, AiActionKind kind, int score, int arg1, Player* target) {
    // 严格 >：同分按固定确定性顺序打破平局，保证跨平台/快照复现逐字节一致
    if (score > best.score) {
        best.kind = kind;
        best.score = score;
        best.arg1 = arg1;
        best.target = target;
    }
}

} // namespace

// ==================== AI 核心出牌逻辑（v1.3.0 候选动作 EV 评分器） ====================
// 入口：按 Player::aiDifficulty 分派——休闲走 aiPlayPhaseCasual，标准/高手共用 EV 评分器（tactical 控制高级项）。
void Game::aiPlayPhase(Player* current, Player* opponent) {
    if (current == NULL) return;
    if (current->aiDifficulty == AI_CASUAL) { aiPlayPhaseCasual(current, opponent); return; }
    aiPlayPhaseCore(current, opponent, current->aiDifficulty == AI_TACTICAL);
}
void Game::aiPlayPhaseCore(Player* current, Player* opponent, bool tactical) {
    cout << "\n[AI 出牌阶段] " << current->name << " 思考中..." << endl;
    if (isMultiPlayerMode()) {
        opponent = aiPickPrimaryEnemy(current);
        if (opponent == NULL) { cout << "  没有可攻击的角色，结束出牌阶段。" << endl; return; }
        cout << "  AI 目标评估：本回合主要进攻 " << opponent->seat << "号位 " << opponent->name
             << "（距离 " << distanceBetween(current, opponent)
             << (inShaRange(current, opponent) ? "，可杀）" : "，暂不可及，改用锦囊/装备）") << endl;
    }
    if (current->general != NULL && current->general->shaLimit() > 1) {
        cout << "  AI 技能【" << generalSkillText(current) << "】：本回合使用【杀】无次数限制。" << endl;
    }
    bool hintedJijiu = false;
    int safetyLimit = 60; // 陆逊【连营】/ 孙尚香【枭姬】可能连续补牌
    while (safetyLimit-- > 0) {
        if (current->isDead) break;
        if (isIdentityMode() && mode != NULL && mode->isGameOver(this)) break;
        if (isMultiPlayerMode()) {
            opponent = aiPickPrimaryEnemy(current);
            if (opponent == NULL) break;
        } else if (opponent == NULL || opponent->isDead) break;

        int handLimit = max(1, current->hp) + mode->handLimitBonus();
        int yongsiPenalty = (current->general != NULL && current->general->isYongsi()) ? aliveFactionCount() : 0;
        bool isOverflow = ((int)current->handCards.size() > handLimit + yongsiPenalty);
        bool canUseShaNow = (current->weaponType() == CARD_ZHUGE_LIANNU || current->shaUsedCount < shaLimitFor(current));
        bool shaInRange = inShaRange(current, opponent);
        bool hasDuel = (current->findCard(CARD_JU_DUEL) != -1);

        // 应对【古锭刀】：对手装古锭刀时保留最后一张手牌（陆逊【连营】失最后手牌即刻摸 1，不空手）
        if (enemyHasWeapon(current, CARD_GUDING_DAO) && (int)current->handCards.size() <= 1
            && !(current->general != NULL && current->general->hasLianying())) {
            bool lethalSha = (opponent->hp <= 1) && aiHasEffectiveSha(current, opponent)
                && shaInRange && canUseShaNow;
            if (!lethalSha) {
                cout << "AI 顾忌对手的【古锭刀】：保留最后一张手牌，避免空手被增伤。" << endl;
                break;
            }
        }

        // 全局记牌与对手技能风险评估（严格公开信息，零隐藏手牌透视）
        int pShan = estimateDodgeVs(current, opponent);
        int pSha = estimateResponse(current, opponent, CARD_SHA);
        if (opponent->armorType() == CARD_BAGUA_ZHEN) pShan = dodgeRateWithArmor(opponent, pShan);
        if (opponent->armorType() == CARD_BAGUA_ZHEN && opponent->general != NULL
            && opponent->general->isGuicai() && !opponent->handCards.empty()) {
            pShan = max(pShan, 95);
        }
        // 华佗【急救】纯公开信息概率提示（严禁读取 opponent->handCards 牌面）
        if (!hintedJijiu && opponent->general != NULL && opponent->general->isJijiu() && currentTurnPlayer != opponent) {
            int pRed = estimateRedCardProb(current, opponent);
            if (pRed >= 50) {
                cout << "AI 应对【急救】：对手回合外红色牌可当【桃】（公开信息估算持有红牌概率 "
                     << pRed << "%），残血时不要低估其自救/救援能力。" << endl;
                hintedJijiu = true;
            }
        }
        auto ganglieRisk = [&](Player* tgt, int spent) -> int {
            if (tgt == NULL || tgt->general == NULL || !tgt->general->isGanglie()) return 0;
            if (tgt->hp <= 1) return 0;
            int after = (int)current->handCards.size() - spent;
            if (current->hp <= 1) return 95;
            if (current->hp == 2) return (after < 2) ? 95 : 55;
            if (after < 2) return 85;
            if (after == 2) return 40;
            return 20;
        };
        int glR1 = ganglieRisk(opponent, 1);
        int glR2 = ganglieRisk(opponent, 2);
        bool glNoSha = (glR1 >= 60);
        bool glNoDuel = (glR2 >= 55);
        bool foeGuanxing = (opponent->general != NULL && opponent->general->hasGuanxing());
        bool foeGuicai = (opponent->general != NULL && opponent->general->isGuicai() && !opponent->handCards.empty());

        AiCandidate best;

        // ==================== 1. 危急生存 / 过牌 / 换牌先手 ====================
        // (1a) 【桃】回血：危急（hp<=2）高优先；健康缺血（hp>=3）让位于更低成本回血（白银狮子/青囊/结姻/桃园），
        // 且多人局场上存在濒危公开友方（hp<=1）且手牌未溢出时保留 1 张【桃】留作回合外救人。
        if (current->hp < current->maxHp && current->findCard(CARD_TAO) != -1) {
            if (current->hp <= 1) {
                considerAction(best, AI_ACT_TAO, 135, 0, current);
            } else if (current->hp == 2) {
                considerAction(best, AI_ACT_TAO, 108, 0, current);
            } else {
                bool holdForAlly = false;
                if (tactical && isMultiPlayerMode() && !isOverflow && current->countCard(CARD_TAO) <= 1) {
                    for (size_t k = 0; k < seatOrder.size(); ++k) {
                        Player* q = seatOrder[k];
                        if (q != NULL && !q->isDead && q != current && aiIsAlly(current, q) && q->hp <= 1) {
                            holdForAlly = true;
                            break;
                        }
                    }
                }
                if (!holdForAlly) {
                    considerAction(best, AI_ACT_TAO, isOverflow ? 86 : 62, 0, current);
                }
            }
        }
        // (1b) 黄盖【苦肉】安全过牌
        if (current->general != NULL && current->general->isKurou() && aiShouldKurou(current, opponent)) {
            int kScore = (current->hp >= 3) ? 122 : ((current->hp == 2) ? 114 : 106);
            considerAction(best, AI_ACT_KUROU, kScore, 0, current);
        }
        // (1c) 【无中生有】先手过牌（高于普通装武器，避免先装弱武器再摸到强武器白浪费）
        if (current->findCard(CARD_WUZHONGSHENGYOU) != -1) {
            considerAction(best, AI_ACT_WUZHONG, 112, 0, current);
        }
        // (1d) 孙权【制衡】前置换牌（把废牌/多余杀/受伤白银狮子一起制衡过牌后再打新牌）
        if (current->general != NULL && current->general->isZhiheng() && !current->zhihengUsed) {
            vector<int> zPicks = aiPickZhihengCards(current, opponent);
            if (!zPicks.empty()) {
                bool swapBaiyin = (current->hp < current->maxHp && current->armorType() == CARD_BAIYIN_SHI);
                int zScore = 99 + min(8, (int)zPicks.size() * 2) + (swapBaiyin ? 4 : 0);
                considerAction(best, AI_ACT_ZHIHENG, zScore, (int)zPicks.size(), current);
            }
        }
        // (1e) 【五谷丰登】多人局评估阵营收益（敌众我寡不白送牌）
        if (current->findCard(CARD_WUGU) != -1) {
            int wScore = aiWuguScore(current, isOverflow);
            if (wScore > 0) considerAction(best, AI_ACT_WUGU, wScore, 0, opponent);
        }
        // (1f) 【桃园结义】低成本群体回血（健康缺血时高于直接吃桃）
        {
            bool taoyuanOK = isMultiPlayerMode()
                ? teamTaoyuanGood(current)
                : (current->hp < current->maxHp && (opponent->hp >= opponent->maxHp || current->hp <= opponent->hp));
            if (current->findCard(CARD_TAOYUAN) != -1 && taoyuanOK) {
                considerAction(best, AI_ACT_TAOYUAN, (current->hp <= 2) ? 104 : 88, 0, opponent);
            }
        }

        // ==================== 2. 破防拆顺与解救友方判定区 ====================
        // (2a) 【顺手牵羊】先手抢牌破防
        if (current->findCard(CARD_SHUNSHOU) != -1) {
            Player* st = aiPickTarget(current, CARD_SHUNSHOU);
            if (st != NULL && aiWorthDisrupting(st, true, current) && trickTargetInRange(current, st, CARD_SHUNSHOU)) {
                bool keyBreak = (st->armorType() == CARD_RENWANG_DUN || st->armorType() == CARD_BAGUA_ZHEN
                    || st->armorType() == CARD_TENGJIA || st->weaponType() == CARD_ZHUGE_LIANNU || st->hasDefMount());
                int sc = 96 + (keyBreak ? 8 : 0) + ((st->hp <= 1 || st->handCards.size() <= 1) ? 3 : 0);
                considerAction(best, AI_ACT_SHUNSHOU, sc, 0, st);
            }
        }
        // (2b) 【过河拆桥】解救友方判定区（极高分）或破除对手防具/+1马/连弩
        if (current->findCard(CARD_GUOHECHAIQIAO) != -1) {
            Player* gt = isMultiPlayerMode() ? aiPickDisruptTarget(current, false) : aiPickTarget(current, CARD_GUOHECHAIQIAO);
            if (gt != NULL && aiWorthDisrupting(gt, false, current)) {
                if (aiIsAlly(current, gt)) {
                    int sc = gt->hasJudgeCard(CARD_LEBUSISHU) ? 125
                           : (gt->hasJudgeCard(CARD_BINGLIANGCUNDUAN) ? 118 : 112);
                    considerAction(best, AI_ACT_GUOHE, sc, 1, gt);
                } else {
                    bool keyBreak = (gt->armorType() == CARD_RENWANG_DUN || gt->armorType() == CARD_BAGUA_ZHEN
                        || gt->armorType() == CARD_TENGJIA || gt->weaponType() == CARD_ZHUGE_LIANNU || gt->hasDefMount());
                    considerAction(best, AI_ACT_GUOHE, 92 + (keyBreak ? 8 : 0), 0, gt);
                }
            }
        }
        // (2c) 甘宁【奇袭】黑牌当过河拆桥
        if (current->general != NULL && current->general->isQixi()) {
            Player* qt = isMultiPlayerMode() ? aiPickDisruptTarget(current, false) : aiPickTarget(current, CARD_GUOHECHAIQIAO);
            if (qt != NULL && aiWorthDisrupting(qt, false, current)) {
                bool allyJudge = aiIsAlly(current, qt);
                int qi = aiPickQixiCard(current, opponent, allyJudge);
                if (qi != -1) {
                    if (allyJudge) {
                        int sc = qt->hasJudgeCard(CARD_LEBUSISHU) ? 120
                               : (qt->hasJudgeCard(CARD_BINGLIANGCUNDUAN) ? 114 : 108);
                        considerAction(best, AI_ACT_QIXI, sc, qi, qt);
                    } else {
                        bool keyBreak = (qt->armorType() == CARD_RENWANG_DUN || qt->armorType() == CARD_BAGUA_ZHEN
                            || qt->armorType() == CARD_TENGJIA || qt->weaponType() == CARD_ZHUGE_LIANNU || qt->hasDefMount());
                        considerAction(best, AI_ACT_QIXI, 88 + (keyBreak ? 7 : 0), qi, qt);
                    }
                }
            }
        }

        // ==================== 3. 装备联动（白银狮子/枭姬/连营/连弩保护/突袭） ====================
        {
            int curWScore = current->hasWeapon() ? weaponScoreVsEnemies(current, (CardType)current->weaponType()) : 0;
            int curAScore = current->hasArmor() ? armorScoreVsEnemies(current, (CardType)current->armorType()) : 0;
            int usableShaCount = current->countCard(CARD_SHA);
            if (current->general != NULL) usableShaCount += (int)collectConvertSha(current).size();
            bool liannuCanHit = false;
            if (isMultiPlayerMode()) {
                vector<Player*> foes = enemiesOf(current);
                for (size_t k = 0; k < foes.size(); ++k) {
                    if (foes[k] != NULL && !foes[k]->isDead && inShaRange(current, foes[k]) && !kongchengBlocks(foes[k])) {
                        liannuCanHit = true; break;
                    }
                }
            } else {
                liannuCanHit = (!opponent->isDead && shaInRange);
            }
            bool protectLiannu = (tactical && current->weaponType() == CARD_ZHUGE_LIANNU && usableShaCount >= 2 && liannuCanHit);
            if (protectLiannu) curWScore += 70;
            bool hasXiaoji = (tactical && current->general != NULL && current->general->hasXiaoji());
            bool lianyingSingleEquip = (tactical && current->general != NULL && current->general->hasLianying()
                && current->handCards.size() == 1
                && (isWeaponCard(current->handCards[0].type) || isArmorCard(current->handCards[0].type) || isMountCard(current->handCards[0].type)));
            int tuxiBonus = aiEnemyHasTuxi(current) ? 15 : 0;
            int bestEqIdx = -1, bestEqEv = 0, bestEqGain = 0;
            for (size_t i = 0; i < current->handCards.size(); ++i) {
                CardType t = current->handCards[i].type;
                int gain = 0, ev = 0;
                if (isWeaponCard(t)) {
                    int s = weaponScoreVsEnemies(current, t) + tuxiBonus;
                    if (hasXiaoji && current->hasWeapon() && !protectLiannu) s += 24;
                    if (lianyingSingleEquip) s += 25;
                    if (s <= curWScore) continue;
                    gain = s - curWScore;
                    ev = 76 + min(14, gain / 5);
                    if (hasXiaoji && current->hasWeapon() && !protectLiannu) ev = max(ev, 102);
                    if (lianyingSingleEquip) ev = max(ev, 98);
                    if (canUseShaNow && !shaInRange && current->countCard(CARD_SHA) > 0
                        && distanceBetween(current, opponent) <= weaponRangeOf(t)) ev = max(ev, 91);
                    if (t == CARD_ZHUGE_LIANNU && usableShaCount >= 2) ev = max(ev, 91);
                    if ((t == CARD_QINGGANG && opponent->hasArmor()) || (t == CARD_ZHUQUE && opponent->armorType() == CARD_TENGJIA)) ev = max(ev, 90);
                } else if (isArmorCard(t)) {
                    int s = armorScoreVsEnemies(current, t) + tuxiBonus;
                    bool swapBaiyinHeal = (tactical && current->armorType() == CARD_BAIYIN_SHI && current->hp < current->maxHp);
                    if (swapBaiyinHeal) s += (current->hp <= 1) ? 55 : ((current->hp <= 2) ? 38 : 26);
                    bool xiaojiArmor = (hasXiaoji && current->hasArmor() && !(current->hp <= 1 && current->armorType() != CARD_BAIYIN_SHI));
                    if (xiaojiArmor) s += 24;
                    if (lianyingSingleEquip) s += 25;
                    if (s <= curAScore) continue;
                    gain = s - curAScore;
                    ev = 78 + min(12, gain / 5);
                    if (swapBaiyinHeal) ev = (current->hp <= 1) ? 138 : ((current->hp <= 2) ? 110 : 98);
                    else if (xiaojiArmor) ev = max(ev, 102);
                    if (lianyingSingleEquip) ev = max(ev, 98);
                } else if (isMountCard(t)) {
                    int s = mountScoreVsEnemies(current, t) + tuxiBonus;
                    bool empty = isOffMountCard(t) ? !current->hasOffMount() : !current->hasDefMount();
                    int curMScore = 0;
                    if (!empty) {
                        CardType curMt = isOffMountCard(t) ? (CardType)current->offMountType() : (CardType)current->defMountType();
                        curMScore = mountScoreVsEnemies(current, curMt) + tuxiBonus;
                    }
                    if (hasXiaoji && !empty) s += 24;
                    if (lianyingSingleEquip) s += 25;
                    if (s <= curMScore) continue;
                    gain = s - curMScore;
                    ev = 77 + min(12, gain / 5);
                    if (hasXiaoji && !empty) ev = max(ev, 102);
                    if (lianyingSingleEquip) ev = max(ev, 98);
                } else {
                    continue;
                }
                if (ev > bestEqEv || (ev == bestEqEv && gain > bestEqGain)) {
                    bestEqEv = ev; bestEqGain = gain; bestEqIdx = (int)i;
                }
            }
            if (bestEqIdx >= 0) considerAction(best, AI_ACT_EQUIP, bestEqEv, bestEqIdx, current);
        }

        // ==================== 4. 控场、铁索连环与借刀杀人 ====================
        // (4a) 【铁索连环】：有属性源且有未横置目标时先横置（88 > 火攻/属性杀），否则提前重铸过牌（94）
        if (current->findCard(CARD_TIESUO) != -1) {
            bool hasElemSource = (current->findCard(CARD_HUOGONG) != -1);
            for (size_t i = 0; i < current->handCards.size(); ++i) {
                if (current->handCards[i].type == CARD_SHA && current->handCards[i].attr != ELEM_NONE) hasElemSource = true;
            }
            if (current->weaponType() == CARD_ZHUQUE && current->findCard(CARD_SHA) != -1) hasElemSource = true;
            bool canChain = false;
            if (hasElemSource) {
                if (isMultiPlayerMode()) {
                    Player* tt = aiPickTarget(current, CARD_TIESUO);
                    canChain = (tt != NULL && !tt->chained);
                } else {
                    canChain = !opponent->chained;
                }
            }
            if (canChain) considerAction(best, AI_ACT_TIESUO_CHAIN, 88, 1, opponent);
            else considerAction(best, AI_ACT_TIESUO_RECAST, 94, 4, opponent);
        }
        // (4b) 延时锦囊【乐不思蜀】/【兵粮寸断】与大乔【国色】（对齐官方规则：按 !hasJudgeCard 允许叠加）
        {
            Player* lt = aiPickTarget(current, CARD_LEBUSISHU);
            Player* bt = aiPickTarget(current, CARD_BINGLIANGCUNDUAN);
            bool ltGuicai = (lt != NULL && lt->general != NULL && lt->general->isGuicai() && !lt->handCards.empty());
            bool btGuicai = (bt != NULL && bt->general != NULL && bt->general->isGuicai() && !bt->handCards.empty());
            if (lt != NULL && !lt->hasJudgeCard(CARD_LEBUSISHU) && !ltGuicai
                && current->findCard(CARD_LEBUSISHU) != -1
                && (lt->handCards.size() >= 1 || lt->totalCards() >= 1 || lt->hp <= 2)) {
                int sc = 89 + ((lt->weaponType() == CARD_ZHUGE_LIANNU
                    || (lt->general != NULL && lt->general->shaLimit() > 1)
                    || lt->handCards.size() >= 3) ? 5 : 0);
                considerAction(best, AI_ACT_LEBU, sc, 0, lt);
            }
            if (bt != NULL && !bt->hasJudgeCard(CARD_BINGLIANGCUNDUAN) && !btGuicai
                && current->findCard(CARD_BINGLIANGCUNDUAN) != -1
                && trickTargetInRange(current, bt, CARD_BINGLIANGCUNDUAN)) {
                int sc = 87 + (bt->handCards.size() <= 2 ? 3 : 0);
                considerAction(best, AI_ACT_BINGLIANG, sc, 0, bt);
            }
            if (current->general != NULL && current->general->hasGuose()
                && current->findCard(CARD_LEBUSISHU) == -1
                && lt != NULL && !lt->hasJudgeCard(CARD_LEBUSISHU) && !ltGuicai && lt->totalCards() > 0) {
                int gi = aiPickGuoseCard(current, opponent, false);
                if (gi != -1) considerAction(best, AI_ACT_GUOSE, 86, gi, lt);
            }
        }
        // (4c) 【借刀杀人】
        if (current->findCard(CARD_JIEDAO) != -1) {
            Player* victim = isMultiPlayerMode() ? aiPickJiedaoVictim(current)
                : ((opponent->hasWeapon() && inShaRange(opponent, current)) ? opponent : NULL);
            if (victim != NULL) considerAction(best, AI_ACT_JIEDAO, 85, 0, victim);
        }

        // ==================== 5. 伤害连招顺序（南蛮 > 决斗，万箭 > 酒杀 > 杀） ====================
        // (5a) 【南蛮入侵】（常规正期望 + 安全溢出防弃校验 teamAoeValue >= 0.0）
        if (current->findCard(CARD_NANMANRUQIN) != -1) {
            bool useNm = false;
            bool safeOverflow = false;
            if (isMultiPlayerMode()) {
                double aoeVal = teamAoeValue(current, CARD_NANMANRUQIN);
                useNm = (aoeVal >= 0.5) || (hasDuel && aoeVal >= -0.25);
                safeOverflow = (isOverflow && aoeVal >= 0.0);
            } else {
                useNm = (opponent->armorType() != CARD_TENGJIA) && (hasDuel || pSha <= 50) && glR1 < 70;
                safeOverflow = isOverflow && (opponent->armorType() != CARD_TENGJIA) && glR1 < 70;
            }
            if (useNm) considerAction(best, AI_ACT_NANMAN, hasDuel ? 86 : 83, 0, opponent);
            else if (safeOverflow) considerAction(best, AI_ACT_NANMAN, 38, 1, opponent);
        }
        // (5b) 【万箭齐发】（先逼闪再接酒杀/杀 + 安全溢出防弃校验 teamAoeValue >= 0.0）
        {
            bool followUpSha = canUseShaNow && shaInRange && aiHasEffectiveSha(current, opponent);
            bool followUpZhangba = canUseShaNow && shaInRange && current->weaponType() == CARD_ZHANGBA_MAO
                && (int)current->handCards.size() >= 3;
            bool hasFollowUpAttack = followUpSha || followUpZhangba;
            if (current->findCard(CARD_WANJIANQIFA) != -1) {
                bool useWj = false;
                bool safeOverflow = false;
                if (isMultiPlayerMode()) {
                    double aoeVal = teamAoeValue(current, CARD_WANJIANQIFA);
                    useWj = (aoeVal >= 0.5 && (hasFollowUpAttack || pShan < 60)) || (aoeVal >= 1.3);
                    safeOverflow = (isOverflow && aoeVal >= 0.0);
                } else {
                    useWj = (opponent->armorType() != CARD_TENGJIA) && (hasFollowUpAttack || pShan < 50) && glR1 < 70;
                    safeOverflow = isOverflow && (opponent->armorType() != CARD_TENGJIA) && glR1 < 70;
                }
                if (useWj) considerAction(best, AI_ACT_WANJIAN, hasFollowUpAttack ? 85 : 81, 0, opponent);
                else if (safeOverflow) considerAction(best, AI_ACT_WANJIAN, 30, 1, opponent);
            }
        }
        // (5c) 【火攻】（明牌必中/藤甲/铁索传导高优先；花色单一且无明牌依据则克制）
        if (current->findCard(CARD_HUOGONG) != -1) {
            Player* hg = aiPickTarget(current, CARD_HUOGONG);
            if (hg != NULL && !hg->handCards.empty()) {
                int matched = 0, poolTotal = 0;
                int knownSuit = tactical ? aiHuogongKnownSuit(current, hg) : -1; // 标准难度不启用明牌火攻必中连招
                int pHuo = estimateHuogong(current, hg, matched, poolTotal);
                int huoThreshold = (hg->hp <= 1) ? 35 : 50;
                bool ownSuit[4] = { false, false, false, false };
                for (size_t k = 0; k < current->handCards.size(); ++k) {
                    const Card& c = current->handCards[k];
                    if (c.type == CARD_HUOGONG) continue;
                    if (c.suit >= 0 && c.suit < 4 && cardKeepValue(current, c.type) < 60) ownSuit[c.suit] = true;
                }
                int ownSuitKinds = 0;
                for (int su = 0; su < 4; ++su) if (ownSuit[su]) ++ownSuitKinds;
                bool lethalFire = (hg->hp <= 1) || (hg->hp <= 2 && hg->armorType() == CARD_TENGJIA);
                if (knownSuit != -1) {
                    huoThreshold = 0;
                } else {
                    if (hg->armorType() == CARD_TENGJIA) huoThreshold = max(10, huoThreshold - 20);
                    if (hg->chained) huoThreshold = max(10, huoThreshold - 10);
                    if (ownSuitKinds <= 1 && !lethalFire) huoThreshold += 20;
                }
                if (pHuo >= huoThreshold) {
                    int sc = 74 + (knownSuit != -1 ? 8 : 0)
                           + (hg->armorType() == CARD_TENGJIA ? 4 : 0)
                           + (hg->chained ? 2 : 0);
                    considerAction(best, AI_ACT_HUOGONG, sc, 0, hg);
                }
            }
        }
        // (5d) 【酒杀】连招（高手档专属：高于普通杀与决斗，低于逼闪的万箭齐发）
        if (tactical) {
            int jiuBonus = 0;
            if (aiCanJiuSha(current, opponent, pShan, glR2, &jiuBonus)) {
                considerAction(best, AI_ACT_JIU_SHA, 78 + min(5, jiuBonus), 0, opponent);
            }
        }
        // (5e) 【决斗】（先于普通杀以保留己方杀作弹药；溢出时同样严格校验 aiShouldDuel 与非自杀）
        if (hasDuel) {
            Player* dt = aiPickTarget(current, CARD_JU_DUEL);
            if (dt != NULL && !kongchengBlocks(dt) && !glNoDuel) {
                int dtSha = estimateResponse(current, dt, CARD_SHA);
                bool noSuicide = !(current->hp <= 1 && current->countCard(CARD_SHA) == 0 && !dt->handCards.empty());
                if (noSuicide && aiShouldDuel(current, dt, dtSha)) {
                    considerAction(best, AI_ACT_DUEL, 73 + (dt->hp <= 1 ? 3 : 0), 0, dt);
                }
            }
        }
        // (5f) 常规【杀】 / 【丈八蛇矛】 / 【武圣】【龙胆】转化杀
        if (canUseShaNow && shaInRange && !kongchengBlocks(opponent) && aiHasEffectiveSha(current, opponent) && !glNoSha) {
            considerAction(best, AI_ACT_SHA, 68 + (opponent->hp <= 1 ? 3 : 0), 0, opponent);
        }
        if (current->weaponType() == CARD_ZHANGBA_MAO && current->shaUsedCount < shaLimitFor(current)
            && shaInRange && !kongchengBlocks(opponent) && opponent->armorType() != CARD_TENGJIA
            && glR2 < 60 && !aiHasEffectiveSha(current, opponent) && (int)current->handCards.size() >= 2) {
            considerAction(best, AI_ACT_ZHANGBA, 64, 0, opponent);
        }
        if (current->general != NULL && !current->general->convertTag().empty()
            && shaInRange && !kongchengBlocks(opponent) && !glNoSha
            && !aiHasEffectiveSha(current, opponent) && canUseShaNow) {
            int ci = aiPickConvertShaIndex(current, opponent);
            if (ci == -1 && current->general->canConvertFromEquip()) {
                int hs2 = (int)current->handCards.size();
                int bestVal = 100000;
                for (int r = hs2; r < ownCardCount(current); ++r) {
                    Card c;
                    if (!ownCardAt(current, r, c)) continue;
                    if (c.type == CARD_SHA || !current->general->canActAsSha(c)) continue;
                    Card v(CARD_SHA, c.suit, c.point, ELEM_NONE);
                    bool usingW = (current->hasWeapon() && r == hs2);
                    if (usingW && current->weaponType() == CARD_ZHUQUE && opponent->armorType() == CARD_TENGJIA) continue;
                    if (!shaCardEffective(current, opponent, v)) continue;
                    if (distanceBetween(current, opponent) > attackRangeIfUseOwnCard(current, r)) continue;
                    int val = 45;
                    if (val < bestVal) { bestVal = val; ci = r; }
                }
            }
            if (ci != -1) considerAction(best, AI_ACT_CONVERT_SHA, 62, ci, opponent);
        }

        // ==================== 6. 武将主动技能（含低成本回血与控制） ====================
        if (current->general != NULL) {
            // 华佗【青囊】（低成本回血，健康缺血时高于吃桃）
            if (current->general->isQingnang() && !current->qingnangUsed && !(current->aiTriedMask & AI_TRIED_QINGNANG)
                && !current->handCards.empty()) {
                Player* bestHeal = NULL;
                int lowestCardVal = 1000;
                for (size_t k = 0; k < current->handCards.size(); ++k) {
                    lowestCardVal = min(lowestCardVal, aiKeepValue(current, current->handCards[k].type));
                }
                for (size_t k = 0; k < seatOrder.size(); ++k) {
                    Player* q = seatOrder[k];
                    if (q == NULL || q->isDead || q->hp >= q->maxHp) continue;
                    if (q != current && !aiIsAlly(current, q)) continue;
                    if (bestHeal == NULL || q->hp < bestHeal->hp) bestHeal = q;
                }
                if (bestHeal != NULL && (lowestCardVal < 75 || bestHeal->hp <= 1)) {
                    int sc = (bestHeal->hp <= 1) ? 118 : ((bestHeal->hp == 2) ? 102 : 86);
                    considerAction(best, AI_ACT_QINGNANG, sc, 0, bestHeal);
                }
            }
            // 孙尚香【结姻】（双回血，健康缺血时高于吃桃）
            if (current->general->isJieyin() && !current->jieyinUsed && !(current->aiTriedMask & AI_TRIED_JIEYIN)
                && current->handCards.size() >= 2) {
                Player* bestMale = NULL;
                for (size_t k = 0; k < seatOrder.size(); ++k) {
                    Player* q = seatOrder[k];
                    if (q == NULL || q->isDead || q == current || q->general == NULL || q->general->isFemale()) continue;
                    if (q->hp >= q->maxHp || !aiIsAlly(current, q)) continue;
                    if (bestMale == NULL || (q->maxHp - q->hp) > (bestMale->maxHp - bestMale->hp)) bestMale = q;
                }
                if (bestMale != NULL) {
                    int m1 = 1000, m2 = 1000;
                    for (size_t k = 0; k < current->handCards.size(); ++k) {
                        int v = aiKeepValue(current, current->handCards[k].type);
                        if (v < m1) { m2 = m1; m1 = v; } else if (v < m2) m2 = v;
                    }
                    bool desp = (current->hp <= 1 || bestMale->hp <= 1);
                    if (m1 + m2 <= 150 || desp) {
                        considerAction(best, AI_ACT_JIEYIN, desp ? 116 : 84, 0, bestMale);
                    }
                }
            }
            // 刘备【仁德】
            if (current->general->isRende() && !(current->aiTriedMask & AI_TRIED_RENDE) && !current->handCards.empty()) {
                Player* ally = NULL;
                for (size_t k = 0; k < seatOrder.size(); ++k) {
                    Player* q = seatOrder[k];
                    if (q != NULL && !q->isDead && q != current && aiIsAlly(current, q)) { ally = q; break; }
                }
                if (ally != NULL) {
                    bool needHeal = (current->hp < current->maxHp || ally->hp < ally->maxHp) && !current->rendenHealed;
                    if (needHeal || isOverflow) {
                        int sc = (needHeal && current->hp <= 2) ? 95 : (needHeal ? 75 : 54);
                        considerAction(best, AI_ACT_RENDE, sc, 0, ally);
                    }
                }
            }
            // 貂蝉【离间】
            if (current->general->isLijian() && !current->lijianUsed && !(current->aiTriedMask & AI_TRIED_LIJIAN)
                && ownCardCount(current) > 0) {
                int foeMales = 0, nonKc = 0;
                for (size_t k = 0; k < seatOrder.size(); ++k) {
                    Player* q = seatOrder[k];
                    if (q == NULL || q->isDead || q == current || q->general == NULL || q->general->isFemale()) continue;
                    if (!aiIsFoe(current, q)) continue;
                    ++foeMales;
                    if (!kongchengBlocks(q)) ++nonKc;
                }
                if (foeMales >= 2 && nonKc >= 1) considerAction(best, AI_ACT_LIJIAN, 72, 0, opponent);
            }
            // 周瑜【反间】
            if (current->general->isFanjian() && !current->fanjianUsed && !(current->aiTriedMask & AI_TRIED_FANJIAN)
                && current->handCards.size() >= 2) {
                bool twoSuits = false;
                for (size_t k = 1; k < current->handCards.size(); ++k) {
                    if (current->handCards[k].suit != current->handCards[0].suit) { twoSuits = true; break; }
                }
                if (twoSuits) considerAction(best, AI_ACT_FANJIAN, 66, 0, opponent);
            }
            // 主公技【激将】
            if (hasJijiangActive(current) && !current->jijiangTried && canUseShaNow && shaInRange
                && !kongchengBlocks(opponent) && !aiHasEffectiveSha(current, opponent)) {
                bool hasShuAlly = false;
                for (size_t k = 0; k < seatOrder.size(); ++k) {
                    Player* q = seatOrder[k];
                    if (q != NULL && !q->isDead && q != current && aiIsAlly(current, q)
                        && q->general != NULL && q->general->faction() == 2 && !q->handCards.empty()) {
                        hasShuAlly = true; break;
                    }
                }
                if (hasShuAlly) considerAction(best, AI_ACT_JIJIANG, 60, 0, opponent);
                else current->jijiangTried = true;
            }
        }

        // ==================== 7. 闪电与诸葛亮【空城】收尾 ====================
        if (!current->hasJudgeCard(CARD_SHANDIAN) && current->findCard(CARD_SHANDIAN) != -1
            && !foeGuanxing && !foeGuicai) {
            if (current->findCard(CARD_WUXIE) != -1) {
                considerAction(best, AI_ACT_SHANDIAN, 48, 0, opponent);
            } else if (isOverflow && current->hp >= 3) {
                considerAction(best, AI_ACT_SHANDIAN, 26, 1, opponent);
            }
        }
        if (current->general != NULL && current->general->hasKongcheng() && !current->handCards.empty()
            && !opponent->isDead
            && !(current->hp < current->maxHp && current->findCard(CARD_TAO) != -1)
            && current->findCard(CARD_WUXIE) == -1) {
            if (!current->hasUsedJiu && current->findCard(CARD_JIU) != -1) {
                considerAction(best, AI_ACT_KONGCHENG, 18, 1, opponent);
            } else if (current->findCard(CARD_LEBUSISHU) != -1 && !opponent->hasJudgeCard(CARD_LEBUSISHU)
                       && !qianxunBlocks(opponent, CARD_LEBUSISHU)) {
                considerAction(best, AI_ACT_KONGCHENG, 18, 2, opponent);
            } else if (current->findCard(CARD_BINGLIANGCUNDUAN) != -1 && !opponent->hasJudgeCard(CARD_BINGLIANGCUNDUAN)
                       && trickTargetInRange(current, opponent, CARD_BINGLIANGCUNDUAN)) {
                considerAction(best, AI_ACT_KONGCHENG, 18, 3, opponent);
            }
        }

        // ==================== 执行最高 EV 候选动作 ====================
        if (best.kind == AI_ACT_NONE || best.score <= 0) break;
        switch (best.kind) {
        case AI_ACT_KUROU:
            cout << "AI 决策(苦肉)：体力 " << current->hp << "，手牌 " << current->handCards.size()
                 << (current->hp == 1 ? " 张（有【桃】自救，苦肉换牌）" : " 张（苦肉补牌）")
                 << "，发动【苦肉】。" << endl;
            useKurouSkill(current);
            break;
        case AI_ACT_TAO:
            cout << "AI 决策(回血)：血量未满，使用【桃】。" << endl;
            useTao(current);
            break;
        case AI_ACT_WUZHONG:
            cout << "AI 决策(过牌)：使用【无中生有】补充手牌。" << endl;
            useWuzhongshengyou(current);
            break;
        case AI_ACT_ZHIHENG:
            if (!useZhihengSkill(current)) current->zhihengUsed = true;
            break;
        case AI_ACT_WUGU:
            cout << "AI 决策(过牌)：使用【五谷丰登】，先手挑选收益牌。" << endl;
            useWugu(current, opponent);
            break;
        case AI_ACT_TAOYUAN:
            cout << "AI 决策(回复)：使用【桃园结义】，回复体力。" << endl;
            useTaoyuan(current, opponent);
            break;
        case AI_ACT_EQUIP:
            equipCard(current, best.arg1);
            break;
        case AI_ACT_SHUNSHOU:
            cout << "AI 决策(削弱)：用【顺手牵羊】抢 " << best.target->name << " 的牌，优先拿走关键装备。" << endl;
            useShunshou(current, best.target);
            break;
        case AI_ACT_GUOHE:
            if (best.arg1 == 1) {
                cout << "AI 决策(解控)：友方 " << best.target->name << " 判定区有延时锦囊，用【过河拆桥】帮其拆除。" << endl;
            } else {
                cout << "AI 决策(削弱)：先【过河拆桥】拆 " << best.target->name << " 的牌，优先拆掉关键装备。" << endl;
            }
            useGuohe(current, best.target);
            break;
        case AI_ACT_QIXI: {
            Card qc;
            ownCardAt(current, best.arg1, qc);
            bool allyJudge = aiIsAlly(current, best.target);
            cout << "AI 决策(奇袭)：将黑色牌" << cardLabel(qc)
                 << (best.arg1 >= (int)current->handCards.size() ? "（装备区）" : "")
                 << " 当【过河拆桥】对 " << (allyJudge ? "友方 " : "") << best.target->name << " 使用。" << endl;
            useQixiAsGuohe(current, best.target, best.arg1);
            break;
        }
        case AI_ACT_LEBU:
            cout << "AI 决策(控场)：" << best.target->name << " 手牌 " << best.target->handCards.size()
                 << " 张，贴【乐不思蜀】限制其出牌阶段。" << endl;
            useDelayJudge(current, best.target, CARD_LEBUSISHU);
            break;
        case AI_ACT_BINGLIANG:
            cout << "AI 决策(控场)：对 " << best.target->name << " 贴【兵粮寸断】，断掉其下回合 2 张摸牌。" << endl;
            useDelayJudge(current, best.target, CARD_BINGLIANGCUNDUAN);
            break;
        case AI_ACT_GUOSE: {
            Card gc;
            ownCardAt(current, best.arg1, gc);
            cout << "AI 决策(国色)：将方块牌" << cardLabel(gc)
                 << (best.arg1 >= (int)current->handCards.size() ? "（装备区）" : "")
                 << " 当【乐不思蜀】对 " << best.target->name << " 使用。" << endl;
            useGuoseAsLebu(current, best.target, best.arg1);
            break;
        }
        case AI_ACT_TIESUO_CHAIN:
            cout << "AI 决策(铁索)：手有属性伤害来源，横置目标准备传导属性伤害。" << endl;
            useTiesuo(current, best.target, 1);
            break;
        case AI_ACT_TIESUO_RECAST:
            cout << "AI 决策(铁索)：暂无属性伤害来源或可横置目标均已横置，重铸【铁索连环】换一张牌。" << endl;
            useTiesuo(current, best.target, 4);
            break;
        case AI_ACT_JIEDAO:
            cout << "AI 决策(借刀)：" << best.target->name << " 装备武器，使用【借刀杀人】逼其出杀或交出武器。" << endl;
            useJiedao(current, best.target);
            break;
        case AI_ACT_NANMAN:
            cout << (best.arg1 == 1 ? "AI 决策(防弃)：手牌溢出且评估安全，使用【南蛮入侵】。"
                                    : "AI 决策(进攻)：使用【南蛮入侵】消耗对手【杀】或造成伤害。") << endl;
            useNanman(current, best.target);
            break;
        case AI_ACT_WANJIAN:
            cout << (best.arg1 == 1 ? "AI 决策(防弃)：手牌溢出且评估安全，使用【万箭齐发】。"
                                    : "AI 决策(进攻)：使用【万箭齐发】逼出【闪】或造成伤害。") << endl;
            useWanjian(current, best.target);
            break;
        case AI_ACT_HUOGONG:
            cout << "AI 决策(火攻)：对 " << best.target->name << " 使用【火攻】。" << endl;
            useHuogong(current, best.target);
            break;
        case AI_ACT_JIU_SHA:
            if (!aiTryJiuSha(current, best.target, pShan, glR2)) {
                // 保底防死循环（正常与 aiCanJiuSha 严格一致不会触发）
                safetyLimit = 0;
            }
            break;
        case AI_ACT_DUEL:
            cout << "AI 决策(决斗)：对 " << best.target->name << " 发起【决斗】。" << endl;
            useDuel(current, best.target);
            break;
        case AI_ACT_SHA:
            if (best.target->armorType() == CARD_RENWANG_DUN) {
                cout << "AI 应对【仁王盾】：跳过黑色【杀】，只使用红色【杀】。" << endl;
            }
            useSha(current, best.target);
            break;
        case AI_ACT_ZHANGBA:
            cout << "AI 决策(丈八)：无有效【杀】，两牌当杀。" << endl;
            useZhangba(current, best.target);
            break;
        case AI_ACT_CONVERT_SHA: {
            Card convCard;
            ownCardAt(current, best.arg1, convCard);
            cout << "AI 决策(" << current->general->convertTag() << ")：把"
                 << cardLabel(convCard) << (best.arg1 >= (int)current->handCards.size() ? "（装备区）" : "")
                 << " 当【杀】使用。" << endl;
            useShaWithCard(current, best.target, best.arg1, current->general->convertTag());
            break;
        }
        case AI_ACT_RENDE:
            current->aiTriedMask |= AI_TRIED_RENDE;
            useRendeSkill(current);
            break;
        case AI_ACT_JIEYIN:
            current->aiTriedMask |= AI_TRIED_JIEYIN;
            useJieyinSkill(current);
            break;
        case AI_ACT_QINGNANG:
            current->aiTriedMask |= AI_TRIED_QINGNANG;
            useQingnangSkill(current);
            break;
        case AI_ACT_LIJIAN:
            current->aiTriedMask |= AI_TRIED_LIJIAN;
            useLijianSkill(current);
            break;
        case AI_ACT_FANJIAN:
            current->aiTriedMask |= AI_TRIED_FANJIAN;
            useFanjianSkill(current);
            break;
        case AI_ACT_JIJIANG:
            cout << "AI 决策(激将)：手中没有有效【杀】，尝试发动主公技【激将】向同势力角色借【杀】。" << endl;
            useJijiang(current, best.target);
            break;
        case AI_ACT_SHANDIAN:
            cout << (best.arg1 == 1 ? "AI 决策(防弃)：手牌溢出且血量健康，挂【闪电】避免被弃。"
                                    : "AI 决策(闪电)：手握【无懈可击】自保，挂【闪电】博弈。") << endl;
            useDelayJudge(current, best.target, CARD_SHANDIAN);
            break;
        case AI_ACT_KONGCHENG:
            if (best.arg1 == 1) {
                cout << "AI 决策(空城)：用掉手中的【酒】，尽量清空手牌以进入【空城】。" << endl;
                useJiu(current);
            } else if (best.arg1 == 2) {
                cout << "AI 决策(空城)：把手中的【乐不思蜀】贴给 " << best.target->name << "，清空手牌进入【空城】。" << endl;
                useDelayJudge(current, best.target, CARD_LEBUSISHU);
            } else {
                cout << "AI 决策(空城)：把手中的【兵粮寸断】贴给 " << best.target->name << "，清空手牌进入【空城】。" << endl;
                useDelayJudge(current, best.target, CARD_BINGLIANGCUNDUAN);
            }
            break;
        default:
            safetyLimit = 0;
            break;
        }
    }
    cout << "AI 评估：出牌阶段结束。" << endl;
}

// ==================== 休闲/入门 AI 出牌（v1.4.0 AI_CASUAL）====================
// 基础直接出牌逻辑：回血 → 无中 → 简单换装（空槽或更高基础分）→ 顺手/过河 → 有效【杀】→ 低风险决斗 → 安全 AOE；
// 不启用精确贝叶斯槽位消元、不进行酒杀/丈八/转化杀/明牌火攻/铁索传导/武将主动技能等高级连招与装备技能联动。
void Game::aiPlayPhaseCasual(Player* current, Player* opponent) {
    if (current == NULL) return;
    cout << "\n[AI 出牌阶段·休闲] " << current->name << " 思考中..." << endl;
    if (isMultiPlayerMode()) {
        opponent = aiPickPrimaryEnemy(current);
        if (opponent == NULL) { cout << "  没有可攻击的角色，结束出牌阶段。" << endl; return; }
    } else if (opponent == NULL || opponent->isDead) {
        return;
    }
    int safetyLimit = 40;
    while (safetyLimit-- > 0) {
        if (current->isDead) break;
        if (isIdentityMode() && mode != NULL && mode->isGameOver(this)) break;
        if (isMultiPlayerMode()) {
            opponent = aiPickPrimaryEnemy(current);
            if (opponent == NULL) break;
        } else if (opponent == NULL || opponent->isDead) break;
        // 1) 回血
        if (current->hp < current->maxHp && current->findCard(CARD_TAO) != -1) { useTao(current); continue; }
        // 2) 无中生有
        if (current->findCard(CARD_WUZHONGSHENGYOU) != -1) { useWuzhongshengyou(current); continue; }
        // 3) 简单换装：只看空槽或更高基础评分（不计算枭姬/白银狮子/连营/连弩保护）
        {
            int bestIdx = -1, bestGain = 0;
            for (size_t i = 0; i < current->handCards.size(); ++i) {
                CardType t = current->handCards[i].type;
                int gain = 0;
                if (isWeaponCard(t)) {
                    int curS = current->hasWeapon() ? weaponScoreVsEnemies(current, (CardType)current->weaponType()) : 0;
                    int s = weaponScoreVsEnemies(current, t);
                    if (s > curS) gain = s - curS;
                } else if (isArmorCard(t)) {
                    int curS = current->hasArmor() ? armorScoreVsEnemies(current, (CardType)current->armorType()) : 0;
                    int s = armorScoreVsEnemies(current, t);
                    if (s > curS) gain = s - curS;
                } else if (isMountCard(t)) {
                    bool empty = isOffMountCard(t) ? !current->hasOffMount() : !current->hasDefMount();
                    int curS = 0;
                    if (!empty) {
                        CardType curMt = isOffMountCard(t) ? (CardType)current->offMountType() : (CardType)current->defMountType();
                        curS = mountScoreVsEnemies(current, curMt);
                    }
                    int s = mountScoreVsEnemies(current, t);
                    if (s > curS) gain = s - curS;
                }
                if (gain > bestGain) { bestGain = gain; bestIdx = (int)i; }
            }
            if (bestIdx >= 0) { equipCard(current, bestIdx); continue; }
        }
        // 4) 顺手牵羊 / 过河拆桥
        if (current->findCard(CARD_SHUNSHOU) != -1) {
            Player* st = aiPickTarget(current, CARD_SHUNSHOU);
            if (st != NULL && aiWorthDisrupting(st, true, current)) { useShunshou(current, st); continue; }
        }
        if (current->findCard(CARD_GUOHECHAIQIAO) != -1) {
            Player* gt = aiPickTarget(current, CARD_GUOHECHAIQIAO);
            if (gt != NULL && aiWorthDisrupting(gt, false, current)) { useGuohe(current, gt); continue; }
        }
        // 5) 有效【杀】
        bool canSha = (current->weaponType() == CARD_ZHUGE_LIANNU || current->shaUsedCount < shaLimitFor(current));
        if (canSha && inShaRange(current, opponent) && !kongchengBlocks(opponent) && aiHasEffectiveSha(current, opponent)) {
            useSha(current, opponent); continue;
        }
        // 6) 低风险决斗（对手【杀】期望不高且自己不会自杀）
        if (current->findCard(CARD_JU_DUEL) != -1 && !kongchengBlocks(opponent)) {
            Player* dt = aiPickTarget(current, CARD_JU_DUEL);
            if (dt != NULL) {
                int pShaC = estimateResponse(current, dt, CARD_SHA);
                bool noSuicide = !(current->hp <= 1 && current->countCard(CARD_SHA) == 0 && !dt->handCards.empty());
                if (noSuicide && pShaC <= 50) { useDuel(current, dt); continue; }
            }
        }
        // 7) 安全 AOE（多人模式仍校验阵营期望收益，避免误伤友方）
        if (current->findCard(CARD_NANMANRUQIN) != -1) {
            bool ok = !isMultiPlayerMode() ? (opponent->armorType() != CARD_TENGJIA)
                                           : (teamAoeValue(current, CARD_NANMANRUQIN) >= 0.5);
            if (ok) { useNanman(current, opponent); continue; }
        }
        if (current->findCard(CARD_WANJIANQIFA) != -1) {
            bool ok = !isMultiPlayerMode() ? (opponent->armorType() != CARD_TENGJIA)
                                           : (teamAoeValue(current, CARD_WANJIANQIFA) >= 0.5);
            if (ok) { useWanjian(current, opponent); continue; }
        }
        break;
    }
    cout << "AI 评估：出牌阶段结束。" << endl;
}
