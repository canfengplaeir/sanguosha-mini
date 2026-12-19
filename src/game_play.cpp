#include "game.h"
#include "console.h"
#include "ai.h"
using namespace std;

// ==================== 显示双方状态 ====================
void Game::showBothStatus() {
cout << "\n╔══════════════════ 场 上 状 态 ══════════════════╗" << endl;
cout << seatMapText(currentTurnPlayer);
for (size_t k = 0; k < seatOrder.size(); ++k) {
Player* pl = seatOrder[k];
cout << "╟─ 【" << pl->name << "】（" << pl->generalName() << "）";
if (teamMode) cout << " " << teamName(pl->team);
else if (isIdentityMode()) cout << (pl->isLord ? " [主公]" : " [身份未知]");
if (pl->isDead) cout << " 【已阵亡】";
cout << "  体力 " << pl->hp << "/" << pl->maxHp << " " << hpBar(max(0, pl->hp), pl->maxHp)
<< "  手牌 " << pl->handCards.size() << " 张";
if (pl->chained) cout << "  【横置】";
cout << endl;
cout << "║     装备: ";
if (!pl->hasWeapon() && !pl->hasArmor() && !pl->hasOffMount() && !pl->hasDefMount()) cout << "无";
else {
if (pl->hasWeapon()) cout << "武器 " << cardLabel(*pl->weapon) << "  ";
if (pl->hasArmor()) cout << "防具 " << cardLabel(*pl->armor) << "  ";
if (pl->hasOffMount()) cout << "进攻马 " << cardLabel(*pl->offMount) << "(-1)  ";
if (pl->hasDefMount()) cout << "防御马 " << cardLabel(*pl->defMount) << "(+1)";
}
cout << endl;
cout << "║     判定区: ";
if (pl->judgeArea.empty()) cout << "无";
else { for (size_t i = 0; i < pl->judgeArea.size(); ++i) cout << cardLabel(pl->judgeArea[i]) << " "; }
cout << endl;
}
cout << "╚═════════════════════════════════════════════════╝" << endl;
}

string Game::withCount(const string& name, int cnt) {
ostringstream os;
os << "【" << name << "】";
if (cnt > 1) os << "x" << cnt;
return os.str();
}

// 各操作当前是否真正可用（用于动态生成菜单）
// 当前是否还能再出一张【杀】（只看次数限制；技能转化杀同样适用）
bool Game::canUseShaCount(Player* p) {
return p->weaponType() == CARD_ZHUGE_LIANNU || p->shaUsedCount < shaLimitFor(p);
}

bool Game::canPlayShaNow(Player* p) {
return p->findCard(CARD_SHA) != -1 && canUseShaCount(p);
}

bool Game::canPlayTaoNow(Player* p) {
return p->findCard(CARD_TAO) != -1 && p->hp < p->maxHp;
}

bool Game::canPlayJiuNow(Player* p) {
return p->findCard(CARD_JIU) != -1 && !p->hasUsedJiu;
}

bool Game::canPlayZhangbaNow(Player* p) {
return p->weaponType() == CARD_ZHANGBA_MAO && p->shaUsedCount < shaLimitFor(p)
&& (int)p->handCards.size() >= 2;
}

bool Game::canPlayTrickNow(Player* current, Player* opponent, CardType t) {
(void)opponent;
if (current->findCard(t) == -1) return false;
switch (t) {
case CARD_WUZHONGSHENGYOU:
case CARD_NANMANRUQIN:
case CARD_WANJIANQIFA:
case CARD_TAOYUAN:
case CARD_WUGU:
case CARD_TIESUO: return true;
case CARD_SHANDIAN: return !current->hasJudgeCard(CARD_SHANDIAN);
case CARD_JU_DUEL:
case CARD_JIEDAO:
case CARD_HUOGONG:
case CARD_SHUNSHOU:
case CARD_GUOHECHAIQIAO:
case CARD_LEBUSISHU:
case CARD_BINGLIANGCUNDUAN: return hasLegalTarget(current, t);
default: return false;
}
}

int Game::countHandEquip(Player* p) {
int n = 0;
for (size_t i = 0; i < p->handCards.size(); ++i) {
CardType t = p->handCards[i].type;
if (isEquipCard(t)) ++n;
}
return n;
}

// 基本牌子菜单：只列出当前可实际使用的操作
void Game::basicCardMenu(Player* current, Player* opponent) {
while (true) {
if (current->isDead || opponent->isDead) return;
vector<MenuItem> items;
if (canPlayShaNow(current)) {
int shaCnt = current->countCard(CARD_SHA), redCnt = 0, fireCnt = 0, thunderCnt = 0;
for (size_t i = 0; i < current->handCards.size(); ++i) {
const Card& c = current->handCards[i];
if (c.type != CARD_SHA) continue;
if (c.red) ++redCnt;
if (c.attr == ELEM_FIRE) ++fireCnt;
if (c.attr == ELEM_THUNDER) ++thunderCnt;
}
ostringstream os;
os << withCount("杀", shaCnt) << " (红" << redCnt << "/黑" << (shaCnt - redCnt)
<< "，火" << fireCnt << "/雷" << thunderCnt << ")";
items.push_back(MenuItem{ 1, os.str() });
}
if (canPlayTaoNow(current)) {
items.push_back(MenuItem{ 2, withCount("桃", current->countCard(CARD_TAO)) + " (回复1点体力)" });
}
if (canPlayJiuNow(current)) {
items.push_back(MenuItem{ 3, withCount("酒", current->countCard(CARD_JIU)) + " (下一张杀伤害+1)" });
}
if (canPlayZhangbaNow(current)) {
items.push_back(MenuItem{ 4, "【丈八蛇矛】两牌当杀 (两红=红杀 / 两黑=黑杀 / 一红一黑=无色杀)" });
}
// 武将技能：把牌当【杀】使用（武圣 / 龙胆）
if (canUseShaCount(current) && current->general != NULL
&& !current->general->convertTag().empty()) {
vector<int> conv = collectConvertSha(current);
if (!conv.empty()) {
ostringstream os;
os << "【" << current->general->convertTag() << "】把牌当【杀】使用 (可选 "
<< conv.size() << " 张)";
items.push_back(MenuItem{ 5, os.str() });
}
}
if (items.empty()) {
cout << "\n  ── 基本牌 ──\n  当前没有可用的基本牌。\n";
return;
}
cout << "\n  ── 基本牌 ──（可出的牌）──" << endl;
for (size_t i = 0; i < items.size(); ++i) {
cout << "  " << (i + 1) << ". " << items[i].label << endl;
}
cout << "  0. 返回上级" << endl;
cout << "  输入: ";
int choice = 0; bool eof = false;
if (!menuReadChoice(0, (int)items.size(), choice, eof)) return; // EOF
if (choice == 0) return;
int act = items[choice - 1].action;
if (act == 1) useSha(current, opponent);
else if (act == 2) useTao(current);
else if (act == 3) useJiu(current);
else if (act == 4) useZhangba(current, opponent);
else if (act == 5) useConvertSha(current, opponent);
if (current->isDead || opponent->isDead) return;
}
}

