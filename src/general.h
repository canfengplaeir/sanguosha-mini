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

#include "rng.h"
#include "card.h"
class Player;
class Game;

class General {
public:
virtual ~General() {}
virtual std::string name() const { return "无名武将"; }
virtual int maxHp() const { return 5; }
virtual std::vector<std::string> skillNames() const { return std::vector<std::string>(); }
virtual std::string desc() const { return "无技能"; }
// —— 技能：牌型转化与【杀】相关 ——
virtual int shaLimit() const { return 1; }                                // 每回合【杀】次数上限（咆哮=99）
virtual bool canActAsSha(const Card& c) const { (void)c; return false; }   // 可当【杀】使用/打出
virtual bool canConvertFromEquip() const { return false; }                 // 是否可用装备区的牌“当杀”（官方：关羽【武圣】）
virtual bool canActAsShan(const Card& c) const { (void)c; return false; }  // 可当【闪】打出
virtual std::string convertTag() const { return ""; }                          // 转化技能名（用于提示）
virtual std::string shanTag() const { return convertTag(); }                   // 把牌当【闪】时的技能名（甄姬【倾国】）
// —— 技能标识（供规则与 AI 判断，不依赖名字字符串）——
virtual bool hasTiandu() const { return false; }                          // 郭嘉【天妒】
virtual bool isQingguo() const { return false; }                          // 甄姬【倾国】
virtual bool isZhiheng() const { return false; }                          // 孙权【制衡】
virtual bool isKurou() const { return false; }                            // 黄盖【苦肉】
virtual bool isQixi() const { return false; }                             // 甘宁【奇袭】
virtual bool hasYiji() const { return false; }                            // 郭嘉【遗计】
virtual bool isJianxiong() const { return false; }                        // 曹操【奸雄】
virtual bool isTuxi() const { return false; }                            // 张辽【突袭】
virtual bool hasGuanxing() const { return false; }                       // 诸葛亮【观星】
virtual bool hasKongcheng() const { return false; }                      // 诸葛亮【空城】
virtual bool isWushuang() const { return false; }                        // 吕布【无双】
virtual bool isGanglie() const { return false; }                         // 夏侯惇【刚烈】
virtual bool hasQianxun() const { return false; }                        // 陆逊【谦逊】
virtual bool hasLianying() const { return false; }                       // 陆逊【连营】
virtual bool isFankui() const { return false; }                          // 司马懿【反馈】
virtual bool isGuicai() const { return false; }                          // 司马懿【鬼才】
virtual bool isLuoyi() const { return false; }                           // 许褚【裸衣】
virtual bool hasGuose() const { return false; }                          // 大乔【国色】
virtual bool hasLiuli() const { return false; }                          // 大乔【流离】
virtual bool isYongsi() const { return false; }                          // 袁术【庸肆】
virtual bool hasWeidi() const { return false; }                          // 袁术【伪帝】
// ===== 标准版补齐（第五批）：刘备 / 黄月英 / 孙尚香 / 吕蒙 / 华佗 / 貂蝉 =====
virtual bool isRende() const { return false; }                            // 刘备【仁德】
virtual bool hasJijiang() const { return false; }                         // 刘备主公技【激将】
virtual bool hasHujia() const { return false; }                           // 曹操主公技【护驾】
virtual bool hasJiuyuan() const { return false; }                         // 孙权主公技【救援】
virtual bool hasJizhi() const { return false; }                           // 黄月英【集智】
virtual bool hasQicai() const { return false; }                           // 黄月英【奇才】
virtual bool isJieyin() const { return false; }                           // 孙尚香【结姻】
virtual bool hasXiaoji() const { return false; }                          // 孙尚香【枭姬】
virtual bool isKeji() const { return false; }                             // 吕蒙【克己】
virtual bool isJijiu() const { return false; }                            // 华佗【急救】
virtual bool isQingnang() const { return false; }                         // 华佗【青囊】
virtual bool isLijian() const { return false; }                           // 貂蝉【离间】
virtual bool isBiyue() const { return false; }                            // 貂蝉【闭月】
virtual bool hasYingzi() const { return false; }                           // 周瑜【英姿】
virtual bool isFanjian() const { return false; }                          // 周瑜【反间】
virtual bool isFemale() const { return false; }                           // 性别（默认男性；女性武将覆写为 true）【结姻/离间判定用】
// 势力（袁术【庸肆】统计场上存活势力数用）：0=群 1=魏 2=蜀 3=吴
virtual int faction() const { return 0; }
// —— 武将池 / AI 评估 ——
virtual bool inStandardPool() const { return false; }                     // 是否属于「标将池」（开局随机 5 选 1 的候选来源）
virtual int aiThreatMod() const { return 0; }                             // 2v2 AI 威胁评估修正（正=优先集火，负=暂缓处理）
// —— 出牌阶段主动技能（先手发动；玩家按快捷键，AI 在出牌阶段自动判断）——
virtual std::string activeSkillKey() const { return ""; }                      // 快捷键（单个小写字母）
virtual std::string activeSkillName() const { return ""; }
virtual bool useActiveSkill(Player* self, Player* opponent, Game* g);
// 计算距离时的修正（马术 = -1；未来可扩展其他距离类技能）
virtual int distMod() const { return 0; }
// 使用【杀】指定目标后触发；返回 true 表示此【杀】不能被【闪】响应（铁骑 / 烈弓）
virtual bool onShaTargeted(Player* self, Player* target, Game* g);
// —— 接管型钩子 ——
virtual bool onDrawPhase(Player* self, Player* opponent) { (void)self; (void)opponent; return false; }
virtual bool onPlayPhase(Player* self, Player* opponent) { (void)self; (void)opponent; return false; }
virtual bool onDiscardPhase(Player* self, Player* opponent) { (void)self; (void)opponent; return false; }
virtual bool onDying(Player* dying, Player* rescuer) { (void)dying; (void)rescuer; return false; }
// —— 通知型钩子 ——
virtual void onTurnStart(Player* self, Player* opponent) { (void)self; (void)opponent; }
virtual void onEndPhase(Player* self, Player* opponent) { (void)self; (void)opponent; } // 结束阶段开始时（貂蝉【闭月】）
virtual void onDamaged(Player* victim, int damage, int elem) { (void)victim; (void)damage; (void)elem; }
// 失去最后一张手牌后（陆逊【连营】）
virtual void onLoseLastHandCard(Player* self) { (void)self; }
virtual void onCardUsed(Player* user, const Card& card, Player* target) { (void)user; (void)card; (void)target; }
};
// 默认武将：无技能、4 体力
class GeneralNone : public General {
public:
virtual std::string name() const { return "无名武将"; }
virtual int maxHp() const { return 5; }
virtual std::string desc() const { return "无技能（武将接口预留），体力上限 5"; }
};
// 标准版具名武将基类：默认属于「标将池」（无名武将占位不算；将来扩展包武将继承 General 并覆盖 inStandardPool）
class StandardGeneral : public General {
public:
virtual bool inStandardPool() const { return true; }
};
// ===== 五虎上将（标准版原版技能） =====
class GeneralGuanYu : public StandardGeneral {
public:
virtual std::string name() const { return "关羽"; }
virtual int faction() const { return 2; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("武圣"); return v; }
virtual std::string desc() const { return "武圣：你可以将一张红色牌当【杀】使用或打出"; }
virtual bool canActAsSha(const Card& c) const { return c.red; }
virtual bool canConvertFromEquip() const { return true; } // 官方 FAQ：装备区里的红色牌同样可以当【杀】
virtual std::string convertTag() const { return "武圣"; }
};
class GeneralZhangFei : public StandardGeneral {
public:
virtual std::string name() const { return "张飞"; }
virtual int faction() const { return 2; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("咆哮"); return v; }
virtual std::string desc() const { return "咆哮（锁定技）：你使用【杀】无次数限制"; }
virtual int shaLimit() const { return 99; }
};
class GeneralZhaoYun : public StandardGeneral {
public:
virtual std::string name() const { return "赵云"; }
virtual int faction() const { return 2; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("龙胆"); return v; }
virtual std::string desc() const { return "龙胆：你可以将【闪】当【杀】、【杀】当【闪】使用或打出"; }
virtual bool canActAsSha(const Card& c) const { return c.type == CARD_SHAN; }
virtual bool canActAsShan(const Card& c) const { return c.type == CARD_SHA; }
virtual std::string convertTag() const { return "龙胆"; }
};
class GeneralMaChao : public StandardGeneral {
public:
virtual std::string name() const { return "马超"; }
virtual int faction() const { return 2; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("马术"); v.push_back("铁骑"); return v; }
virtual std::string desc() const { return "马术（锁定技）：计算距离-1（距离系统已接入，多人模式生效；1v1 双方相邻故距离恒为 1）；铁骑：使用【杀】指定目标后你可以进行判定，结果为红色则此【杀】不能被【闪】响应"; }
virtual int distMod() const { return -1; } // 马术：计算距离 -1
virtual bool onShaTargeted(Player* self, Player* target, Game* g);
};
class GeneralHuangZhong : public StandardGeneral {
public:
virtual std::string name() const { return "黄忠"; }
virtual int faction() const { return 2; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("烈弓"); return v; }
virtual std::string desc() const { return "烈弓：使用【杀】指定目标后，若目标手牌数不小于你的体力值，或不大于你的攻击范围，你可以令此【杀】不能被【闪】响应"; }
virtual bool onShaTargeted(Player* self, Player* target, Game* g);
};
// ===== 标准版扩展武将：孙权 / 甘宁 / 黄盖 / 甄姬 / 郭嘉 / 曹操 =====
// 孙权：制衡——出牌阶段限一次，弃置任意张手牌，然后摸等量的牌（快捷键 c）
class GeneralSunQuan : public StandardGeneral {
public:
virtual std::string name() const { return "孙权"; }
virtual int faction() const { return 3; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("制衡"); return v; }
virtual std::string desc() const { return "制衡：出牌阶段限一次，你可以弃置任意张手牌，然后摸等量的牌（快捷键 c）"; }
virtual bool isZhiheng() const { return true; }
virtual bool hasJiuyuan() const { return true; } // 主公技【救援】
virtual int aiThreatMod() const { return 6; } // 制衡过牌，持续威胁高
virtual std::string activeSkillKey() const { return "c"; }
virtual std::string activeSkillName() const { return "制衡"; }
virtual bool useActiveSkill(Player* self, Player* opponent, Game* g);
};
// 甘宁：奇袭——可以将一张黑色手牌当【过河拆桥】使用（快捷键 q）
class GeneralGanNing : public StandardGeneral {
public:
virtual std::string name() const { return "甘宁"; }
virtual int faction() const { return 3; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("奇袭"); return v; }
virtual std::string desc() const { return "奇袭：你可以将一张黑色手牌当【过河拆桥】使用（快捷键 q）"; }
virtual bool isQixi() const { return true; }
virtual int aiThreatMod() const { return 4; } // 奇袭持续拆牌
virtual std::string activeSkillKey() const { return "q"; }
virtual std::string activeSkillName() const { return "奇袭"; }
virtual bool useActiveSkill(Player* self, Player* opponent, Game* g);
};
// 黄盖：苦肉——出牌阶段，失去 1 点体力，然后摸两张牌（可多次，快捷键 k）
class GeneralHuangGai : public StandardGeneral {
public:
virtual std::string name() const { return "黄盖"; }
virtual int faction() const { return 3; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("苦肉"); return v; }
virtual std::string desc() const { return "苦肉：出牌阶段，你可以失去 1 点体力，然后摸两张牌（可多次，快捷键 k）"; }
virtual bool isKurou() const { return true; }
virtual int aiThreatMod() const { return 6; } // 苦肉爆发，优先压制
virtual std::string activeSkillKey() const { return "k"; }
virtual std::string activeSkillName() const { return "苦肉"; }
virtual bool useActiveSkill(Player* self, Player* opponent, Game* g);
};
// 甄姬：倾国（黑色手牌当【闪】）+ 洛神（准备阶段判定，黑色则获得并可重复）
class GeneralZhenJi : public StandardGeneral {
public:
virtual std::string name() const { return "甄姬"; }
virtual int faction() const { return 1; }
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("倾国"); v.push_back("洛神"); return v; }
virtual std::string desc() const { return "倾国：你可以将一张黑色手牌当【闪】打出；洛神：准备阶段，你可以进行判定，若结果为黑色则获得此牌，然后可以重复此流程"; }
virtual bool canActAsShan(const Card& c) const { return !c.red; }
virtual std::string shanTag() const { return "倾国"; }
virtual bool isQingguo() const { return true; }
virtual bool isFemale() const { return true; }
virtual int aiThreatMod() const { return -4; } // 倾国难杀，集火优先级略降
virtual void onTurnStart(Player* self, Player* opponent);
};
// 郭嘉：天妒（判定牌生效后可获得）+ 遗计（每受 1 点伤害后摸两张牌，可将其中任意张交给他人）
class GeneralGuoJia : public StandardGeneral {
public:
virtual std::string name() const { return "郭嘉"; }
virtual int faction() const { return 1; }
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("天妒"); v.push_back("遗计"); return v; }
virtual std::string desc() const { return "天妒：你的判定牌生效后，你可以获得之；遗计：你每受到 1 点伤害后，可以摸两张牌，然后将其中任意张交给其他角色"; }
virtual bool hasTiandu() const { return true; }
virtual bool hasYiji() const { return true; }
virtual int aiThreatMod() const { return -5; } // 受伤反而摸牌，不宜优先打
virtual void onDamaged(Player* victim, int damage, int elem);
};
// 曹操：奸雄——受到伤害后，可以获得造成伤害的牌
class GeneralCaoCao : public StandardGeneral {
public:
virtual std::string name() const { return "曹操"; }
virtual int faction() const { return 1; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("奸雄"); return v; }
virtual std::string desc() const { return "奸雄：你受到伤害后，你可以获得造成伤害的牌"; }
virtual bool isJianxiong() const { return true; }
virtual bool hasHujia() const { return true; } // 主公技【护驾】
virtual int aiThreatMod() const { return -4; } // 受伤能拿回伤害牌，不宜优先打
virtual void onDamaged(Player* victim, int damage, int elem);
};
// ===== 标准版扩展武将（第二批）：张辽 / 诸葛亮 / 吕布 =====
// 张辽：突袭——摸牌阶段，你可以改为获得至多两名其他角色的各一张手牌（标准版：不摸牌，改偷牌）
class GeneralZhangLiao : public StandardGeneral {
public:
virtual std::string name() const { return "张辽"; }
virtual int faction() const { return 1; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("突袭"); return v; }
virtual std::string desc() const { return "突袭：摸牌阶段，你可以改为获得至多两名其他角色的各一张手牌（标准版：改为不摸牌）"; }
virtual bool isTuxi() const { return true; }
virtual int aiThreatMod() const { return 5; } // 每回合削弱敌方手牌，优先压制
virtual bool onDrawPhase(Player* self, Player* opponent);
};
// 诸葛亮：观星（准备阶段观看牌堆顶 X 张并重排）+ 空城（锁定技：无手牌时不能成为【杀】/【决斗】的目标）
class GeneralZhugeLiang : public StandardGeneral {
public:
virtual std::string name() const { return "诸葛亮"; }
virtual int faction() const { return 2; }
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("观星"); v.push_back("空城"); return v; }
virtual std::string desc() const { return "观星：准备阶段，你可以观看牌堆顶的 X 张牌（X 为存活角色数且至多为 5），然后将其中任意数量的牌以任意顺序置于牌堆顶，其余置于牌堆底；空城（锁定技）：若你没有手牌，你不能成为【杀】或【决斗】的目标"; }
virtual bool hasGuanxing() const { return true; }
virtual bool hasKongcheng() const { return true; }
virtual int aiThreatMod() const { return -3; } // 空城时免疫杀/决斗，集火优先级略降
virtual void onTurnStart(Player* self, Player* opponent);
};
// 吕布：无双——锁定技，你使用的【杀】需两张【闪】才能抵消；与你进行【决斗】的角色每次需打出两张【杀】
class GeneralLvBu : public StandardGeneral {
public:
virtual std::string name() const { return "吕布"; }
virtual int faction() const { return 0; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("无双"); return v; }
virtual std::string desc() const { return "无双（锁定技）：你使用的【杀】需两张【闪】才能抵消；与你进行【决斗】的角色每次需打出两张【杀】"; }
virtual bool isWushuang() const { return true; }
virtual int aiThreatMod() const { return 6; } // 伪强命，优先压制
};
// ===== 标准版扩展武将（第三批）：夏侯惇 / 陆逊 / 司马懿 =====
// 夏侯惇：刚烈——每当你受到伤害后，你可以进行判定：若结果不为红桃，则伤害来源选择弃置两张手牌或受到你造成的 1 点伤害
class GeneralXiahouDun : public StandardGeneral {
public:
virtual std::string name() const { return "夏侯惇"; }
virtual int faction() const { return 1; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("刚烈"); return v; }
virtual std::string desc() const { return "刚烈：每当你受到伤害后，你可以进行判定：若结果不为红桃，则伤害来源选择一项：弃置两张手牌，或受到你造成的 1 点伤害"; }
virtual bool isGanglie() const { return true; }
virtual int aiThreatMod() const { return -3; } // 受伤会反制伤害来源，进攻优先级略降
virtual void onDamaged(Player* victim, int damage, int elem);
};
// 陆逊：谦逊（锁定技：不能成为【顺手牵羊】和【乐不思蜀】的目标）+ 连营（失去最后的手牌时摸一张牌）
class GeneralLuXun : public StandardGeneral {
public:
virtual std::string name() const { return "陆逊"; }
virtual int faction() const { return 3; }
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("谦逊"); v.push_back("连营"); return v; }
virtual std::string desc() const { return "谦逊（锁定技）：你不能成为【顺手牵羊】和【乐不思蜀】的目标；连营：当你失去最后的手牌时，你可以摸一张牌"; }
virtual bool hasQianxun() const { return true; }
virtual bool hasLianying() const { return true; }
virtual int aiThreatMod() const { return 2; } // 越打牌越多、不受顺手/乐限制
virtual void onLoseLastHandCard(Player* self);
};
// 司马懿：反馈（受到伤害后可获得伤害来源的一张牌）+ 鬼才（判定牌生效前可打出一张手牌代替之）
class GeneralSimaYi : public StandardGeneral {
public:
virtual std::string name() const { return "司马懿"; }
virtual int faction() const { return 1; }
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("反馈"); v.push_back("鬼才"); return v; }
virtual std::string desc() const { return "反馈：每当你受到伤害后，你可以获得伤害来源的一张牌；鬼才：在任意角色的判定牌生效前，你可以打出一张手牌代替之"; }
virtual bool isFankui() const { return true; }
virtual bool isGuicai() const { return true; }
virtual int aiThreatMod() const { return -2; } // 被打会反拿一张牌，且能改判
virtual void onDamaged(Player* victim, int damage, int elem);
};
// ===== 标准版扩展武将（第四批）：许褚 / 大乔 / 袁术 =====
// 许褚：裸衣——摸牌阶段摸牌时，你可以少摸一张牌：若如此做，本回合你使用【杀】和【决斗】造成的伤害+1
class GeneralXuChu : public StandardGeneral {
public:
virtual std::string name() const { return "许褚"; }
virtual int faction() const { return 1; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("裸衣"); return v; }
virtual std::string desc() const { return "裸衣：摸牌阶段摸牌时，你可以少摸一张牌；若如此做，你于此回合内使用【杀】或【决斗】造成的伤害+1"; }
virtual bool isLuoyi() const { return true; }
virtual int aiThreatMod() const { return 2; } // 裸衣爆发，伤害+1 威胁大
virtual bool onDrawPhase(Player* self, Player* opponent);
};
// 大乔：国色（方块手牌当【乐不思蜀】使用）+ 流离（成为【杀】目标时可弃一张牌转移给攻击范围内另一名角色）
class GeneralDaQiao : public StandardGeneral {
public:
virtual std::string name() const { return "大乔"; }
virtual int faction() const { return 3; }
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("国色"); v.push_back("流离"); return v; }
virtual std::string desc() const { return "国色：你可以将一张方块手牌当【乐不思蜀】使用（快捷键 g）；流离：当你成为【杀】的目标时，你可以弃置一张牌，将此【杀】转移给你攻击范围内的一名其他角色（不能是此【杀】的使用者）"; }
virtual bool hasGuose() const { return true; }
virtual bool hasLiuli() const { return true; }
virtual bool isFemale() const { return true; }
virtual int aiThreatMod() const { return -1; } // 流离难杀，集火优先级略降
virtual std::string activeSkillKey() const { return "g"; }
virtual std::string activeSkillName() const { return "国色"; }
virtual bool useActiveSkill(Player* self, Player* opponent, Game* g);
};
// 袁术：庸肆（锁定技：摸牌阶段多摸 X 张、弃牌阶段开始时须弃 X 张，X=场上存活势力数）+ 伪帝（本作无主公，仅作标识）
class GeneralYuanShu : public StandardGeneral {
public:
virtual std::string name() const { return "袁术"; }
virtual int faction() const { return 0; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("庸肆"); v.push_back("伪帝"); return v; }
virtual std::string desc() const { return "庸肆（锁定技）：摸牌阶段你多摸 X 张牌，弃牌阶段开始时你须弃置 X 张牌（X 为场上存活角色所属的势力数，本作按魏/蜀/吴/群统计）；伪帝（锁定技）：你视为拥有当前主公的主公技（主公为刘备/曹操/孙权时分别获得【激将】/【护驾】/【救援】）"; }
virtual bool isYongsi() const { return true; }
virtual bool hasWeidi() const { return true; }
virtual int aiThreatMod() const { return 2; } // 每回合过牌量更大
};
// ===== 标准版补齐（第五批）：刘备 / 黄月英 / 孙尚香 / 吕蒙 / 华佗 / 貂蝉 =====
// 刘备：仁德（出牌阶段可将任意张手牌交给其他角色，本阶段首次给出达到两张时回复1点体力）+ 激将（主公技）
class GeneralLiuBei : public StandardGeneral {
public:
virtual std::string name() const { return "刘备"; }
virtual int faction() const { return 2; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("仁德"); v.push_back("激将"); return v; }
virtual std::string desc() const { return "仁德：出牌阶段，你可以将任意张手牌交给其他角色；当你于此阶段内给出的牌首次达到两张时，你回复1点体力（快捷键 r）；激将（主公技）：当你需要使用或打出一张【杀】时，你可以令其他蜀势力角色选择是否打出一张【杀】（视为由你使用或打出，出牌阶段按 j 发动）"; }
virtual bool isRende() const { return true; }
virtual bool hasJijiang() const { return true; }
virtual int aiThreatMod() const { return 2; } // 可给队友补牌/回血
virtual std::string activeSkillKey() const { return "r"; }
virtual std::string activeSkillName() const { return "仁德"; }
virtual bool useActiveSkill(Player* self, Player* opponent, Game* g);
};
// 黄月英：集智（使用非延时锦囊时摸一张牌）+ 奇才（锁定技：使用锦囊牌无距离限制）
class GeneralHuangYueYing : public StandardGeneral {
public:
virtual std::string name() const { return "黄月英"; }
virtual int faction() const { return 2; }
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("集智"); v.push_back("奇才"); return v; }
virtual std::string desc() const { return "集智：当你使用一张非延时类锦囊牌时，你可以摸一张牌；奇才（锁定技）：你使用锦囊牌无距离限制（【顺手牵羊】【兵粮寸断】不受距离 1 限制）"; }
virtual bool hasJizhi() const { return true; }
virtual bool hasQicai() const { return true; }
virtual bool isFemale() const { return true; }
virtual int aiThreatMod() const { return 4; } // 锦囊过牌，威胁高
virtual void onCardUsed(Player* user, const Card& card, Player* target);
};
// 孙尚香：结姻（出牌阶段限一次，弃两张手牌令一名已受伤的男性角色与自己各回复1点体力）+ 枭姬（失去装备区里的牌后摸两张牌）
class GeneralSunShangXiang : public StandardGeneral {
public:
virtual std::string name() const { return "孙尚香"; }
virtual int faction() const { return 3; }
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("结姻"); v.push_back("枭姬"); return v; }
virtual std::string desc() const { return "结姻：出牌阶段限一次，你可以弃置两张手牌并选择一名已受伤的男性角色，你与其各回复1点体力（快捷键 j）；枭姬：当你失去装备区里的一张牌后，你可以摸两张牌"; }
virtual bool isJieyin() const { return true; }
virtual bool hasXiaoji() const { return true; }
virtual bool isFemale() const { return true; }
virtual int aiThreatMod() const { return 1; }
virtual std::string activeSkillKey() const { return "j"; }
virtual std::string activeSkillName() const { return "结姻"; }
virtual bool useActiveSkill(Player* self, Player* opponent, Game* g);
};
// 吕蒙：克己（若未于出牌阶段内使用或打出过【杀】，可以跳过弃牌阶段）
class GeneralLvMeng : public StandardGeneral {
public:
virtual std::string name() const { return "吕蒙"; }
virtual int faction() const { return 3; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("克己"); return v; }
virtual std::string desc() const { return "克己：若你未于出牌阶段内使用或打出过【杀】，你可以跳过弃牌阶段"; }
virtual bool isKeji() const { return true; }
virtual int aiThreatMod() const { return 2; } // 蓄牌型武将
};
// 华佗：急救（你的回合外，可将一张红色手牌当【桃】使用）+ 青囊（出牌阶段限一次，弃一张手牌令一名已受伤角色回复1点体力）
class GeneralHuaTuo : public StandardGeneral {
public:
virtual std::string name() const { return "华佗"; }
virtual int faction() const { return 0; }
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("急救"); v.push_back("青囊"); return v; }
virtual std::string desc() const { return "急救：你的回合外，你可以将一张红色手牌当【桃】使用；青囊：出牌阶段限一次，你可以弃置一张手牌并选择一名已受伤的角色，令其回复1点体力（快捷键 q）"; }
virtual bool isJijiu() const { return true; }
virtual bool isQingnang() const { return true; }
virtual int aiThreatMod() const { return 3; } // 治疗型武将
virtual std::string activeSkillKey() const { return "q"; }
virtual std::string activeSkillName() const { return "青囊"; }
virtual bool useActiveSkill(Player* self, Player* opponent, Game* g);
};
// 貂蝉：离间（出牌阶段限一次，弃一张牌令两名男性角色决斗）+ 闭月（结束阶段开始时摸一张牌）
class GeneralDiaoChan : public StandardGeneral {
public:
virtual std::string name() const { return "貂蝉"; }
virtual int faction() const { return 0; }
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("离间"); v.push_back("闭月"); return v; }
virtual std::string desc() const { return "离间：出牌阶段限一次，你可以弃置一张牌并选择两名男性角色，令其中一名男性角色视为对另一名男性角色使用一张【决斗】（此【决斗】不能被【无懈可击】响应，快捷键 l）；闭月：结束阶段开始时，你可以摸一张牌"; }
virtual bool isLijian() const { return true; }
virtual bool isBiyue() const { return true; }
virtual bool isFemale() const { return true; }
virtual int aiThreatMod() const { return 3; }
virtual std::string activeSkillKey() const { return "l"; }
virtual std::string activeSkillName() const { return "离间"; }
virtual bool useActiveSkill(Player* self, Player* opponent, Game* g);
virtual void onEndPhase(Player* self, Player* opponent);
};
// 周瑜：英姿（摸牌阶段可额外摸一张牌）+ 反间（出牌阶段限一次，令一名其他角色选择一种花色，
// 然后该角色获得你的一张手牌并展示之，若此牌与所选花色不吻合，则你对其造成 1 点伤害）
class GeneralZhouYu : public StandardGeneral {
public:
virtual std::string name() const { return "周瑜"; }
virtual int faction() const { return 3; } // 吴
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("英姿"); v.push_back("反间"); return v; }
virtual std::string desc() const { return "英姿：摸牌阶段，你可以额外摸一张牌；反间：出牌阶段限一次，你可以令一名其他角色选择一种花色，然后该角色获得你的一张手牌并展示之，若此牌与所选花色不吻合，则你对其造成 1 点伤害（快捷键 f）"; }
virtual bool hasYingzi() const { return true; }
virtual bool isFanjian() const { return true; }
virtual int aiThreatMod() const { return 2; }
virtual std::string activeSkillKey() const { return "f"; }
virtual std::string activeSkillName() const { return "反间"; }
virtual bool useActiveSkill(Player* self, Player* opponent, Game* g);
virtual bool onDrawPhase(Player* self, Player* opponent);
};
// 武将注册表：未来新增武将时用 registerGeneral() 登记即可（由注册表统一持有并在退出时释放）
class GeneralRegistry {
public:
static std::vector<std::unique_ptr<General> >& all() { return holder().list; }
static int count() { return (int)all().size(); }
static General* get(int idx) {
std::vector<std::unique_ptr<General> >& list = all();
if (list.empty()) return NULL;
if (idx < 0 || idx >= (int)list.size()) return list[0].get();
return list[idx].get();
}
// 登记一个新武将（预留扩展入口）：所有权交给注册表
static void registerGeneral(std::unique_ptr<General> g) { if (g) all().push_back(std::move(g)); }
private:
struct Holder {
std::vector<std::unique_ptr<General> > list;
Holder() {
list.push_back(std::unique_ptr<General>(new GeneralNone()));
list.push_back(std::unique_ptr<General>(new GeneralGuanYu()));
list.push_back(std::unique_ptr<General>(new GeneralZhangFei()));
list.push_back(std::unique_ptr<General>(new GeneralZhaoYun()));
list.push_back(std::unique_ptr<General>(new GeneralMaChao()));
list.push_back(std::unique_ptr<General>(new GeneralHuangZhong()));
list.push_back(std::unique_ptr<General>(new GeneralSunQuan()));
list.push_back(std::unique_ptr<General>(new GeneralGanNing()));
list.push_back(std::unique_ptr<General>(new GeneralHuangGai()));
list.push_back(std::unique_ptr<General>(new GeneralZhenJi()));
list.push_back(std::unique_ptr<General>(new GeneralGuoJia()));
list.push_back(std::unique_ptr<General>(new GeneralCaoCao()));
list.push_back(std::unique_ptr<General>(new GeneralZhangLiao()));   // 12
list.push_back(std::unique_ptr<General>(new GeneralZhugeLiang())); // 13
list.push_back(std::unique_ptr<General>(new GeneralLvBu()));       // 14
list.push_back(std::unique_ptr<General>(new GeneralXiahouDun()));  // 15
list.push_back(std::unique_ptr<General>(new GeneralLuXun()));      // 16
list.push_back(std::unique_ptr<General>(new GeneralSimaYi()));     // 17
list.push_back(std::unique_ptr<General>(new GeneralXuChu()));      // 18
list.push_back(std::unique_ptr<General>(new GeneralDaQiao()));     // 19
list.push_back(std::unique_ptr<General>(new GeneralYuanShu()));    // 20
list.push_back(std::unique_ptr<General>(new GeneralLiuBei()));     // 21
list.push_back(std::unique_ptr<General>(new GeneralHuangYueYing())); // 22
list.push_back(std::unique_ptr<General>(new GeneralSunShangXiang())); // 23
list.push_back(std::unique_ptr<General>(new GeneralLvMeng()));     // 24
list.push_back(std::unique_ptr<General>(new GeneralHuaTuo()));     // 25
list.push_back(std::unique_ptr<General>(new GeneralDiaoChan()));   // 26
list.push_back(std::unique_ptr<General>(new GeneralZhouYu()));     // 27
}
};
static Holder& holder() { static Holder h; return h; }
};

