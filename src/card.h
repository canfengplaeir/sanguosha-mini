#pragma once
#include <string>
#include <vector>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <limits>
#include <optional>
#include <random>
#include <memory>
#include <chrono>
#include <utility>

// ==================== 卡牌定义 ====================
enum CardType {
CARD_SHA, CARD_SHAN, CARD_TAO, CARD_JU_DUEL, CARD_WUZHONGSHENGYOU,
CARD_GUOHECHAIQIAO, CARD_JIU, CARD_LEBUSISHU, CARD_BINGLIANGCUNDUAN,
CARD_NANMANRUQIN, CARD_WANJIANQIFA, CARD_WUXIE, CARD_SHANDIAN,
CARD_SHUNSHOU,
// 装备牌（武器 / 防具，不含坐骑）
CARD_ZHUGE_LIANNU, CARD_GUANSHI_FU, CARD_QINGLONG_DAO, CARD_ZHANGBA_MAO,
CARD_HANBING_JIAN, CARD_GUDING_DAO, CARD_BAGUA_ZHEN, CARD_RENWANG_DUN,
CARD_BAIYIN_SHI,
// ===== 军争篇新增牌（本轮大更新加入，坐骑除外）=====
CARD_TAOYUAN, CARD_WUGU, CARD_JIEDAO, CARD_HUOGONG, CARD_TIESUO,
CARD_CIXIONG, CARD_QINGGANG, CARD_FANGTIAN, CARD_QILIN, CARD_ZHUQUE,
CARD_TENGJIA,
// ===== 坐骑牌（2v2 模式启用）：进攻马 -1 / 防御马 +1 =====
CARD_CHITU, CARD_DAWAN, CARD_ZIXING,                       // 赤兔(红桃5) 大宛(黑桃K) 紫骍(方块K)
CARD_JUEYING, CARD_DILU, CARD_ZHUAHUANG, CARD_HUALIU       // 绝影(黑桃5) 的卢(梅花5) 爪黄飞电(红桃K) 骅骝(方块K)
};
// 花色：0黑桃 1红桃 2梅花 3方块
enum { SUIT_SPADE = 0, SUIT_HEART = 1, SUIT_CLUB = 2, SUIT_DIAMOND = 3 };
// 伤害属性：0普通 1火焰 2雷电
enum { ELEM_NONE = 0, ELEM_FIRE = 1, ELEM_THUNDER = 2 };
// ==================== 牌型总数 ====================
// 牌型顺序严格对应 enum CardType，共 41 种（含军争篇新增牌与 7 种坐骑）
inline const int CARD_TYPE_COUNT = 41;