// 锦囊牌子菜单：只列出当前可用锦囊，并分即时/延时两组
void Game::trickCardMenu(Player* current, Player* opponent) {
while (true) {
if (current->isDead || opponent->isDead) return;
vector<MenuItem> items;
auto addTrick = [&](int action, CardType t, const string& note) {
if (!canPlayTrickNow(current, opponent, t)) return;
ostringstream os;
os << withCount((Card(t)).name, current->countCard(t));
if (!note.empty()) os << " (" << note << ")";
items.push_back(MenuItem{ action, os.str() });
};
addTrick(1, CARD_WUZHONGSHENGYOU, "摸2张");
addTrick(2, CARD_SHUNSHOU, "牵对方1张牌");
addTrick(3, CARD_GUOHECHAIQIAO, "弃对方1张牌");
addTrick(4, CARD_JU_DUEL, "双方轮流出杀");
addTrick(5, CARD_NANMANRUQIN, "对方需出杀");
addTrick(6, CARD_WANJIANQIFA, "对方需出闪");
addTrick(7, CARD_LEBUSISHU, "判定非红桃跳过出牌");
addTrick(8, CARD_BINGLIANGCUNDUAN, "判定非梅花跳过摸牌");
addTrick(9, CARD_SHANDIAN, "黑桃2-9受3点雷电伤害");
addTrick(10, CARD_TAOYUAN, "双方各回复1点体力");
addTrick(11, CARD_WUGU, "亮2张牌，自己先选1张");
addTrick(12, CARD_JIEDAO, "令对方对你出杀，否则其武器交给你");
addTrick(13, CARD_HUOGONG, "弃同花色牌造成1点火焰伤害");
addTrick(14, CARD_TIESUO, "横置/重置，或重铸摸1张");
if (current->findCard(CARD_TIESUO) != -1) {
items.push_back(MenuItem{ 15, "【铁索连环】重铸（弃置此牌，摸 1 张）" });
}
if (items.empty()) {
cout << "\n  ── 锦囊牌 ──\n  当前没有可用的锦囊牌。\n";
return;
}
{ // 稳定排序：即时锦囊在前、延时锦囊在后，分组标题只出现一次
vector<MenuItem> sorted;
for (size_t i = 0; i < items.size(); ++i)
if (!(items[i].action >= 7 && items[i].action <= 9)) sorted.push_back(items[i]);
for (size_t i = 0; i < items.size(); ++i)
if (items[i].action >= 7 && items[i].action <= 9) sorted.push_back(items[i]);
items.swap(sorted);
}
cout << "\n  ── 锦囊牌 ──（即时 / 延时）──" << endl;
bool printedInstant = false, printedDelayed = false;
for (size_t i = 0; i < items.size(); ++i) {
bool delayed = (items[i].action >= 7 && items[i].action <= 9);
if (!delayed && !printedInstant) { cout << "  [即时锦囊]" << endl; printedInstant = true; }
if (delayed && !printedDelayed) { cout << "  [延时锦囊]" << endl; printedDelayed = true; }
cout << "  " << (i + 1) << ". " << items[i].label << endl;
}
cout << "  0. 返回上级" << endl;
cout << "  输入: ";
int choice = 0; bool eof = false;
if (!menuReadChoice(0, (int)items.size(), choice, eof)) return; // EOF
if (choice == 0) return;
int act = items[choice - 1].action;
if (act == 1) useWuzhongshengyou(current);
else if (act == 2) useShunshou(current, opponent);
else if (act == 3) useGuohe(current, opponent);
else if (act == 4) useDuel(current, opponent);
else if (act == 5) useNanman(current, opponent);
else if (act == 6) useWanjian(current, opponent);
else if (act == 7) useDelayJudge(current, opponent, CARD_LEBUSISHU);
else if (act == 8) useDelayJudge(current, opponent, CARD_BINGLIANGCUNDUAN);
else if (act == 9) useDelayJudge(current, opponent, CARD_SHANDIAN);
else if (act == 10) useTaoyuan(current, opponent);
else if (act == 11) useWugu(current, opponent);
else if (act == 12) useJiedao(current, opponent);
else if (act == 13) useHuogong(current, opponent);
else if (act == 14) useTiesuo(current, opponent, 0);
else if (act == 15) useTiesuoRecast(current);
if (current->isDead || opponent->isDead) return;
}
}

