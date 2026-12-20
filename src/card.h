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
inline constexpr int CARD_TYPE_COUNT = 41;

// ==================== 声明式卡牌元数据表（v1.4.0） ====================
// 牌名、分类、武器射程/评分、防具评分、锦囊距离与响应牌属性统一收口为一张 constexpr 表，
// 取代此前分散在 card.h / game_core.cpp 的 10 余个 switch，新增卡牌只需在此登记一行。
enum CardCategory {
    CAT_BASIC,        // 基本牌（杀/闪/桃/酒）
    CAT_TRICK,        // 即时锦囊
    CAT_DELAY_TRICK,  // 延时锦囊（乐不思蜀/兵粮寸断/闪电）
    CAT_WEAPON,       // 武器
    CAT_ARMOR,        // 防具
    CAT_OFF_MOUNT,    // 进攻马（-1）
    CAT_DEF_MOUNT     // 防御马（+1）
};
struct CardMeta {
    const char* name;       // 牌名（【杀】的属性变体由 cardNameOf 特判）
    CardCategory category;  // 分类（互斥且覆盖全部牌型）
    int weaponRange;        // 武器攻击范围（非武器为 0）
    int weaponRank;         // 武器 AI 强弱评分（非武器为 0）
    int armorRank;          // 防具 AI 强弱评分（非防具为 0）
    int trickRange;         // 使用距离限制（0=无限制；顺手牵羊/兵粮寸断=1）
    bool isResponse;        // 是否响应牌（闪/无懈可击）
};
inline constexpr CardMeta CARD_META[] = {
    // 牌型顺序严格对应 enum CardType（0..40）
    { "杀",           CAT_BASIC,       0, 0, 0, 0, false }, // 0  CARD_SHA
    { "闪",           CAT_BASIC,       0, 0, 0, 0, true  }, // 1  CARD_SHAN
    { "桃",           CAT_BASIC,       0, 0, 0, 0, false }, // 2  CARD_TAO
    { "决斗",         CAT_TRICK,       0, 0, 0, 0, false }, // 3  CARD_JU_DUEL
    { "无中生有",     CAT_TRICK,       0, 0, 0, 0, false }, // 4  CARD_WUZHONGSHENGYOU
    { "过河拆桥",     CAT_TRICK,       0, 0, 0, 0, false }, // 5  CARD_GUOHECHAIQIAO
    { "酒",           CAT_BASIC,       0, 0, 0, 0, false }, // 6  CARD_JIU
    { "乐不思蜀",     CAT_DELAY_TRICK, 0, 0, 0, 0, false }, // 7  CARD_LEBUSISHU
    { "兵粮寸断",     CAT_DELAY_TRICK, 0, 0, 0, 1, false }, // 8  CARD_BINGLIANGCUNDUAN
    { "南蛮入侵",     CAT_TRICK,       0, 0, 0, 0, false }, // 9  CARD_NANMANRUQIN
    { "万箭齐发",     CAT_TRICK,       0, 0, 0, 0, false }, // 10 CARD_WANJIANQIFA
    { "无懈可击",     CAT_TRICK,       0, 0, 0, 0, true  }, // 11 CARD_WUXIE
    { "闪电",         CAT_DELAY_TRICK, 0, 0, 0, 0, false }, // 12 CARD_SHANDIAN
    { "顺手牵羊",     CAT_TRICK,       0, 0, 0, 1, false }, // 13 CARD_SHUNSHOU
    { "诸葛连弩",     CAT_WEAPON,      1, 8, 0, 0, false }, // 14 CARD_ZHUGE_LIANNU
    { "贯石斧",       CAT_WEAPON,      3, 6, 0, 0, false }, // 15 CARD_GUANSHI_FU
    { "青龙偃月刀",   CAT_WEAPON,      3, 5, 0, 0, false }, // 16 CARD_QINGLONG_DAO
    { "丈八蛇矛",     CAT_WEAPON,      3, 4, 0, 0, false }, // 17 CARD_ZHANGBA_MAO
    { "寒冰剑",       CAT_WEAPON,      2, 1, 0, 0, false }, // 18 CARD_HANBING_JIAN
    { "古锭刀",       CAT_WEAPON,      1, 7, 0, 0, false }, // 19 CARD_GUDING_DAO
    { "八卦阵",       CAT_ARMOR,       0, 0, 2, 0, false }, // 20 CARD_BAGUA_ZHEN
    { "仁王盾",       CAT_ARMOR,       0, 0, 3, 0, false }, // 21 CARD_RENWANG_DUN
    { "白银狮子",     CAT_ARMOR,       0, 0, 1, 0, false }, // 22 CARD_BAIYIN_SHI
    { "桃园结义",     CAT_TRICK,       0, 0, 0, 0, false }, // 23 CARD_TAOYUAN
    { "五谷丰登",     CAT_TRICK,       0, 0, 0, 0, false }, // 24 CARD_WUGU
    { "借刀杀人",     CAT_TRICK,       0, 0, 0, 0, false }, // 25 CARD_JIEDAO
    { "火攻",         CAT_TRICK,       0, 0, 0, 0, false }, // 26 CARD_HUOGONG
    { "铁索连环",     CAT_TRICK,       0, 0, 0, 0, false }, // 27 CARD_TIESUO
    { "雌雄双股剑",   CAT_WEAPON,      2, 3, 0, 0, false }, // 28 CARD_CIXIONG
    { "青釭剑",       CAT_WEAPON,      2, 6, 0, 0, false }, // 29 CARD_QINGGANG
    { "方天画戟",     CAT_WEAPON,      4, 2, 0, 0, false }, // 30 CARD_FANGTIAN
    { "麒麟弓",       CAT_WEAPON,      5, 3, 0, 0, false }, // 31 CARD_QILIN
    { "朱雀羽扇",     CAT_WEAPON,      4, 5, 0, 0, false }, // 32 CARD_ZHUQUE
    { "藤甲",         CAT_ARMOR,       0, 0, 4, 0, false }, // 33 CARD_TENGJIA
    { "赤兔",         CAT_OFF_MOUNT,   0, 0, 0, 0, false }, // 34 CARD_CHITU
    { "大宛",         CAT_OFF_MOUNT,   0, 0, 0, 0, false }, // 35 CARD_DAWAN
    { "紫骍",         CAT_OFF_MOUNT,   0, 0, 0, 0, false }, // 36 CARD_ZIXING
    { "绝影",         CAT_DEF_MOUNT,   0, 0, 0, 0, false }, // 37 CARD_JUEYING
    { "的卢",         CAT_DEF_MOUNT,   0, 0, 0, 0, false }, // 38 CARD_DILU
    { "爪黄飞电",     CAT_DEF_MOUNT,   0, 0, 0, 0, false }, // 39 CARD_ZHUAHUANG
    { "骅骝",         CAT_DEF_MOUNT,   0, 0, 0, 0, false }  // 40 CARD_HUALIU
};
inline constexpr int CARD_META_COUNT = (int)(sizeof(CARD_META) / sizeof(CARD_META[0]));
static_assert(CARD_META_COUNT == CARD_TYPE_COUNT, "CARD_META must have exactly one entry per CardType");
static_assert(CARD_META[CARD_SHA].category == CAT_BASIC, "SHA must be basic");
static_assert(CARD_META[CARD_SHAN].isResponse && CARD_META[CARD_SHAN].category == CAT_BASIC, "SHAN must be basic response");
static_assert(CARD_META[CARD_WUXIE].isResponse && CARD_META[CARD_WUXIE].category == CAT_TRICK, "WUXIE must be trick response");
static_assert(CARD_META[CARD_LEBUSISHU].category == CAT_DELAY_TRICK && CARD_META[CARD_BINGLIANGCUNDUAN].trickRange == 1
              && CARD_META[CARD_SHANDIAN].category == CAT_DELAY_TRICK, "delay tricks / trick range");