// ==================== 武将池机制 ====================
// 一个武将池 = 池名 + 武将下标列表（GeneralRegistry 中的下标）。当前只有「标将池」，
// 由所有 inStandardPool()==true 的具名武将自动组成；将来扩展新池可直接 registerPool()。
class GeneralPool {
public:
std::string poolName;
std::vector<int> members;
GeneralPool() {}
explicit GeneralPool(const std::string& n) : poolName(n) {}
void add(int idx) { if (idx >= 0) members.push_back(idx); }
int size() const { return (int)members.size(); }
};
class GeneralPoolRegistry {
public:
static std::vector<GeneralPool>& all() { return holder().pools; }
static int count() { return (int)all().size(); }
static GeneralPool* get(int idx) {
std::vector<GeneralPool>& list = all();
if (list.empty()) return NULL;
if (idx < 0 || idx >= (int)list.size()) return &list[0];
return &list[idx];
}
static GeneralPool* standard() { return get(0); } // 0 号池固定为「标将池」
static void registerPool(const GeneralPool& pool) { all().push_back(pool); }
// 从指定池中随机抽取 k 个互不重复的武将下标（Fisher-Yates 洗牌抽样）；池不足 k 个时返回全部
static std::vector<int> drawFromPool(Rng& rng, GeneralPool* pool, int k);
private:
struct Holder {
std::vector<GeneralPool> pools;
Holder() {
GeneralPool stdp("标将池");
for (int i = 0; i < GeneralRegistry::count(); ++i) {
General* g = GeneralRegistry::get(i);
if (g != NULL && g->inStandardPool()) stdp.add(i);
}
pools.push_back(stdp);
}
};
static Holder& holder() { static Holder h; return h; }
};