// 规则速查：出牌阶段随时可看（不影响手牌与输入）——内容按【当前模式】动态生成
void Game::showRuleHelp() {
bool withMounts = deckWithMounts || (mode != NULL && mode->withMounts());
int sLimit = (mode != NULL) ? mode->shaLimit() : 1;
int dCount = (mode != NULL) ? mode->drawCount() : 2;
int hBonus = (mode != NULL) ? mode->handLimitBonus() : 0;
cout << "\n╔═══════════════════════ 规 则 速 查 ═══════════════════════╗" << endl;
cout << "║ ● 当前模式：" << modeName() << endl;
{
ostringstream os;
os << "║   开局手牌：";
if (mode != NULL && mode->teamMode()) {
os << "1号位 " << mode->initialHandForSeat(1) << " 张 · 2号位 " << mode->initialHandForSeat(2)
<< " 张 · 3号位 " << mode->initialHandForSeat(3) << " 张 · 4号位 " << mode->initialHandForSeat(4) << " 张";
} else if (mode != NULL && mode->identityMode()) {
os << "全部 " << mode->playerCount() << " 名角色各 " << mode->initialHandForSeat(1) << " 张";
} else {
os << "先手 " << (mode != NULL ? mode->initialHand(true) : 3) << " 张 · 后手 "
<< (mode != NULL ? mode->initialHand(false) : 4) << " 张";
}
os << "；每回合摸 " << dCount << " 张；弃牌上限 = 体力";
if (hBonus > 0) os << " + " << hBonus;
os << "（至少 1 张）";
cout << os.str() << endl;
}
if (sLimit >= 99)
cout << "║   【杀】每回合不限次数（本模式无出杀次数限制）；【酒】令下一张【杀】伤害 +1。" << endl;
else
cout << "║   【杀】每回合限 " << sLimit << " 次（【诸葛连弩】、武将【咆哮】不限）；【酒】令下一张【杀】伤害 +1。" << endl;
cout << "║   体力 ≤ 0 进入濒死，从当前回合角色开始按座次依次求桃（濒死者可用【桃】或【酒】自救）；" << endl;
cout << "║   回合结束弃牌阶段手牌数不能超过弃牌上限。" << endl;
cout << "║   【闪】响应【杀】/【万箭齐发】（【八卦阵】可判定代替）；【桃】出牌阶段回 1 血或濒死救援。" << endl;
cout << "║ ● 5 种游戏模式与距离/攻击范围" << endl;
cout << "║   1v1 单挑（153 张） · 无限火力（摸 3 杀不限次） · 2v2 团队战（4 人 160 张）" << endl;
cout << "║   身份局·5 人（1 主 1 忠 2 反 1 内，160 张） · 身份局·8 人（1 主 2 忠 4 反 1 内，160 张）" << endl;
cout << "║   距离按存活座位计算：相邻为 1，隔一人为 2；阵亡角色不计入距离。" << endl;
if (mode != NULL && mode->teamMode())
cout << "║   2v2：1、4 号位为蓝队，2、3 号位为红队；一队全部阵亡则另一队获胜。" << endl;
else if (mode != NULL && mode->identityMode())
cout << "║   身份局：主公身份公开，其余隐藏；主公+忠臣 / 反贼 / 内奸三方阵营，结算时揭示身份。" << endl;
cout << "║   攻击范围：徒手/诸葛连弩/古锭刀 1 · 雌雄双股剑/寒冰剑/青釭剑 2 ·" << endl;
cout << "║             贯石斧/青龙偃月刀/丈八蛇矛 3 · 方天画戟/朱雀羽扇 4 · 麒麟弓 5" << endl;
cout << "║   限距离 1 的锦囊：【顺手牵羊】【兵粮寸断】；【过河拆桥】【火攻】【决斗】等不限。" << endl;
cout << "║   【借刀杀人】目标须装备武器，且其攻击范围内有合法目标；【方天画戟】最后手牌杀可多指至多 2 目标。" << endl;
cout << "║ ● 官方 FAQ 关键口径" << endl;
cout << "║   判定区后置先判（LIFO）；【闪电】未中/无懈顺延传递且跳过已有【闪电】的角色；" << endl;
cout << "║   【铁索连环】属性伤害先解除自身横置，再从当前回合角色起按座次顺序传导；" << endl;
cout << "║   司马懿【鬼才】在判定生效前改判，郭嘉【天妒】获得最终生效的判定牌；" << endl;
cout << "║   【寒冰剑】防止伤害仅弃手牌/装备（不含判定区），不触发受伤技能；【贯石斧】不可弃自身。" << endl;
cout << "║ ● 出牌阶段快捷键一览" << endl;
cout << "║   1~N=直选打出  z=丈八蛇矛  s=武圣/龙胆当杀  c=制衡  k=苦肉  q=奇袭/青囊" << endl;
cout << "║   g=国色  r=仁德  j=结姻/激将(主公技)  l=离间  f=反间  h=规则速查  0=结束出牌" << endl;
cout << "║ ● 当前牌堆（" << (withMounts ? "军争官方 160 张，含 7 张坐骑" : "军争官方 153 张，坐骑除外") << "）" << endl;
{
ostringstream os;
os << "║   基本牌: 杀 " << cardNum[CARD_SHA] << "（含火杀/雷杀）、闪 " << cardNum[CARD_SHAN]
<< "、桃 " << cardNum[CARD_TAO] << "、酒 " << cardNum[CARD_JIU];
cout << os.str() << endl;
}
cout << "║   锦囊牌: 决斗 " << cardNum[CARD_JU_DUEL] << " · 无中生有 " << cardNum[CARD_WUZHONGSHENGYOU]
<< " · 过河拆桥 " << cardNum[CARD_GUOHECHAIQIAO] << " · 顺手牵羊 " << cardNum[CARD_SHUNSHOU]
<< " · 万箭齐发 " << cardNum[CARD_WANJIANQIFA] << endl;
cout << "║           南蛮入侵 " << cardNum[CARD_NANMANRUQIN] << " · 无懈可击 " << cardNum[CARD_WUXIE]
<< " · 乐不思蜀 " << cardNum[CARD_LEBUSISHU] << " · 兵粮寸断 " << cardNum[CARD_BINGLIANGCUNDUAN]
<< " · 闪电 " << cardNum[CARD_SHANDIAN] << endl;
cout << "║           桃园结义 " << cardNum[CARD_TAOYUAN] << " · 五谷丰登 " << cardNum[CARD_WUGU]
<< " · 借刀杀人 " << cardNum[CARD_JIEDAO] << " · 火攻 " << cardNum[CARD_HUOGONG]
<< " · 铁索连环 " << cardNum[CARD_TIESUO] << endl;
cout << "║   装备牌: 武器 " << (cardNum[CARD_ZHUGE_LIANNU] + cardNum[CARD_GUANSHI_FU] + cardNum[CARD_QINGLONG_DAO]
+ cardNum[CARD_ZHANGBA_MAO] + cardNum[CARD_HANBING_JIAN] + cardNum[CARD_GUDING_DAO]
+ cardNum[CARD_CIXIONG] + cardNum[CARD_QINGGANG] + cardNum[CARD_FANGTIAN]
+ cardNum[CARD_QILIN] + cardNum[CARD_ZHUQUE])
<< " · 防具 " << (cardNum[CARD_BAGUA_ZHEN] + cardNum[CARD_RENWANG_DUN] + cardNum[CARD_BAIYIN_SHI] + cardNum[CARD_TENGJIA]);
if (withMounts) cout << " · 坐骑 " << (cardNum[CARD_CHITU] + cardNum[CARD_DAWAN] + cardNum[CARD_ZIXING]
+ cardNum[CARD_JUEYING] + cardNum[CARD_DILU] + cardNum[CARD_ZHUAHUANG] + cardNum[CARD_HUALIU]);
cout << endl;
if (withMounts)
cout << "║           进攻马(-1): 赤兔/大宛/紫骍 · 防御马(+1): 绝影/的卢/爪黄飞电/骅骝" << endl;
cout << "║ ● 标将池 27 名具名武将（魏 7 · 蜀 8 · 吴 8 · 群 4）" << endl;
cout << "║   [五虎上将 · 蜀 5 名]" << endl;
cout << "║   关羽【武圣】红色牌（手牌或装备区）当【杀】；张飞【咆哮】【杀】不限次数；赵云【龙胆】【闪】【杀】互换；" << endl;
cout << "║   马超【马术+铁骑】计算距离 -1，【杀】判定红色则不可被【闪】响应；" << endl;
cout << "║   黄忠【烈弓】目标手牌数 ≥ 你的体力，或 ≤ 你的攻击范围时，【杀】不可被【闪】响应。" << endl;
cout << "║   [标准版第一批 · 6 名]" << endl;
cout << "║   孙权【制衡】出牌阶段限一次，弃置任意张牌（手牌或装备区）摸等量牌（c）；【救援】主公技：吴势力桃额外回 1 血；" << endl;
cout << "║   甘宁【奇袭】黑色牌（手牌或装备区）当【过河拆桥】使用（q）；" << endl;
cout << "║   黄盖【苦肉】出牌阶段失去 1 点体力摸两张牌，可多次（k）；" << endl;
cout << "║   甄姬（3 血）【倾国】黑色手牌当【闪】；【洛神】准备阶段判定（可改判），黑色则获得并可重复；" << endl;
cout << "║   郭嘉（3 血）【天妒】判定牌生效后可获得；【遗计】每受 1 点伤害摸两张牌并可将其中任意张交给他人；" << endl;
cout << "║   曹操【奸雄】受到伤害后可获得造成伤害的牌；【护驾】主公技：需出【闪】时可令其他魏势力角色代出。" << endl;
cout << "║   [标准版第二批 · 3 名]" << endl;
cout << "║   张辽【突袭】摸牌阶段可改为不摸牌，获得至多两名其他角色的各一张手牌；" << endl;
cout << "║   诸葛亮（3 血）【观星】准备阶段观看牌堆顶 X 张（X=存活角色数，至多 5）并重排牌堆顶/底；" << endl;
cout << "║                  【空城】锁定技：没有手牌时不能成为【杀】或【决斗】的目标；" << endl;
cout << "║   吕布【无双】锁定技：你使用的【杀】需两张【闪】才能抵消；与你【决斗】的角色每次需打出两张【杀】。" << endl;
cout << "║   [标准版第三批 · 3 名]" << endl;
cout << "║   夏侯惇【刚烈】每当你受到伤害后，可判定：结果不为红桃，则伤害来源选择弃置两张手牌，或受到你造成的 1 点伤害；" << endl;
cout << "║   陆逊（3 血）【谦逊】锁定技：不能成为【顺手牵羊】和【乐不思蜀】的目标；" << endl;
cout << "║                【连营】当你失去最后的手牌时，可以摸一张牌；" << endl;
cout << "║   司马懿（3 血）【反馈】每当你受到伤害后，可获得伤害来源的一张牌（手牌随机或装备区指定）；" << endl;
cout << "║                【鬼才】在任意角色的判定牌生效前，可打出一张手牌代替之（在每次判定时询问）。" << endl;
cout << "║   [标准版第四批 · 3 名]" << endl;
cout << "║   许褚【裸衣】摸牌阶段可少摸一张牌：若如此做，本回合（至回合结束）你使用的【杀】和【决斗】造成的伤害+1；" << endl;
cout << "║   大乔（3 血）【国色】你可以将一张方块牌（手牌或装备区）当【乐不思蜀】使用（g）；" << endl;
cout << "║                【流离】当你成为【杀】的目标时，可弃置一张牌，将此【杀】转移给你攻击范围内的一名其他角色；" << endl;
cout << "║   袁术【庸肆】锁定技：摸牌阶段多摸 X 张牌，弃牌阶段开始时须先弃置 X 张牌（含手牌与装备区，X=场上存活势力数）；" << endl;
cout << "║                【伪帝】锁定技：视为拥有当前主公的主公技（主公为刘备/曹操/孙权时获得对应主公技）。" << endl;
cout << "║   [标准版第五批补齐 · 7 名]" << endl;
cout << "║   刘备【仁德】出牌阶段可将任意张手牌交给其他角色，本阶段首次给出达到两张时回复 1 点体力（r）；" << endl;
cout << "║        【激将】主公技：需要使用或打出【杀】时可令其他蜀势力角色代出【杀】（出牌阶段按 j）；" << endl;
cout << "║   黄月英（3 血）【集智】使用非延时锦囊（含【无懈可击】，不含重铸）时摸一张牌；【奇才】使用锦囊无距离限制；" << endl;
cout << "║   孙尚香（3 血）【结姻】出牌阶段限一次，弃两张手牌令一名已受伤男性角色与自己各回 1 血（j）；【枭姬】失装备摸 2 张；" << endl;
cout << "║   吕蒙【克己】未于自己的出牌阶段内使用或打出过【杀】，可以跳过弃牌阶段；" << endl;
cout << "║   华佗（3 血）【急救】回合外可将一张红色牌（手牌或装备区）当【桃】使用；【青囊】出牌阶段限一次弃 1 手牌回 1 血（q）；" << endl;
cout << "║   貂蝉（3 血）【离间】出牌阶段限一次，弃一张牌令两名男性角色决斗（l，不经无懈）；【闭月】结束阶段摸一张牌；" << endl;
cout << "║   周瑜（3 血）【英姿】摸牌阶段可额外摸一张牌；【反间】出牌阶段限一次，令他人选花色获展 1 手牌，不符受 1 伤（f）。" << endl;
cout << "║ ● 主公 / 身份局 / 拼点" << endl;
cout << "║   主公：体力上限+1并回复1点体力；刘备主公技【激将】、曹操主公技【护驾】、孙权主公技【救援】；" << endl;
cout << "║         袁术【伪帝】视为拥有当前主公的主公技；" << endl;
cout << "║   身份：主公 / 忠臣 / 反贼 / 内奸；5 人 1主1忠2反1内，8 人 1主2忠4反1内（公开信息 AI，结算揭示全部身份）；" << endl;
cout << "║   拼点：双方各以一张手牌同时亮出比点数，点数大者赢；点数相同发起拼点者输；拼点牌进入弃牌堆。" << endl;
cout << "╚═══════════════════════════════════════════════════════════╝" << endl;
}