// ==================== 军争篇官方牌堆（坐骑除外）====================
// 标准版104张 + EX4张 + 军争篇52张 = 官方160张；本局不使用7张坐骑 → 153张。
// 每条记录 = 一张实体牌，花色/点数完全按官方牌面标注。
struct DeckEntry { CardType type; int suit; int point; int attr; };
inline const DeckEntry DECK[] = {
    {CARD_SHA, SUIT_SPADE, 7, ELEM_NONE}, {CARD_SHA, SUIT_SPADE, 8, ELEM_NONE}, {CARD_SHA, SUIT_SPADE, 8, ELEM_NONE},
    {CARD_SHA, SUIT_SPADE, 9, ELEM_NONE}, {CARD_SHA, SUIT_SPADE, 9, ELEM_NONE}, {CARD_SHA, SUIT_SPADE, 10, ELEM_NONE},
    {CARD_SHA, SUIT_SPADE, 10, ELEM_NONE}, {CARD_SHA, SUIT_HEART, 10, ELEM_NONE}, {CARD_SHA, SUIT_HEART, 10, ELEM_NONE},
    {CARD_SHA, SUIT_HEART, 11, ELEM_NONE}, {CARD_SHA, SUIT_CLUB, 2, ELEM_NONE}, {CARD_SHA, SUIT_CLUB, 3, ELEM_NONE},
    {CARD_SHA, SUIT_CLUB, 4, ELEM_NONE}, {CARD_SHA, SUIT_CLUB, 5, ELEM_NONE}, {CARD_SHA, SUIT_CLUB, 6, ELEM_NONE},
    {CARD_SHA, SUIT_CLUB, 7, ELEM_NONE}, {CARD_SHA, SUIT_CLUB, 8, ELEM_NONE}, {CARD_SHA, SUIT_CLUB, 8, ELEM_NONE},
    {CARD_SHA, SUIT_CLUB, 9, ELEM_NONE}, {CARD_SHA, SUIT_CLUB, 9, ELEM_NONE}, {CARD_SHA, SUIT_CLUB, 10, ELEM_NONE},
    {CARD_SHA, SUIT_CLUB, 10, ELEM_NONE}, {CARD_SHA, SUIT_CLUB, 11, ELEM_NONE}, {CARD_SHA, SUIT_CLUB, 11, ELEM_NONE},
    {CARD_SHA, SUIT_DIAMOND, 6, ELEM_NONE}, {CARD_SHA, SUIT_DIAMOND, 7, ELEM_NONE}, {CARD_SHA, SUIT_DIAMOND, 8, ELEM_NONE},
    {CARD_SHA, SUIT_DIAMOND, 9, ELEM_NONE}, {CARD_SHA, SUIT_DIAMOND, 10, ELEM_NONE}, {CARD_SHA, SUIT_DIAMOND, 13, ELEM_NONE},
    {CARD_SHA, SUIT_HEART, 4, ELEM_FIRE}, {CARD_SHA, SUIT_HEART, 7, ELEM_FIRE}, {CARD_SHA, SUIT_HEART, 10, ELEM_FIRE},
    {CARD_SHA, SUIT_DIAMOND, 4, ELEM_FIRE}, {CARD_SHA, SUIT_DIAMOND, 5, ELEM_FIRE}, {CARD_SHA, SUIT_SPADE, 4, ELEM_THUNDER},
    {CARD_SHA, SUIT_SPADE, 5, ELEM_THUNDER}, {CARD_SHA, SUIT_SPADE, 6, ELEM_THUNDER}, {CARD_SHA, SUIT_SPADE, 7, ELEM_THUNDER},
    {CARD_SHA, SUIT_SPADE, 8, ELEM_THUNDER}, {CARD_SHA, SUIT_CLUB, 5, ELEM_THUNDER}, {CARD_SHA, SUIT_CLUB, 6, ELEM_THUNDER},
    {CARD_SHA, SUIT_CLUB, 7, ELEM_THUNDER}, {CARD_SHA, SUIT_CLUB, 8, ELEM_THUNDER}, {CARD_SHAN, SUIT_HEART, 2, ELEM_NONE},
    {CARD_SHAN, SUIT_HEART, 2, ELEM_NONE}, {CARD_SHAN, SUIT_HEART, 8, ELEM_NONE}, {CARD_SHAN, SUIT_HEART, 9, ELEM_NONE},
    {CARD_SHAN, SUIT_HEART, 11, ELEM_NONE}, {CARD_SHAN, SUIT_HEART, 12, ELEM_NONE}, {CARD_SHAN, SUIT_HEART, 13, ELEM_NONE},
    {CARD_SHAN, SUIT_DIAMOND, 2, ELEM_NONE}, {CARD_SHAN, SUIT_DIAMOND, 2, ELEM_NONE}, {CARD_SHAN, SUIT_DIAMOND, 3, ELEM_NONE},
    {CARD_SHAN, SUIT_DIAMOND, 4, ELEM_NONE}, {CARD_SHAN, SUIT_DIAMOND, 5, ELEM_NONE}, {CARD_SHAN, SUIT_DIAMOND, 6, ELEM_NONE},
    {CARD_SHAN, SUIT_DIAMOND, 6, ELEM_NONE}, {CARD_SHAN, SUIT_DIAMOND, 7, ELEM_NONE}, {CARD_SHAN, SUIT_DIAMOND, 7, ELEM_NONE},
    {CARD_SHAN, SUIT_DIAMOND, 8, ELEM_NONE}, {CARD_SHAN, SUIT_DIAMOND, 8, ELEM_NONE}, {CARD_SHAN, SUIT_DIAMOND, 9, ELEM_NONE},
    {CARD_SHAN, SUIT_DIAMOND, 10, ELEM_NONE}, {CARD_SHAN, SUIT_DIAMOND, 10, ELEM_NONE}, {CARD_SHAN, SUIT_DIAMOND, 11, ELEM_NONE},
    {CARD_SHAN, SUIT_DIAMOND, 11, ELEM_NONE}, {CARD_SHAN, SUIT_DIAMOND, 11, ELEM_NONE}, {CARD_TAO, SUIT_HEART, 3, ELEM_NONE},
    {CARD_TAO, SUIT_HEART, 4, ELEM_NONE}, {CARD_TAO, SUIT_HEART, 5, ELEM_NONE}, {CARD_TAO, SUIT_HEART, 6, ELEM_NONE},
    {CARD_TAO, SUIT_HEART, 6, ELEM_NONE}, {CARD_TAO, SUIT_HEART, 7, ELEM_NONE}, {CARD_TAO, SUIT_HEART, 8, ELEM_NONE},
    {CARD_TAO, SUIT_HEART, 9, ELEM_NONE}, {CARD_TAO, SUIT_HEART, 12, ELEM_NONE}, {CARD_TAO, SUIT_DIAMOND, 2, ELEM_NONE},
    {CARD_TAO, SUIT_DIAMOND, 3, ELEM_NONE}, {CARD_TAO, SUIT_DIAMOND, 12, ELEM_NONE}, {CARD_JIU, SUIT_SPADE, 3, ELEM_NONE},
    {CARD_JIU, SUIT_SPADE, 9, ELEM_NONE}, {CARD_JIU, SUIT_CLUB, 3, ELEM_NONE}, {CARD_JIU, SUIT_CLUB, 9, ELEM_NONE},
    {CARD_JIU, SUIT_DIAMOND, 9, ELEM_NONE}, {CARD_JU_DUEL, SUIT_SPADE, 1, ELEM_NONE}, {CARD_JU_DUEL, SUIT_CLUB, 1, ELEM_NONE},
    {CARD_JU_DUEL, SUIT_DIAMOND, 1, ELEM_NONE}, {CARD_WUZHONGSHENGYOU, SUIT_HEART, 7, ELEM_NONE}, {CARD_WUZHONGSHENGYOU, SUIT_HEART, 8, ELEM_NONE},
    {CARD_WUZHONGSHENGYOU, SUIT_HEART, 9, ELEM_NONE}, {CARD_WUZHONGSHENGYOU, SUIT_HEART, 11, ELEM_NONE}, {CARD_GUOHECHAIQIAO, SUIT_SPADE, 3, ELEM_NONE},
    {CARD_GUOHECHAIQIAO, SUIT_SPADE, 4, ELEM_NONE}, {CARD_GUOHECHAIQIAO, SUIT_SPADE, 12, ELEM_NONE}, {CARD_GUOHECHAIQIAO, SUIT_HEART, 12, ELEM_NONE},
    {CARD_GUOHECHAIQIAO, SUIT_CLUB, 3, ELEM_NONE}, {CARD_GUOHECHAIQIAO, SUIT_CLUB, 4, ELEM_NONE}, {CARD_SHUNSHOU, SUIT_SPADE, 3, ELEM_NONE},
    {CARD_SHUNSHOU, SUIT_SPADE, 4, ELEM_NONE}, {CARD_SHUNSHOU, SUIT_SPADE, 11, ELEM_NONE}, {CARD_SHUNSHOU, SUIT_DIAMOND, 3, ELEM_NONE},
    {CARD_SHUNSHOU, SUIT_DIAMOND, 4, ELEM_NONE}, {CARD_JIEDAO, SUIT_CLUB, 12, ELEM_NONE}, {CARD_JIEDAO, SUIT_CLUB, 13, ELEM_NONE},
    {CARD_NANMANRUQIN, SUIT_SPADE, 7, ELEM_NONE}, {CARD_NANMANRUQIN, SUIT_SPADE, 13, ELEM_NONE}, {CARD_NANMANRUQIN, SUIT_CLUB, 7, ELEM_NONE},
    {CARD_WANJIANQIFA, SUIT_HEART, 1, ELEM_NONE}, {CARD_TAOYUAN, SUIT_HEART, 1, ELEM_NONE}, {CARD_WUGU, SUIT_HEART, 3, ELEM_NONE},
    {CARD_WUGU, SUIT_HEART, 4, ELEM_NONE}, {CARD_WUXIE, SUIT_SPADE, 11, ELEM_NONE}, {CARD_WUXIE, SUIT_SPADE, 13, ELEM_NONE},
    {CARD_WUXIE, SUIT_CLUB, 12, ELEM_NONE}, {CARD_WUXIE, SUIT_CLUB, 13, ELEM_NONE}, {CARD_WUXIE, SUIT_DIAMOND, 12, ELEM_NONE},
    {CARD_WUXIE, SUIT_HEART, 1, ELEM_NONE}, {CARD_WUXIE, SUIT_HEART, 13, ELEM_NONE}, {CARD_HUOGONG, SUIT_HEART, 2, ELEM_NONE},
    {CARD_HUOGONG, SUIT_HEART, 3, ELEM_NONE}, {CARD_HUOGONG, SUIT_DIAMOND, 12, ELEM_NONE}, {CARD_TIESUO, SUIT_SPADE, 11, ELEM_NONE},
    {CARD_TIESUO, SUIT_SPADE, 12, ELEM_NONE}, {CARD_TIESUO, SUIT_CLUB, 10, ELEM_NONE}, {CARD_TIESUO, SUIT_CLUB, 11, ELEM_NONE},
    {CARD_TIESUO, SUIT_CLUB, 12, ELEM_NONE}, {CARD_TIESUO, SUIT_CLUB, 13, ELEM_NONE}, {CARD_LEBUSISHU, SUIT_SPADE, 6, ELEM_NONE},
    {CARD_LEBUSISHU, SUIT_HEART, 6, ELEM_NONE}, {CARD_LEBUSISHU, SUIT_CLUB, 6, ELEM_NONE}, {CARD_BINGLIANGCUNDUAN, SUIT_SPADE, 10, ELEM_NONE},
    {CARD_BINGLIANGCUNDUAN, SUIT_CLUB, 4, ELEM_NONE}, {CARD_SHANDIAN, SUIT_SPADE, 1, ELEM_NONE}, {CARD_SHANDIAN, SUIT_HEART, 12, ELEM_NONE},
    {CARD_ZHUGE_LIANNU, SUIT_CLUB, 1, ELEM_NONE}, {CARD_ZHUGE_LIANNU, SUIT_DIAMOND, 1, ELEM_NONE}, {CARD_CIXIONG, SUIT_SPADE, 2, ELEM_NONE},
    {CARD_QINGGANG, SUIT_SPADE, 6, ELEM_NONE}, {CARD_GUDING_DAO, SUIT_SPADE, 1, ELEM_NONE}, {CARD_HANBING_JIAN, SUIT_SPADE, 2, ELEM_NONE},
    {CARD_QINGLONG_DAO, SUIT_SPADE, 5, ELEM_NONE}, {CARD_ZHANGBA_MAO, SUIT_SPADE, 12, ELEM_NONE}, {CARD_GUANSHI_FU, SUIT_DIAMOND, 5, ELEM_NONE},
    {CARD_FANGTIAN, SUIT_DIAMOND, 12, ELEM_NONE}, {CARD_ZHUQUE, SUIT_DIAMOND, 1, ELEM_NONE}, {CARD_QILIN, SUIT_HEART, 5, ELEM_NONE},
    {CARD_BAGUA_ZHEN, SUIT_SPADE, 2, ELEM_NONE}, {CARD_BAGUA_ZHEN, SUIT_CLUB, 2, ELEM_NONE}, {CARD_TENGJIA, SUIT_SPADE, 2, ELEM_NONE},
    {CARD_TENGJIA, SUIT_CLUB, 2, ELEM_NONE}, {CARD_RENWANG_DUN, SUIT_CLUB, 2, ELEM_NONE}, {CARD_BAIYIN_SHI, SUIT_CLUB, 1, ELEM_NONE}
};
inline const int DECK_SIZE = (int)(sizeof(DECK) / sizeof(DECK[0]));
// ==================== 官方 7 张坐骑（仅 2v2 模式加入牌堆）====================
// 花色点数按官方牌面：-1 马 赤兔红桃5 / 大宛黑桃K / 紫骍方块K；+1 马 绝影黑桃5 / 的卢梅花5 / 爪黄飞电红桃K / 骅骝方块K
inline const DeckEntry MOUNT_DECK[] = {
    {CARD_CHITU, SUIT_HEART, 5, ELEM_NONE},
    {CARD_DAWAN, SUIT_SPADE, 13, ELEM_NONE},
    {CARD_ZIXING, SUIT_DIAMOND, 13, ELEM_NONE},
    {CARD_JUEYING, SUIT_SPADE, 5, ELEM_NONE},
    {CARD_DILU, SUIT_CLUB, 5, ELEM_NONE},
    {CARD_ZHUAHUANG, SUIT_HEART, 13, ELEM_NONE},
    {CARD_HUALIU, SUIT_DIAMOND, 13, ELEM_NONE}
};
inline const int MOUNT_DECK_SIZE = (int)(sizeof(MOUNT_DECK) / sizeof(MOUNT_DECK[0]));
// 当前牌堆是否含坐骑（由 initCardCounts 设定，AI 计牌与牌堆构建共用）
inline bool g_deckWithMounts = false;
// 各牌型张数（由官方牌表统计得出，运行时初始化）
inline int CARD_NUM[CARD_TYPE_COUNT];
inline int CARD_NUM_TOTAL = 0;
inline void initCardCounts(bool withMounts = false) {
g_deckWithMounts = withMounts;
for (int i = 0; i < CARD_TYPE_COUNT; ++i) CARD_NUM[i] = 0;
for (int i = 0; i < DECK_SIZE; ++i) CARD_NUM[(int)DECK[i].type]++;
CARD_NUM_TOTAL = DECK_SIZE;
if (withMounts) {
for (int i = 0; i < MOUNT_DECK_SIZE; ++i) CARD_NUM[(int)MOUNT_DECK[i].type]++;
CARD_NUM_TOTAL += MOUNT_DECK_SIZE;
}
}
// 当前牌堆中红色牌的总数（AI 估算【武圣】转化用）
inline int deckRedCount() {
int n = 0;
for (int i = 0; i < DECK_SIZE; ++i) if (DECK[i].suit == SUIT_HEART || DECK[i].suit == SUIT_DIAMOND) ++n;
if (g_deckWithMounts) {
for (int i = 0; i < MOUNT_DECK_SIZE; ++i)
if (MOUNT_DECK[i].suit == SUIT_HEART || MOUNT_DECK[i].suit == SUIT_DIAMOND) ++n;
}
return n;
}

