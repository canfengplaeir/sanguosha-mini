// ==================== 武将模块 · 吴势力（8 名）：孙权 / 甘宁 / 黄盖 / 陆逊 / 大乔 / 孙尚香 / 吕蒙 / 周瑜（v1.2.12 从 general.h/general.cpp 拆出） ====================
// 具体派生类仅在本文件可见；外部通过 general.h 的工厂声明与 GeneralRegistry 访问。
#include "general.h"
#include "player.h"
#include "game.h"
#include "console.h"
using namespace std;

// ==================== 武将类定义 ====================
// 孙权：制衡——出牌阶段限一次，弃置任意张手牌，然后摸等量的牌（快捷键 c）
class GeneralSunQuan : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_ZHIHENG | SKILL_JIUYUAN); }
virtual std::string name() const { return "孙权"; }
virtual int faction() const { return 3; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("制衡"); return v; }
virtual std::string desc() const { return "制衡：出牌阶段限一次，你可以弃置任意张牌（手牌或装备区），然后摸等量的牌（快捷键 c）"; }
virtual int aiThreatMod() const { return 6; } // 制衡过牌，持续威胁高
virtual std::string activeSkillKey() const { return "c"; }
virtual std::string activeSkillName() const { return "制衡"; }
virtual bool useActiveSkill(Player* self, Player* opponent, Game* g);
};

// 甘宁：奇袭——可以将一张黑色手牌当【过河拆桥】使用（快捷键 q）
class GeneralGanNing : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_QIXI); }
virtual std::string name() const { return "甘宁"; }
virtual int faction() const { return 3; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("奇袭"); return v; }
virtual std::string desc() const { return "奇袭：你可以将一张黑色牌（手牌或装备区）当【过河拆桥】使用（快捷键 q）"; }
virtual int aiThreatMod() const { return 4; } // 奇袭持续拆牌
virtual std::string activeSkillKey() const { return "q"; }
virtual std::string activeSkillName() const { return "奇袭"; }
virtual bool useActiveSkill(Player* self, Player* opponent, Game* g);
};

// 黄盖：苦肉——出牌阶段，失去 1 点体力，然后摸两张牌（可多次，快捷键 k）
class GeneralHuangGai : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_KUROU); }
virtual std::string name() const { return "黄盖"; }
virtual int faction() const { return 3; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("苦肉"); return v; }
virtual std::string desc() const { return "苦肉：出牌阶段，你可以失去 1 点体力，然后摸两张牌（可多次，快捷键 k）"; }
virtual int aiThreatMod() const { return 6; } // 苦肉爆发，优先压制
virtual std::string activeSkillKey() const { return "k"; }
virtual std::string activeSkillName() const { return "苦肉"; }
virtual bool useActiveSkill(Player* self, Player* opponent, Game* g);
};

// 陆逊：谦逊（锁定技：不能成为【顺手牵羊】和【乐不思蜀】的目标）+ 连营（失去最后的手牌时摸一张牌）
class GeneralLuXun : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_QIANXUN | SKILL_LIANYING); }
virtual std::string name() const { return "陆逊"; }
virtual int faction() const { return 3; }
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("谦逊"); v.push_back("连营"); return v; }
virtual std::string desc() const { return "谦逊（锁定技）：你不能成为【顺手牵羊】和【乐不思蜀】的目标；连营：当你失去最后的手牌时，你可以摸一张牌"; }
virtual int aiThreatMod() const { return 2; } // 越打牌越多、不受顺手/乐限制
virtual void onLoseLastHandCard(Player* self);
};

// 大乔：国色（方块手牌当【乐不思蜀】使用）+ 流离（成为【杀】目标时可弃一张牌转移给攻击范围内另一名角色）
class GeneralDaQiao : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_GUOSE | SKILL_LIULI | SKILL_FEMALE); }
virtual std::string name() const { return "大乔"; }
virtual int faction() const { return 3; }
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("国色"); v.push_back("流离"); return v; }
virtual std::string desc() const { return "国色：你可以将一张方块牌（手牌或装备区）当【乐不思蜀】使用（快捷键 g）；流离：当你成为【杀】的目标时，你可以弃置一张牌，将此【杀】转移给你攻击范围内的一名其他角色（不能是此【杀】的使用者）"; }
virtual int aiThreatMod() const { return -1; } // 流离难杀，集火优先级略降
virtual std::string activeSkillKey() const { return "g"; }
virtual std::string activeSkillName() const { return "国色"; }
virtual bool useActiveSkill(Player* self, Player* opponent, Game* g);
};

// 孙尚香：结姻（出牌阶段限一次，弃两张手牌令一名已受伤的男性角色与自己各回复1点体力）+ 枭姬（失去装备区里的牌后摸两张牌）
class GeneralSunShangXiang : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_JIEYIN | SKILL_XIAOJI | SKILL_FEMALE); }
virtual std::string name() const { return "孙尚香"; }
virtual int faction() const { return 3; }
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("结姻"); v.push_back("枭姬"); return v; }
virtual std::string desc() const { return "结姻：出牌阶段限一次，你可以弃置两张手牌并选择一名已受伤的男性角色，你与其各回复1点体力（快捷键 j）；枭姬：当你失去装备区里的一张牌后，你可以摸两张牌"; }
virtual int aiThreatMod() const { return 1; }
virtual std::string activeSkillKey() const { return "j"; }
virtual std::string activeSkillName() const { return "结姻"; }
virtual bool useActiveSkill(Player* self, Player* opponent, Game* g);
};