// ==================== 出牌阶段：手牌编号直选 + 字母快捷键 ====================
// 输入手牌面板上的编号 1~N 直接打出该牌；z 丈八蛇矛；s 武将转化【杀】；h 规则速查；0 结束出牌。
void Game::playPhase(Player* current, Player* opponent) {
(void)opponent;
while (true) {
if (isIdentityMode() && mode != NULL && mode->isGameOver(this)) {
cout << "\n  【身份局】胜负已分，结束出牌阶段。" << endl;
break;
}
showBothStatus();
if (!current->handFresh || current->shownCount != (int)current->handCards.size()) {
current->showHandCards(); // 手牌有变动（或本回合还没展示过）才重绘，避免同一屏重复
}
cout << "\n════════ 出牌阶段 · 第 " << turnNo << " 回合 · " << current->name
<< " · 已出【杀】" << current->shaUsedCount << "/" << shaLimitFor(current) << " · 手牌 "
<< current->handCards.size() << " 张 ════════" << endl;
cout << "  直接输入手牌编号 1~" << current->handCards.size() << " 打出该牌" << endl;
cout << "  快捷键: z=丈八蛇矛  s="
<< (current->general != NULL && !current->general->convertTag().empty() ? current->general->convertTag() : string("武将转化"))
<< "当杀";
if (current->general != NULL && !current->general->activeSkillKey().empty()) {
bool usedOnce = (current->general->isZhiheng() && current->zhihengUsed)
|| (current->general->isJieyin() && current->jieyinUsed)
|| (current->general->isQingnang() && current->qingnangUsed)
|| (current->general->isLijian() && current->lijianUsed)
|| (current->general->isFanjian() && current->fanjianUsed);
cout << "  " << current->general->activeSkillKey() << "=" << current->general->activeSkillName()
<< (usedOnce ? "（本回合已发动）" : "");
}
if (hasJijiangActive(current)) {
cout << "  j=激将";
}
cout << "  h=规则速查  0=结束出牌" << endl;
cout << "  (【闪】【无懈可击】为响应牌，不能主动打出，会在对方出牌时询问)" << endl;
cout << "  输入: ";
string tok;
if (!commandReadToken(tok)) break; // 输入流结束 → 结束出牌阶段
if (tok == "0") break;
if (tok == "h" || tok == "H") { showRuleHelp(); continue; }
if (tok == "z" || tok == "Z") {
if (!canPlayZhangbaNow(current)) {
cout << "  现在不能发动【丈八蛇矛】（需装备丈八蛇矛、手牌≥2、本回合还有出杀次数）。" << endl;
} else {
Player* tg = playerPickTarget(current, CARD_SHA);
if (tg == NULL) cout << "  没有可以发动【丈八蛇矛】的目标。" << endl;
else useZhangba(current, tg);
}
if (current->isDead || firstAliveEnemy(current) == NULL) break;
continue;
}
if (tok == "s" || tok == "S") {
if (current->general == NULL || current->general->convertTag().empty()) {
cout << "  当前武将没有把牌当【杀】的技能。" << endl;
} else if (!canUseShaCount(current)) {
cout << "  本回合【杀】次数已用完！" << endl;
} else {
Player* tg = playerPickTarget(current, CARD_SHA);
if (tg == NULL) cout << "  没有合法的【杀】目标。" << endl;
else useConvertSha(current, tg);
}
if (current->isDead || firstAliveEnemy(current) == NULL) break;
continue;
}
// 武将主动技能快捷键：孙权 c=制衡 / 黄盖 k=苦肉 / 甘宁 q=奇袭 / 大乔 g=国色 / 刘备 r=仁德 /
// 孙尚香 j=结姻 / 华佗 q=青囊 / 貂蝉 l=离间 / 周瑜 f=反间
if (current->general != NULL && !current->general->activeSkillKey().empty()) {
string key = current->general->activeSkillKey();
if (tok == key || tok == string(1, (char)(key[0] - 'a' + 'A'))) {
current->general->useActiveSkill(current, opponent, this);
if (current->isDead || firstAliveEnemy(current) == NULL) break;
continue;
}
}
// 主公技【激将】（刘备为主公，或袁术【伪帝】拥有当前主公的主公技）：按 j 向蜀势力其他角色借【杀】
if ((tok == "j" || tok == "J") && current->general != NULL && hasJijiangActive(current)) {
Player* tg = playerPickTarget(current, CARD_SHA);
if (tg == NULL) cout << "  没有合法的【杀】目标，无法发动【激将】。" << endl;
else useJijiang(current, tg);
if (current->isDead || firstAliveEnemy(current) == NULL) break;
continue;
}
// 解析数字编号（严格全数字）
bool allDigits = !tok.empty();
for (size_t i = 0; i < tok.size(); ++i) if (tok[i] < '0' || tok[i] > '9') { allDigits = false; break; }
if (!allDigits) {
string keys = "z / s";
if (current->general != NULL && !current->general->activeSkillKey().empty()) keys += " / " + current->general->activeSkillKey();
if (hasJijiangActive(current)) keys += " / j";
cout << "  ※ 无效输入：请输入手牌编号 1~" << current->handCards.size() << "，或 " << keys << " / h / 0。" << endl;
continue;
}
int num = atoi(tok.c_str());
vector<int> order = handDisplayOrder(current);
if (num < 1 || num > (int)order.size()) {
cout << "  ※ 编号超出范围：当前手牌编号为 1~" << order.size() << "。" << endl;
continue;
}
tryPlayHandCard(current, opponent, order[num - 1]);
if (current->isDead || firstAliveEnemy(current) == NULL) break;
}
}