// ==================== 牌名 / 花色 / 点数显示 ====================
inline std::string cardNameOf(CardType t, int attr) {
switch (t) {
case CARD_SHA:
if (attr == ELEM_FIRE) return "火杀";
if (attr == ELEM_THUNDER) return "雷杀";
return "杀";
case CARD_SHAN: return "闪";
case CARD_TAO: return "桃";
case CARD_JU_DUEL: return "决斗";
case CARD_WUZHONGSHENGYOU: return "无中生有";
case CARD_GUOHECHAIQIAO: return "过河拆桥";
case CARD_JIU: return "酒";
case CARD_LEBUSISHU: return "乐不思蜀";
case CARD_BINGLIANGCUNDUAN: return "兵粮寸断";
case CARD_NANMANRUQIN: return "南蛮入侵";
case CARD_WANJIANQIFA: return "万箭齐发";
case CARD_WUXIE: return "无懈可击";
case CARD_SHANDIAN: return "闪电";
case CARD_SHUNSHOU: return "顺手牵羊";
case CARD_ZHUGE_LIANNU: return "诸葛连弩";
case CARD_GUANSHI_FU: return "贯石斧";
case CARD_QINGLONG_DAO: return "青龙偃月刀";
case CARD_ZHANGBA_MAO: return "丈八蛇矛";
case CARD_HANBING_JIAN: return "寒冰剑";
case CARD_GUDING_DAO: return "古锭刀";
case CARD_BAGUA_ZHEN: return "八卦阵";
case CARD_RENWANG_DUN: return "仁王盾";
case CARD_BAIYIN_SHI: return "白银狮子";
case CARD_TAOYUAN: return "桃园结义";
case CARD_WUGU: return "五谷丰登";
case CARD_JIEDAO: return "借刀杀人";
case CARD_HUOGONG: return "火攻";
case CARD_TIESUO: return "铁索连环";
case CARD_CIXIONG: return "雌雄双股剑";
case CARD_QINGGANG: return "青釭剑";
case CARD_FANGTIAN: return "方天画戟";
case CARD_QILIN: return "麒麟弓";
case CARD_ZHUQUE: return "朱雀羽扇";
case CARD_TENGJIA: return "藤甲";
case CARD_CHITU: return "赤兔";
case CARD_DAWAN: return "大宛";
case CARD_ZIXING: return "紫骍";
case CARD_JUEYING: return "绝影";
case CARD_DILU: return "的卢";
case CARD_ZHUAHUANG: return "爪黄飞电";
case CARD_HUALIU: return "骅骝";
}
return "未知牌";
}