static_assert(CARD_META[CARD_SHUNSHOU].trickRange == 1 && CARD_META[CARD_HUOGONG].trickRange == 0, "trick range");
static_assert(CARD_META[CARD_ZHUGE_LIANNU].category == CAT_WEAPON && CARD_META[CARD_ZHUGE_LIANNU].weaponRange == 1
              && CARD_META[CARD_ZHUGE_LIANNU].weaponRank == 8, "liannu meta");
static_assert(CARD_META[CARD_FANGTIAN].weaponRange == 4 && CARD_META[CARD_QILIN].weaponRange == 5
              && CARD_META[CARD_HANBING_JIAN].weaponRange == 2 && CARD_META[CARD_ZHUQUE].weaponRange == 4, "weapon ranges");
static_assert(CARD_META[CARD_TENGJIA].armorRank == 4 && CARD_META[CARD_RENWANG_DUN].armorRank == 3
              && CARD_META[CARD_BAGUA_ZHEN].armorRank == 2 && CARD_META[CARD_BAIYIN_SHI].armorRank == 1, "armor ranks");
static_assert(CARD_META[CARD_CHITU].category == CAT_OFF_MOUNT && CARD_META[CARD_HUALIU].category == CAT_DEF_MOUNT, "mount categories");
static_assert(CARD_META[CARD_TYPE_COUNT - 1].category == CAT_DEF_MOUNT, "last card must be HUALIU");