// 把指定手牌当作“牌面自身”尝试打出；不可用/响应牌给出原因且不消耗
bool Game::tryPlayHandCard(Player* current, Player* opponent, int rawIdx) {
// 【修复】直选出牌时调用方传的 opponent 可能为 NULL（群体锦囊不需要单一目标），统一补全，避免空指针闪退
if (opponent == NULL && current != NULL) opponent = otherPlayer(current);
if (current == NULL || rawIdx < 0 || rawIdx >= (int)current->handCards.size()) return false;
Card c = current->handCards[rawIdx];
CardType t = c.type;
if (t == CARD_SHAN || t == CARD_WUXIE) {
cout << "  【" << c.name << "】是响应牌，不能主动打出（对方出【杀】/【万箭齐发】或锦囊结算时会询问）。" << endl;
if (current->general != NULL && current->general->canActAsSha(c))
cout << "  提示：你有【" << current->general->convertTag() << "】，可按 s 把它当【杀】使用。" << endl;
return false;
}
forcedPickIdx = rawIdx;
bool ok = false;
switch (t) {
case CARD_SHA: {
if (!canUseShaCount(current)) { forcedPickIdx = -1; cout << "  本回合【杀】次数已用完！" << endl; return false; }
Player* tg = playerPickTarget(current, CARD_SHA);
if (tg == NULL) { forcedPickIdx = -1; return false; }
useSha(current, tg); ok = true; break;
}
case CARD_TAO:
if (!canPlayTaoNow(current)) { forcedPickIdx = -1; cout << "  当前体力已满，不能使用【桃】。" << endl; return false; }
useTao(current); ok = true; break;
case CARD_JIU:
if (!canPlayJiuNow(current)) { forcedPickIdx = -1; cout << "  现在不能使用【酒】（本回合已用过，或体力已满不能用酒自救）。" << endl; return false; }
useJiu(current); ok = true; break;
case CARD_TIESUO: useTiesuo(current, NULL, 0); ok = true; break;
case CARD_WUZHONGSHENGYOU: useWuzhongshengyou(current); ok = true; break;
case CARD_SHUNSHOU: {
Player* tg = playerPickTarget(current, CARD_SHUNSHOU);
if (tg == NULL) { forcedPickIdx = -1; return false; }
useShunshou(current, tg); ok = true; break;
}
case CARD_GUOHECHAIQIAO: {
Player* tg = playerPickTarget(current, CARD_GUOHECHAIQIAO);
if (tg == NULL) { forcedPickIdx = -1; return false; }
useGuohe(current, tg); ok = true; break;
}
case CARD_JU_DUEL: {
Player* tg = playerPickTarget(current, CARD_JU_DUEL);
if (tg == NULL) { forcedPickIdx = -1; return false; }
useDuel(current, tg); ok = true; break;
}
case CARD_NANMANRUQIN: useNanman(current, NULL); ok = true; break;
case CARD_WANJIANQIFA: useWanjian(current, NULL); ok = true; break;
case CARD_TAOYUAN: useTaoyuan(current, NULL); ok = true; break;
case CARD_WUGU: useWugu(current, NULL); ok = true; break;
case CARD_JIEDAO: {
Player* tg = playerPickTarget(current, CARD_JIEDAO);
if (tg == NULL) { forcedPickIdx = -1; return false; }
useJiedao(current, tg); ok = true; break;
}
case CARD_HUOGONG: {
Player* tg = playerPickTarget(current, CARD_HUOGONG);
if (tg == NULL) { forcedPickIdx = -1; return false; }
useHuogong(current, tg); ok = true; break;
}
case CARD_LEBUSISHU:
case CARD_BINGLIANGCUNDUAN: {
Player* tg = playerPickTarget(current, t);
if (tg == NULL) { forcedPickIdx = -1; return false; }
useDelayJudge(current, tg, t); ok = true; break;
}
case CARD_SHANDIAN:
if (current->hasJudgeCard(CARD_SHANDIAN)) { forcedPickIdx = -1; cout << "  你的判定区已经有【闪电】。" << endl; return false; }
useDelayJudge(current, current, t); ok = true; break;
default:
if (isEquipCard(t)) { forcedPickIdx = -1; equipCard(current, rawIdx); ok = true; }
else { forcedPickIdx = -1; cout << "  这张牌暂时无法使用。" << endl; }
break;
}
forcedPickIdx = -1;
return ok;
}

// ==================== 玩家手牌选择辅助 ====================
// 列出候选手牌并让玩家选择其中一张，返回手牌真实下标；【杀】会标注红/黑
// allowCancel=true 时输入 0 表示取消；返回 -1 表示取消、输入流结束或无候选牌
int Game::playerPickHandCard(Player* p, const vector<int>& candidates, const string& prompt, bool allowCancel) {
if (p == NULL) return -1;
// 【边界检查·单一入口】玩家选牌的所有路径都经过这里：先过滤越界/重复候选，
// 保证菜单编号、返回下标与真实手牌一一对应，避免越界索引或删牌后下标错位。
vector<int> valid;
for (size_t k = 0; k < candidates.size(); ++k) {
int idx = candidates[k];
if (idx < 0 || idx >= (int)p->handCards.size()) continue;
bool dup = false;
for (size_t j = 0; j < valid.size(); ++j) if (valid[j] == idx) { dup = true; break; }
if (!dup) valid.push_back(idx);
}
if (valid.empty()) return -1;
// 【出牌直选】若玩家刚刚在出牌阶段直接输入了某张手牌的编号，且该牌在候选集中，直接用这张，不再询问
if (forcedPickIdx >= 0) {
for (size_t k = 0; k < valid.size(); ++k) {
if (valid[k] == forcedPickIdx) { forcedPickIdx = -1; return valid[k]; }
}
}
cout << prompt << endl;
for (size_t k = 0; k < valid.size(); ++k) {
Card c = p->handCards[valid[k]];
cout << "   " << (k + 1) << "." << cardLabel(c) << "(" << (c.red ? "红色" : "黑色") << ")";
cout << endl;
}
if (allowCancel) cout << "   0. 取消" << endl;
cout << "  输入: ";
int choice = 0; bool eof = false;
if (!menuReadChoice(allowCancel ? 0 : 1, (int)valid.size(), choice, eof)) return -1; // EOF
if (allowCancel && choice == 0) return -1;
return valid[choice - 1];
}

// 玩家选择两张不同的手牌（丈八蛇矛、贯石斧）；成功返回 true 并写出两张牌的手牌下标
bool Game::playerPickTwoHandCards(Player* p, const string& title, int &first, int &second) {
vector<int> all;
for (size_t i = 0; i < p->handCards.size(); ++i) all.push_back((int)i);
int a = playerPickHandCard(p, all, title + " 请选择第 1 张牌:", true);
if (a == -1) return false;
vector<int> rest;
for (size_t i = 0; i < all.size(); ++i) if (all[i] != a) rest.push_back(all[i]);
int b = playerPickHandCard(p, rest, title + " 请选择第 2 张牌:", true);
if (b == -1) return false;
first = a; second = b;
return true;
}