// 装备分类与强弱（AI 换装用）
inline bool isWeaponCard(CardType t) {
return t == CARD_ZHUGE_LIANNU || t == CARD_GUANSHI_FU || t == CARD_QINGLONG_DAO ||
t == CARD_ZHANGBA_MAO || t == CARD_HANBING_JIAN || t == CARD_GUDING_DAO ||
t == CARD_CIXIONG || t == CARD_QINGGANG || t == CARD_FANGTIAN ||
t == CARD_QILIN || t == CARD_ZHUQUE;
}
inline bool isArmorCard(CardType t) {
return t == CARD_BAGUA_ZHEN || t == CARD_RENWANG_DUN || t == CARD_BAIYIN_SHI ||
t == CARD_TENGJIA;
}
// 坐骑：进攻马（-1，距离 -1）/ 防御马（+1，他人计算与你的距离 +1）
inline bool isOffMountCard(CardType t) {
return t == CARD_CHITU || t == CARD_DAWAN || t == CARD_ZIXING;
}
inline bool isDefMountCard(CardType t) {
return t == CARD_JUEYING || t == CARD_DILU || t == CARD_ZHUAHUANG || t == CARD_HUALIU;
}
inline bool isMountCard(CardType t) { return isOffMountCard(t) || isDefMountCard(t); }
inline int mountDistMod(CardType t) { return isOffMountCard(t) ? -1 : (isDefMountCard(t) ? 1 : 0); }
inline bool isEquipCard(CardType t) { return isWeaponCard(t) || isArmorCard(t) || isMountCard(t); }
inline int weaponRank(CardType t) {
switch (t) {
case CARD_ZHUGE_LIANNU: return 8;
case CARD_GUDING_DAO: return 7;
case CARD_GUANSHI_FU: return 6;
case CARD_QINGGANG: return 6;
case CARD_QINGLONG_DAO: return 5;
case CARD_ZHUQUE: return 5;
case CARD_ZHANGBA_MAO: return 4;
case CARD_CIXIONG: return 3;
case CARD_QILIN: return 3;
case CARD_FANGTIAN: return 2;
case CARD_HANBING_JIAN: return 1;
default: return 0;
}
}
inline int armorRank(CardType t) {
switch (t) {
case CARD_TENGJIA: return 4;
case CARD_RENWANG_DUN: return 3;
case CARD_BAGUA_ZHEN: return 2;
case CARD_BAIYIN_SHI: return 1;
default: return 0;
}
}