inline const CardMeta& cardMetaOf(CardType t) {
    int idx = (int)t;
    if (idx < 0 || idx >= CARD_TYPE_COUNT) idx = 0;
    return CARD_META[idx];
}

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
// 纯计算：按官方牌表统计各牌型张数与总张数（不读写任何全局状态；由 Game 写入实例字段）
inline void computeCardCounts(bool withMounts, int outNum[CARD_TYPE_COUNT], int &outTotal) {
for (int i = 0; i < CARD_TYPE_COUNT; ++i) outNum[i] = 0;
for (int i = 0; i < DECK_SIZE; ++i) outNum[(int)DECK[i].type]++;
outTotal = DECK_SIZE;
if (withMounts) {
for (int i = 0; i < MOUNT_DECK_SIZE; ++i) outNum[(int)MOUNT_DECK[i].type]++;
outTotal += MOUNT_DECK_SIZE;
}
}
// 当前牌堆中红色牌的总数（AI 估算【武圣】/【倾国】转化用；按牌表花色统计，无全局状态）
inline int deckRedCount(bool withMounts = false) {
int n = 0;
for (int i = 0; i < DECK_SIZE; ++i) if (DECK[i].suit == SUIT_HEART || DECK[i].suit == SUIT_DIAMOND) ++n;
if (withMounts) {
for (int i = 0; i < MOUNT_DECK_SIZE; ++i)
if (MOUNT_DECK[i].suit == SUIT_HEART || MOUNT_DECK[i].suit == SUIT_DIAMOND) ++n;
}
return n;
}

// ==================== 牌名 / 花色 / 点数显示 ====================
inline std::string cardNameOf(CardType t, int attr) {
if (t == CARD_SHA) {
if (attr == ELEM_FIRE) return "火杀";
if (attr == ELEM_THUNDER) return "雷杀";
return "杀";
}
return cardMetaOf(t).name;
}

// 装备分类与强弱（AI 换装用）—— 全部直接查声明式 CARD_META
inline bool isWeaponCard(CardType t) { return cardMetaOf(t).category == CAT_WEAPON; }
inline bool isArmorCard(CardType t) { return cardMetaOf(t).category == CAT_ARMOR; }
// 坐骑：进攻马（-1，距离 -1）/ 防御马（+1，他人计算与你的距离 +1）
inline bool isOffMountCard(CardType t) { return cardMetaOf(t).category == CAT_OFF_MOUNT; }
inline bool isDefMountCard(CardType t) { return cardMetaOf(t).category == CAT_DEF_MOUNT; }
inline bool isMountCard(CardType t) { return isOffMountCard(t) || isDefMountCard(t); }
inline int mountDistMod(CardType t) { return isOffMountCard(t) ? -1 : (isDefMountCard(t) ? 1 : 0); }
inline bool isEquipCard(CardType t) { return isWeaponCard(t) || isArmorCard(t) || isMountCard(t); }
inline int weaponRank(CardType t) { return cardMetaOf(t).weaponRank; }
inline int armorRank(CardType t) { return cardMetaOf(t).armorRank; }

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
inline bool isResponseCardType(CardType t) { return cardMetaOf(t).isResponse; }
inline bool isBasicCardType(CardType t) { return cardMetaOf(t).category == CAT_BASIC; }
inline bool isDelayTrickCard(CardType t) { return cardMetaOf(t).category == CAT_DELAY_TRICK; }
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
// 武器攻击范围（官方数值）：距离 ≤ 攻击范围才能使用【杀】（非武器或非法值按默认 1）
inline int weaponRangeOf(int weaponType) {
if (weaponType < 0 || weaponType >= CARD_TYPE_COUNT) return 1;
int r = CARD_META[weaponType].weaponRange;
return r > 0 ? r : 1;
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