// 玩家自己选择要用哪一张同名牌（手牌带花色点数）；只有一张时直接使用，不打扰
int Game::playerPickTypeCard(Player* p, CardType t, const string& title, bool allowCancel) {
vector<int> idxs;
for (size_t i = 0; i < p->handCards.size(); ++i) {
if (p->handCards[i].type == t) idxs.push_back((int)i);
}
if (idxs.empty()) return -1;
// 【出牌直选】刚输入的编号正好是这种牌 → 直接用这张
if (forcedPickIdx >= 0 && forcedPickIdx < (int)p->handCards.size()
&& p->handCards[forcedPickIdx].type == t) {
int f = forcedPickIdx; forcedPickIdx = -1; return f;
}
if (idxs.size() == 1) { if (forcedPickIdx == idxs[0]) forcedPickIdx = -1; return idxs[0]; }
return playerPickHandCard(p, idxs, title, allowCancel);
}

// ==================== 拆 / 牵 / 寒冰剑：官方规则（使用者选区域，手牌随机一张） ====================
// 使用者（玩家）选择要对对手弃/牵的区域：对手手牌随机一张 / 武器 / 防具
int Game::playerPickTargetZone(Player* target, const string& title, bool allowJudge) {
int handSize = (int)target->handCards.size();
vector<int> idxs;
vector<string> labels;
if (handSize > 0) {
ostringstream os;
os << "对手的一张手牌（随机，共 " << handSize << " 张）";
idxs.push_back(rng.below(handSize));
labels.push_back(os.str());
}
int eqIdx = handSize;
if (target->hasWeapon()) { idxs.push_back(eqIdx); labels.push_back("武器 " + cardLabel(*target->weapon)); ++eqIdx; }
if (target->hasArmor()) { idxs.push_back(eqIdx); labels.push_back("防具 " + cardLabel(*target->armor)); ++eqIdx; }
if (target->hasOffMount()) { idxs.push_back(eqIdx); labels.push_back("进攻马 " + cardLabel(*target->offMount)); ++eqIdx; }
if (target->hasDefMount()) { idxs.push_back(eqIdx); labels.push_back("防御马 " + cardLabel(*target->defMount)); ++eqIdx; }
if (allowJudge) {
for (size_t j = 0; j < target->judgeArea.size(); ++j) {
idxs.push_back(eqIdx + (int)j);
labels.push_back("判定区的 " + cardLabel(target->judgeArea[j]));
}
}
if (idxs.empty()) return -1;
cout << title << endl;
for (size_t k = 0; k < idxs.size(); ++k) {
cout << "   " << (k + 1) << ". " << labels[k] << endl;
}
cout << "  输入: ";
int choice = 0; bool eof = false;
if (!menuReadChoice(1, (int)idxs.size(), choice, eof)) return -1;
return idxs[choice - 1];
}

// ==================== 智能弃牌阶段 ====================
void Game::discardPhase(Player* current) {
if (current->isDead) return; // [修复3] 死人不弃牌
// 【吕蒙·克己】：若你未于出牌阶段内使用或打出过【杀】，你可以跳过弃牌阶段
if (current->general != NULL && current->general->isKeji() && !current->usedShaThisTurn) {
bool useKeji = false;
if (current->isAI) {
useKeji = true;
cout << "\n[弃牌阶段] AI 决策(克己)：" << current->name << " 本回合未使用/打出过【杀】，发动【克己】跳过弃牌阶段。" << endl;
} else {
useKeji = confirm(current, "你本回合未使用或打出过【杀】，是否发动【克己】跳过弃牌阶段?");
}
if (useKeji) {
if (!current->isAI) cout << "  " << current->name << " 发动【克己】，跳过弃牌阶段。" << endl;
return;
}
if (!current->isAI) cout << "  " << current->name << " 放弃发动【克己】。" << endl;
}
if (current->general != NULL && current->general->onDiscardPhase(current, otherPlayer(current))) {
cout << "  [" << current->generalName() << "] 技能接管了弃牌阶段。" << endl;
return;
}
// 【袁术·庸肆】（锁定技）：弃牌阶段开始时，须先弃置 X 张牌（含手牌与装备区，不足则全弃；X = 场上存活势力数）
if (current->general != NULL && current->general->isYongsi()) {
int fx = aliveFactionCount();
cout << "\n[弃牌阶段] 【庸肆】锁定技：" << current->name << " 须先弃置 " << fx
<< " 张牌（含手牌与装备区，场上存活势力数 " << fx << "）。" << endl;
for (int k = 0; k < fx && ownCardCount(current) > 0; ++k) {
if (current->isAI) {
int bestR = 0, lowest = 100000;
for (size_t i = 0; i < current->handCards.size(); ++i) {
int v = aiKeepValue(current, current->handCards[i].type);
if (v < lowest) { lowest = v; bestR = (int)i; }
}
const std::optional<Card>* eqSlots[4] = { &current->weapon, &current->armor, &current->offMount, &current->defMount };
for (int s = 0; s < 4; ++s) {
if (!eqSlots[s]->has_value()) continue;
int v = aiEquippedCardKeepValue(current, s, **eqSlots[s]);
if (v < lowest) { lowest = v; bestR = equipZoneIndex(current, s); }
}
Card chosenCard;
if (ownCardAt(current, bestR, chosenCard)) {
cout << "AI 【庸肆】弃置了: " << cardLabel(chosenCard) << endl;
}
discardOwnCardAt(current, bestR);
} else {
current->showHandCards();
cout << "\n  【庸肆】还需要弃置 " << (fx - k) << " 张牌（可选手牌或装备区；不足则全部弃置）。" << endl;
int r = pickOwnCardMenu(current, "  【庸肆】请选择要弃置的牌（手牌或装备区）:", false);
if (r == -1) {
// 输入流结束：自动弃置一张非关键牌（先手牌后装备），避免卡死
int autoR = 0;
if (!current->handCards.empty()) {
for (size_t i = 0; i < current->handCards.size(); ++i) {
CardType t = current->handCards[i].type;
if (t != CARD_SHAN && t != CARD_TAO && t != CARD_WUXIE) { autoR = (int)i; break; }
}
}
Card autoCard;
if (ownCardAt(current, autoR, autoCard)) {
cout << "  (输入结束，自动弃置: " << cardLabel(autoCard) << ")" << endl;
}
discardOwnCardAt(current, autoR);
} else {
discardOwnCardAt(current, r);
}
}
}
}
int handLimit = max(1, current->hp) + mode->handLimitBonus();
int handSize = (int)current->handCards.size();
if (handSize > handLimit) {
cout << "\n[弃牌阶段] " << current->name << " 手牌数(" << handSize
<< ")超过体力值(" << current->hp << ")，需要弃置 " << (handSize - handLimit) << " 张牌。" << endl;
if (current->isAI) {
while ((int)current->handCards.size() > handLimit) {
// AI 弃牌：弃掉保留价值最低的一张（不再盲弃第一张非防御牌）
int discardIdx = 0, lowest = 100000;
for (size_t i = 0; i < current->handCards.size(); ++i) {
int v = aiKeepValue(current, current->handCards[i].type);
if (v < lowest) { lowest = v; discardIdx = (int)i; }
}
cout << "AI 弃置了: " << cardLabel(current->handCards[discardIdx]) << endl;
current->takeHandCardAt(discardIdx, true);
}
} else {
current->showHandCards();
while ((int)current->handCards.size() > handLimit) {
int remain = (int)current->handCards.size() - handLimit;
cout << "\n  还需要弃置 " << remain << " 张牌。" << endl;
// 【修复】候选手牌按手牌面板的展示顺序（handDisplayOrder）排列，
// 弃牌列表的编号与上方手牌编号一一对应，不会再出现“看中 2 号却弃了别的牌”
vector<int> all = handDisplayOrder(current);
int idx = playerPickHandCard(current, all, "  请选择要弃置的牌（编号与上方手牌面板一致）:", false);
if (idx == -1) {
// 输入流结束时自动弃置一张非关键牌，避免卡死
int autoIdx = 0;
for (size_t i = 0; i < current->handCards.size(); ++i) {
CardType t = current->handCards[i].type;
if (t != CARD_SHAN && t != CARD_TAO && t != CARD_WUXIE) { autoIdx = (int)i; break; }
}
cout << "  (输入结束，自动弃置: " << cardLabel(current->handCards[autoIdx]) << ")" << endl;
current->takeHandCardAt(autoIdx, true);
continue;
}
Card discardedCard = current->handCards[idx];
cout << "  你弃置了: " << cardLabel(discardedCard) << "("
<< (discardedCard.red ? "红色" : "黑色") << ")" << endl;
current->takeHandCardAt(idx, true);
current->showHandCards(); // 弃掉一张后重绘手牌面板，让剩余牌的新编号保持一致
}
}
}
}