struct Card {
CardType type;
std::string name;
int suit;    // 花色：0黑桃 1红桃 2梅花 3方块；-1 表示未标注
int point;   // 点数：1=A,2..10,11=J,12=Q,13=K；0 表示未标注
int attr;    // 【杀】的属性：0普通 1火 2雷
bool red;    // 是否红色花色（红桃 / 方块）
int physType; // 虚拟牌的实体牌型（如大乔【国色】：方块牌当【乐不思蜀】时为原牌型）；-1 表示与 type 相同
int uid;     // 物理实体牌的唯一编号（洗牌/复制/转化均保留）；0 表示牌组外的临时牌
Card() : type(CARD_SHA), name(""), suit(-1), point(0), attr(ELEM_NONE), red(false), physType(-1), uid(0) {}
Card(CardType t) : type(t), name(cardNameOf(t, ELEM_NONE)), suit(-1), point(0),
attr(ELEM_NONE), red(false), physType(-1), uid(0) {}
Card(CardType t, int su, int po, int at)
: type(t), name(cardNameOf(t, at)), suit(su), point(po), attr(at),
red(su == SUIT_HEART || su == SUIT_DIAMOND), physType(-1), uid(0) {}
};
// 取一张牌的实体牌型（虚拟牌还原为原牌型；普通牌即 type）
inline CardType physicalTypeOf(const Card& c) {
return c.physType >= 0 ? (CardType)c.physType : c.type;
}
// 把虚拟牌还原为实体牌（离开判定区等公开区域、进入弃牌堆/手牌时使用）
inline Card physicalCard(Card c) {
if (c.physType >= 0) {
c.type = (CardType)c.physType;
c.physType = -1;
c.name = cardNameOf(c.type, c.attr); // 还原实体牌名（显示/快照均一致）
}
return c;
}
// 是否为同一张物理实体牌：牌堆中存在牌面完全相同的牌（如两张黑桃 8【杀】），
// 因此优先用 uid 精确比较；仅当双方都是牌组外临时牌（uid=0）时回退按牌面比较。
inline bool samePhysicalCard(const Card& a, const Card& b) {
if (a.uid > 0 && b.uid > 0) return a.uid == b.uid;
return a.type == b.type && a.suit == b.suit && a.point == b.point;
}
// 牌型分类辅助（避免在多处重复拼写条件导致口径不一致）
inline bool isResponseCardType(CardType t) { return t == CARD_SHAN || t == CARD_WUXIE; }
inline bool isBasicCardType(CardType t) { return t == CARD_SHA || t == CARD_TAO || t == CARD_JIU; }
inline bool isDelayTrickCard(CardType t) {
return t == CARD_LEBUSISHU || t == CARD_BINGLIANGCUNDUAN || t == CARD_SHANDIAN;
}
// ==================== 花色 / 点数显示辅助 ====================
inline std::string suitText(int su) {
static const char* txt[4] = {"黑桃", "红桃", "梅花", "方块"};
if (su < 0 || su > 3) return "未知花色";
return txt[su];
}
inline std::string pointText(int po) {
if (po == 1) return "A";
if (po == 11) return "J";
if (po == 12) return "Q";
if (po == 13) return "K";
if (po >= 2 && po <= 10) {
std::ostringstream os;
os << po;
return os.str();
}
return "?";
}
// 【牌名】花色点数，例如 【火杀】红桃4
inline std::string cardLabel(const Card& c) {
std::string r = "【" + c.name + "】";
if (c.suit >= 0) {
r += suitText(c.suit); // 花色直接用文字输出（黑桃/红桃/梅花/方块），保证各字体与终端都能正常显示
r += pointText(c.point);
}
return r;
}
// ==================== UI 辅助 ====================
// 武器攻击范围（官方数值）：距离 ≤ 攻击范围才能使用【杀】
inline int weaponRangeOf(int weaponType) {
switch (weaponType) {
case CARD_ZHUGE_LIANNU: return 1;
case CARD_GUDING_DAO: return 1;
case CARD_CIXIONG: return 2;
case CARD_HANBING_JIAN: return 2;
case CARD_QINGGANG: return 2;
case CARD_GUANSHI_FU: return 3;
case CARD_QINGLONG_DAO: return 3;
case CARD_ZHANGBA_MAO: return 3;
case CARD_FANGTIAN: return 4;
case CARD_ZHUQUE: return 4;
case CARD_QILIN: return 5;
default: return 1;
}
}
// 体力条：● 实心=当前体力，○ 空心=已损失体力
inline std::string hpBar(int hp, int maxHp) {
if (maxHp <= 0) return "";
std::string s = "[";
for (int i = 0; i < maxHp; ++i) s += (i < hp ? "●" : "○");
s += "]";
return s;
}

// 新增武将只需继承 General、实现需要的钩子，并在 GeneralRegistry::all() 里登记即可。
// 所有钩子默认不接管、不做任何事，保证现有规则与 AI 逻辑完全不变。
//   接管型（返回 true = 该阶段由技能接管，调用方跳过默认结算）：
//     onDrawPhase / onPlayPhase / onDiscardPhase / onDying
//   通知型（只用于技能响应与日志，不影响流程）：
//     onTurnStart / onDamaged / onCardUsed