// 吕蒙：克己（若未于出牌阶段内使用或打出过【杀】，可以跳过弃牌阶段）
class GeneralLvMeng : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_KEJI); }
virtual std::string name() const { return "吕蒙"; }
virtual int faction() const { return 3; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("克己"); return v; }
virtual std::string desc() const { return "克己：若你未于出牌阶段内使用或打出过【杀】，你可以跳过弃牌阶段"; }
virtual int aiThreatMod() const { return 2; } // 蓄牌型武将
};

// 周瑜：英姿（摸牌阶段可额外摸一张牌）+ 反间（出牌阶段限一次，令一名其他角色选择一种花色，
// 然后该角色获得你的一张手牌并展示之，若此牌与所选花色不吻合，则你对其造成 1 点伤害）
class GeneralZhouYu : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_YINGZI | SKILL_FANJIAN); }
virtual std::string name() const { return "周瑜"; }
virtual int faction() const { return 3; } // 吴
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("英姿"); v.push_back("反间"); return v; }
virtual std::string desc() const { return "英姿：摸牌阶段，你可以额外摸一张牌；反间：出牌阶段限一次，你可以令一名其他角色选择一种花色，然后该角色获得你的一张手牌并展示之，若此牌与所选花色不吻合，则你对其造成 1 点伤害（快捷键 f）"; }
virtual int aiThreatMod() const { return 2; }
virtual std::string activeSkillKey() const { return "f"; }
virtual std::string activeSkillName() const { return "反间"; }
virtual bool useActiveSkill(Player* self, Player* opponent, Game* g);
virtual bool onDrawPhase(Player* self, Player* opponent);
};

// ==================== 技能实现（需要 Game 完整定义） ====================
// —— 孙权【制衡】——
bool GeneralSunQuan::useActiveSkill(Player* self, Player* opponent, Game* g) {
(void)opponent;
if (g == NULL) return false;
return g->useZhihengSkill(self);
}

// —— 甘宁【奇袭】——
bool GeneralGanNing::useActiveSkill(Player* self, Player* opponent, Game* g) {
if (g == NULL) return false;
return g->useQixiSkill(self, opponent);
}

// —— 黄盖【苦肉】——
bool GeneralHuangGai::useActiveSkill(Player* self, Player* opponent, Game* g) {
(void)opponent;
if (g == NULL) return false;
return g->useKurouSkill(self);
}

// —— 陆逊【连营】：当你失去最后的手牌时，你可以摸一张牌 ——
void GeneralLuXun::onLoseLastHandCard(Player* self) {
if (self == NULL || self->game == NULL || self->isDead) return;
Game* g = self->game;
bool use = false;
if (self->isAI) {
use = true;
cout << "AI 技能【连营】：" << self->name << " 失去最后的手牌，摸一张牌。" << endl;
} else {
use = g->skillConfirm(self, "你失去了最后的手牌，是否发动【连营】摸一张牌?");
}
if (!use) {
if (!self->isAI) cout << "  " << self->name << " 放弃发动【连营】。" << endl;
return;
}
self->draw(1);
}

// —— 大乔【国色】/【流离】 ——
bool GeneralDaQiao::useActiveSkill(Player* self, Player* opponent, Game* g) {
if (g == NULL) return false;
return g->useGuoseSkill(self, opponent);
}

// —— 孙尚香【结姻】 ——
bool GeneralSunShangXiang::useActiveSkill(Player* self, Player* opponent, Game* g) {
(void)opponent;
if (g == NULL) return false;
return g->useJieyinSkill(self);
}

// —— 周瑜【英姿】：摸牌阶段，你可以额外摸一张牌（AI 必发动；玩家确认） ——
bool GeneralZhouYu::onDrawPhase(Player* self, Player* opponent) {
(void)opponent;
if (self == NULL || self->game == NULL || self->isDead) return false;
Game* g = self->game;
int dc = (g->mode != NULL) ? g->mode->drawCount() : 2;
bool use = false;
if (self->isAI) {
use = true;
cout << "AI 技能【英姿】：" << self->name << " 摸牌阶段额外摸一张牌。" << endl;
} else {
use = g->skillConfirm(self, "摸牌阶段：是否发动【英姿】额外摸一张牌?");
}
if (!use) {
cout << "  " << self->name << " 放弃发动【英姿】。" << endl;
return false;
}
self->draw(dc + 1);
return true;
}

// —— 周瑜【反间】 ——
bool GeneralZhouYu::useActiveSkill(Player* self, Player* opponent, Game* g) {
(void)opponent;
if (g == NULL) return false;
return g->useFanjianSkill(self);
}

// ==================== 工厂函数（GeneralRegistry::Holder 按固定下标调用） ====================
std::unique_ptr<General> createGeneralSunQuan() { return std::unique_ptr<General>(new GeneralSunQuan()); }
std::unique_ptr<General> createGeneralGanNing() { return std::unique_ptr<General>(new GeneralGanNing()); }
std::unique_ptr<General> createGeneralHuangGai() { return std::unique_ptr<General>(new GeneralHuangGai()); }
std::unique_ptr<General> createGeneralLuXun() { return std::unique_ptr<General>(new GeneralLuXun()); }
std::unique_ptr<General> createGeneralDaQiao() { return std::unique_ptr<General>(new GeneralDaQiao()); }
std::unique_ptr<General> createGeneralSunShangXiang() { return std::unique_ptr<General>(new GeneralSunShangXiang()); }
std::unique_ptr<General> createGeneralLvMeng() { return std::unique_ptr<General>(new GeneralLvMeng()); }
std::unique_ptr<General> createGeneralZhouYu() { return std::unique_ptr<General>(new GeneralZhouYu()); }