// ==================== 装备与【杀】结算辅助 ====================
// 需要玩家确认（AI 由调用处条件直接放行）
bool Game::confirm(Player* p, const string& q) {
if (p->isAI) return true;
cout << "  ※ " << q << "   [1] 是  [0] 否  输入: ";
int c = 0; bool eof = false;
if (!menuReadChoice(0, 1, c, eof)) return false; // 输入流结束时默认不发动
return c == 1;
}

// 当前角色“可主动弃置”的牌数：手牌 + 防具区（【贯石斧】自身作为武器不能当费用弃掉）
int Game::totalDiscardable(Player* p) {
return (int)p->handCards.size() + ((p->hasArmor()) ? 1 : 0)
+ ((p->hasOffMount()) ? 1 : 0) + ((p->hasDefMount()) ? 1 : 0);
}

// 弃置自己的一张牌进入弃牌堆：r < 手牌数 → 手牌；r == 手牌数 → 武器；r == 手牌数+1 → 防具
void Game::discardOwnCardAt(Player* p, int r) {
if (p == NULL) return;
int hs = (int)p->handCards.size();
int equipCount = (p->hasWeapon() ? 1 : 0) + (p->hasArmor() ? 1 : 0)
+ (p->hasOffMount() ? 1 : 0) + (p->hasDefMount() ? 1 : 0);
if (r < 0 || r >= hs + equipCount) { // 【边界检查】越界不是静默失败，也不动任何牌
cout << "  无效的弃牌编号。" << endl;
return;
}
if (r < hs) {
Card c = p->takeHandCardAt(r, true);
cout << "  弃置了" << cardLabel(c) << endl;
return;
}
// 装备区按存在顺序编号：武器 → 防具 → 进攻马 → 防御马
int eq = r - hs;
std::optional<Card>* slots[4] = { &p->weapon, &p->armor, &p->offMount, &p->defMount };
const char* labels[4] = { "武器", "防具", "进攻马", "防御马" };
for (int k = 0; k < 4; ++k) {
if (!slots[k]->has_value()) continue;
if (eq == 0) {
Card c = **slots[k];
slots[k]->reset();
p->consumedByType[(int)c.type]++;
discardPile.push_back(c);
cout << "  弃置了" << labels[k] << "区的" << cardLabel(c) << endl;
if (c.type == CARD_BAIYIN_SHI) {
p->hp = min(p->hp + 1, p->maxHp);
cout << "  【白银狮子】离场，" << p->name << " 回复1点体力。当前体力: " << p->hp << endl;
}
notifyLoseEquipment(p, c); // 【孙尚香·枭姬】
return;
}
--eq;
}
}

// ==================== 自己的牌统一编号 r（手牌 → 装备区）====================
// 「自己的牌」编号：0..手牌数-1 = 手牌；其后按“存在的装备槽”顺序：武器 → 防具 → 进攻马 → 防御马。
// discardOwnCardAt / takeOwnCardAt / 奇袭 / 国色 / 制衡 / 急救 / 武圣 统一使用该编号。
int Game::ownCardCount(Player* p) const {
if (p == NULL) return 0;
return (int)p->handCards.size() + (p->hasWeapon() ? 1 : 0) + (p->hasArmor() ? 1 : 0)
+ (p->hasOffMount() ? 1 : 0) + (p->hasDefMount() ? 1 : 0);
}

bool Game::ownCardAt(Player* p, int r, Card& out) const {
if (p == NULL) return false;
int hs = (int)p->handCards.size();
if (r < 0 || r >= ownCardCount(p)) return false;
if (r < hs) { out = p->handCards[r]; return true; }
int eq = r - hs;
const std::optional<Card>* slots[4] = { &p->weapon, &p->armor, &p->offMount, &p->defMount };
for (int k = 0; k < 4; ++k) {
if (!slots[k]->has_value()) continue;
if (eq == 0) { out = **slots[k]; return true; }
--eq;
}
return false;
}

int Game::attackRangeIfUseOwnCard(Player* p, int r) const {
if (p == NULL) return 1;
bool usingWeapon = (p->hasWeapon() && r == (int)p->handCards.size());
return usingWeapon ? 1 : attackRange(p);
}

// 玩家从自己的手牌/装备区候选中选择一张（r 编号）；取消或候选无效返回 -1
int Game::playerPickOwnCard(Player* p, const vector<int>& cands, const string& prompt, bool allowCancel) {
if (p == NULL) return -1;
vector<int> valid;
for (size_t k = 0; k < cands.size(); ++k) {
int r = cands[k];
if (r < 0 || r >= ownCardCount(p)) continue;
bool dup = false;
for (size_t j = 0; j < valid.size(); ++j) if (valid[j] == r) { dup = true; break; }
if (!dup) valid.push_back(r);
}
if (valid.empty()) return -1;
const char* eqName[4] = { "武器", "防具", "进攻马", "防御马" };
const std::optional<Card>* slots[4] = { &p->weapon, &p->armor, &p->offMount, &p->defMount };
int hs = (int)p->handCards.size();
cout << prompt << endl;
for (size_t k = 0; k < valid.size(); ++k) {
Card c;
if (!ownCardAt(p, valid[k], c)) continue;
if (valid[k] < hs) {
cout << "   " << (k + 1) << ". " << cardLabel(c) << endl;
} else {
string slot = "装备区";
int eq = valid[k] - hs;
for (int s = 0; s < 4; ++s) {
if (!slots[s]->has_value()) continue;
if (eq == 0) { slot = eqName[s]; break; }
--eq;
}
cout << "   " << (k + 1) << ". " << cardLabel(c) << "（" << slot << "区）" << endl;
}
}
if (allowCancel) cout << "   0. 取消" << endl;
cout << "  输入: ";
int choice = 0; bool eof = false;
if (!menuReadChoice(allowCancel ? 0 : 1, (int)valid.size(), choice, eof)) return -1;
if (allowCancel && choice == 0) return -1;
return valid[choice - 1];
}

// 取走自己的牌：r 与 discardOwnCardAt 编号一致（0..手牌数-1 = 手牌；其后按现有装备顺序为武器/防具/进攻马/防御马）
// 用于【制衡】弃装备、【急救】用红色装备当桃等。consumed=true 进入弃牌堆并触发白银狮子回血/枭姬。
Card Game::takeOwnCardAt(Player* p, int r, bool consumed, bool announce) {
if (p == NULL) return Card();
int hs = (int)p->handCards.size();
int equipCount = (p->hasWeapon() ? 1 : 0) + (p->hasArmor() ? 1 : 0)
+ (p->hasOffMount() ? 1 : 0) + (p->hasDefMount() ? 1 : 0);
if (r < 0 || r >= hs + equipCount) return Card();
if (r < hs) return p->takeHandCardAt(r, consumed);
int eq = r - hs;
std::optional<Card>* slots[4] = { &p->weapon, &p->armor, &p->offMount, &p->defMount };
const char* labels[4] = { "武器", "防具", "进攻马", "防御马" };
for (int k = 0; k < 4; ++k) {
if (!slots[k]->has_value()) continue;
if (eq == 0) {
Card c = **slots[k];
slots[k]->reset();
if (consumed) {
p->consumedByType[(int)c.type]++;
discardPile.push_back(c);
}
if (announce) cout << "  弃置了" << labels[k] << "区的" << cardLabel(c) << endl;
if (c.type == CARD_BAIYIN_SHI) {
p->hp = min(p->hp + 1, p->maxHp);
cout << "  【白银狮子】离场，" << p->name << " 回复1点体力。当前体力: " << p->hp << endl;
}
notifyLoseEquipment(p, c); // 【孙尚香·枭姬】
return c;
}
--eq;
}
return Card();
}

// 按序号取走目标一张牌（0..handSize-1 手牌；其后依次为 武器、防具、判定区）
bool Game::takeCardByIndex(Player* target, int r, bool toThief, Player* thief) {
if (target == NULL) return false; // 【边界检查】空目标
if (toThief && thief == NULL) return false;
int total = target->totalCards();
if (r < 0 || r >= total) return false;
int handSize = (int)target->handCards.size();
if (r < handSize) {
// 被牵走：离开目标手牌但未消耗（进入牵牌者手中）；被拆掉：离开目标手牌并消耗
Card c = target->takeHandCardAt(r, !toThief);
if (toThief) {
thief->gainCard(c, false); // 顺手/借刀等非摸牌获得：计入 gainedCount 并重置 handFresh
noteKnownCard(target, thief, c); // 被牵/被交出的牌是明牌：失主知道它在对方手里
}
cout << "  " << (toThief ? "牵走" : "拆掉") << "了 " << target->name << " 的: " << cardLabel(c) << endl;
return true;
}
// 装备区按“实际存在”的槽位顺序编号：武器 → 防具 → 进攻马 → 防御马
int eq = r - handSize;
std::optional<Card>* slots[4] = { &target->weapon, &target->armor, &target->offMount, &target->defMount };
const char* labels[4] = { "武器", "防具", "进攻马", "防御马" };
for (int k = 0; k < 4; ++k) {
if (!slots[k]->has_value()) continue;
if (eq == 0) {
Card c = **slots[k];
slots[k]->reset();
if (toThief) {
thief->gainCard(c, false); // 顺手/借刀等非摸牌获得：计入 gainedCount 并重置 handFresh
noteKnownCard(target, thief, c); // 被牵/被交出的牌是明牌
} else {
target->consumedByType[(int)c.type]++; // 装备被拆进入弃牌堆
discardPile.push_back(c);
}
cout << "  " << (toThief ? "牵走" : "拆掉") << "了 " << target->name << " 的" << labels[k]
<< cardLabel(c) << endl;
// 【白银狮子】离开装备区：回复1点体力
if (c.type == CARD_BAIYIN_SHI) {
target->hp = min(target->hp + 1, target->maxHp);
cout << "  【白银狮子】离场，" << target->name << " 回复1点体力。当前体力: " << target->hp << endl;
}
notifyLoseEquipment(target, c); // 【孙尚香·枭姬】：被拆/被牵/被麒麟弓射落/被寒冰剑弃置
return true;
}
--eq;
}
if (eq >= 0 && eq < (int)target->judgeArea.size()) {
Card c = physicalCard(target->judgeArea[eq]); // 国色等虚拟牌离场时还原为实体牌
target->judgeArea.erase(target->judgeArea.begin() + eq);
if (toThief) {
thief->gainCard(c, false);
noteKnownCard(target, thief, c);
} else {
target->consumedByType[(int)c.type]++;
discardPile.push_back(c);
}
cout << "  " << (toThief ? "牵走" : "拆掉") << "了 " << target->name << " 判定区的 " << cardLabel(c) << endl;
return true;
}
return false;
}

// 从目标处取一张牌（手牌或装备区，随机）；toThief=true 时收入自己手牌（玩家用）
bool Game::takeOneCardFrom(Player* target, bool toThief, Player* thief) {
int total = target->totalCards();
if (total == 0) return false;
int r = rng.below(total);
return takeCardByIndex(target, r, toThief, thief);
}

// 装备一张手牌
void Game::equipCard(Player* p, int handIdx) {
if (p == NULL) return;
// 【边界检查】装备区/弃牌堆等副作用发生前先校验下标，越界直接拒绝
if (handIdx < 0 || handIdx >= (int)p->handCards.size()) {
cout << "  无效的手牌编号，无法装备。" << endl;
return;
}
Card c = p->handCards[handIdx];
bool isWeapon = isWeaponCard(c.type);
bool isArmor = isArmorCard(c.type);
bool isMount = isMountCard(c.type);
if (!isWeapon && !isArmor && !isMount) { cout << "  该牌不能装备！" << endl; return; }
std::optional<Card>& slot = isWeapon ? p->weapon
: (isArmor ? p->armor : (isOffMountCard(c.type) ? p->offMount : p->defMount));
bool hadOld = slot.has_value();
Card oldCard;
if (hadOld) {
oldCard = *slot;
cout << "  " << p->name << " 替换下" << cardLabel(oldCard) << endl;
p->consumedByType[(int)oldCard.type]++; // 旧装备进入弃牌堆，计入全局牌池消耗
discardPile.push_back(oldCard);          // 旧装备实体牌进入弃牌堆等待循环
}
slot = c;
cout << p->name << " 装备了" << cardLabel(c);
if (isMount) cout << (isOffMountCard(c.type) ? "（进攻马：到其他角色距离 -1）" : "（防御马：其他角色到你的距离 +1）");
cout << "！" << endl;
p->takeHandCardAt(handIdx, false); // 手牌进入装备区：此时新旧装备与牌堆已严格守恒，随后再触发白银狮子/枭姬
if (hadOld) {
if (oldCard.type == CARD_BAIYIN_SHI) {
p->hp = min(p->hp + 1, p->maxHp);
cout << "  【白银狮子】离场，" << p->name << " 回复1点体力。当前体力: " << p->hp << endl;
}
notifyLoseEquipment(p, oldCard); // 【孙尚香·枭姬】：失去装备区里的牌后可以摸两张
}
}

// 玩家装备菜单：只列出装备牌，支持输入重试，可连续更换装备
void Game::equipMenu(Player* current) {
bool shownEmpty = false;
while (true) {
vector<int> idxs;
for (size_t i = 0; i < current->handCards.size(); ++i) {
if (isEquipCard(current->handCards[i].type)) idxs.push_back((int)i);
}
if (idxs.empty()) {
if (!shownEmpty) { cout << "\n  ── 装备牌 ──\n  当前没有可装备的牌。\n"; }
return;
}
shownEmpty = true;
cout << "\n  ── 装备牌 ──（武器 / 防具 / 坐骑）──" << endl;
for (size_t k = 0; k < idxs.size(); ++k) {
Card c = current->handCards[idxs[k]];
cout << "   " << (k + 1) << ". " << cardLabel(c) << "(";
if (isWeaponCard(c.type)) cout << "武器，攻击范围 " << weaponRangeOf(c.type);
else if (isArmorCard(c.type)) cout << "防具";
else cout << (isOffMountCard(c.type) ? "进攻马，距离 -1" : "防御马，距离 +1");
cout << ")" << endl;
}
cout << "   0. 返回上级" << endl;
cout << "  选择要装备的牌 (0:返回) 输入: ";
int choice = 0; bool eof = false;
if (!menuReadChoice(0, (int)idxs.size(), choice, eof)) return; // EOF
if (choice == 0) return;
equipCard(current, idxs[choice - 1]);
if (current->isDead) return;
}
}
