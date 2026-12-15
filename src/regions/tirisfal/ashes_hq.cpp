#include "ScriptMgr.h"
#include "Map.h"
#include "PathGenerator.h"
#include "MotionMaster.h"
#include "UpdateFields.h"
#include "Player.h"
#include "Creature.h"
#include "../../shared/PersonalActors.h"
#include <array>
#include <map>
#include <mutex>
#include <cmath>
namespace {
using namespace Ashes::PersonalActors;
struct Slot { ActorPosition pos; unsigned stage; };
static constexpr Slot slots[] = {
    {{9601200, 1801.7632000f, 54.1493600f, 62.5367130f, 1.5857916f},1},
    {{9601201, 1797.6451000f, 57.0333180f, 62.5367130f, 0.3998398f},1},   // with the others, until Aldric sends the player south
    {{9601202, 1798.4705000f, 61.5842970f, 62.5364950f, 5.5860090f},1},
    {{9601203, 1805.4518000f, 55.4295040f, 62.5562060f, 2.5353353f},1},
    {{9601204, 1807.0154000f, 59.2577970f, 62.6286660f, 3.2563312f},1},
    {{9601211, 1796.8612000f, 86.9419860f, 60.8676830f, 2.2275412f},2},
    {{9601211, 1806.5846000f, 93.9581800f, 61.0060650f, 5.3887706f},2},
    {{9601212, 1795.6349000f, 53.3064000f, 62.0386500f, 0.9826744f},2},
    {{9601213, 1803.8312000f, 55.1560440f, 62.5367550f, 1.9801303f},2},
    {{9601214, 1803.6266357f, 32.5866650f, 61.0787384f, 1.6332222f},3},
    {{9601211, 1812.3816000f, 86.8440600f, 61.0521620f, 2.3335705f},2},
    {{9601211, 1782.7299000f, 88.6038500f, 61.2881130f, 2.6830728f},2},
    {{9601211, 1810.4320000f, 37.1783940f, 60.3724370f, 3.7787060f},2},
    {{9601210, 1779.7333069f, 112.3333244f, 61.6920700f, 5.0991570f},3},
    {{9601211, 1819.4666138f, 35.3999982f, 61.0920715f, 2.2378893f},3},
    {{9601215, 1780.9333089f, 98.7555478f, 61.7809626f, 5.1857581f},3},
    {{9601210, 1802.2666626f, 97.7777710f, 61.6031825f, 4.7075076f},3},
    {{9601210, 1754.8666687f, 37.8666649f, 61.4920731f, 0.3939836f},3},
    {{9601211, 1755.7866943f, 56.7466637f, 60.8120697f, 0.0160592f},3},
    {{9601210, 1823.3066162f, 98.8799927f, 61.6654053f, 4.2383276f},3},
    {{9601210, 1753.4666748f, 76.0888844f, 61.3365122f, 5.9177100f},3},
    {{9601216, 1767.5999756f, 37.9333315f, 61.3587379f, 0.5160683f},4},
    {{9601211, 1767.1466553f, 55.3066635f, 60.4387360f, 0.0624367f},4},
    {{9601210, 1786.2666626f, 90.8666592f, 61.6254044f, 5.1546002f},4},
    {{9601210, 1788.7333374f, 30.2666650f, 61.1587372f, 1.1152628f},4},
    {{9601210, 1746.8000183f, 72.5999956f, 61.2920685f, 6.0163210f},4},
    {{9601211, 1824.3555094f, 83.1999944f, 61.2920685f, 3.9982202f},4},
    {{9601217, 1837.7999573f, 104.5999928f, 62.8920746f, 4.0635101f},4},
    {{9601210, 1768.6666260f, 72.6666613f, 60.9587364f, 5.8567238f},4},
    {{9601210, 1829.5110677f, 96.7111028f, 61.8254089f, 4.1018976f},5},
    {{9601211, 1762.5332947f, 65.9333286f, 60.5587349f, 6.0727891f},5},
    {{9601210, 1747.4667053f, 51.8666639f, 60.8254013f, 0.1026235f},5},
    {{9601210, 1755.3778076f, 45.8666636f, 60.6698507f, 0.2439764f},5},
    {{9601210, 1832.2666423f, 74.4888840f, 61.2920685f, 3.6543159f},5},
    {{9601211, 1778.0444743f, 29.5111097f, 61.4698486f, 0.8612720f},5},
    {{9601210, 1758.6666565f, 77.1333294f, 61.6920700f, 5.8581909f},5},
    {{9601210, 1769.2444255f, 102.6666590f, 61.8254089f, 5.3407482f},5},
    {{9601210, 1826.3110758f, 33.8666649f, 61.2031809f, 2.3690998f},6},
    {{9601211, 1819.1999919f, 88.7111053f, 61.6476288f, 4.2105697f},6},
    {{9601210, 1820.5999451f, 108.1333256f, 62.0920677f, 4.3616280f},6},
    {{9601210, 1801.6666870f, 89.9333267f, 61.6254082f, 4.7248196f},6},
    {{9601211, 1802.6821000f, 35.8053740f, 60.1958200f, 5.7618284f},2},
    {{9601211, 1783.4141000f, 52.9106450f, 60.3994030f, 2.0900910f},2},
    {{9601211, 1781.1776000f, 64.1052000f, 60.4848330f, 5.1884804f},2},
    {{9601201, 1798.7235000f, 58.3922270f, 62.5365680f, 1.4068003f},1},   // his own place once the others have gone home
};
struct Walk { unsigned slot; float x,y,z; };
static constexpr Walk walks[] = {
    {13, 1784.0266495f, 110.3499907f, 61.6454014f},
    {14, 1817.3199371f, 32.6233317f, 61.1620705f},
    {16, 1806.1399689f, 100.8888809f, 61.5876245f},
    {17, 1752.9300156f, 39.5466646f, 61.2354076f},
    {18, 1753.5280322f, 51.8186638f, 60.7934055f},
    {19, 1819.8159387f, 94.1386601f, 61.5347374f},
    {20, 1752.0200195f, 71.8577735f, 61.4142888f},
    {22, 1768.3786450f, 50.8826637f, 60.3640694f},
};
constexpr unsigned Count=sizeof(slots)/sizeof(slots[0]);
struct State { std::array<ObjectGuid,Count> actors{}; uint32 poll=0,phase=0,walkPoll=0,beat=0; bool outward=false; };
std::map<ObjectGuid,State> states; std::mutex lock;
unsigned Stage(Player* p) {
 if (!p->GetQuestRewardStatus(96012)) return p->GetQuestStatus(96012)==QUEST_STATUS_COMPLETE?1:0;
 unsigned s=1;
 if(p->GetQuestRewardStatus(100107))s=2;   // Burden of Grace
 if(p->GetQuestRewardStatus(101034))s=3;   // A Kingdom of Ashes
 if(p->GetQuestRewardStatus(100408))s=4;   // Steed of the Fallen
 if(p->GetQuestRewardStatus(100606))s=5;   // Price of Conviction
 if(p->GetQuestRewardStatus(101065))s=6;   // the charter
 return s;
}
// The five are only at the ruins when the story has not taken them elsewhere.
bool Present(Player* p,uint32 entry) {
 auto r=[p](uint32 q){return p->GetQuestRewardStatus(q);};
 switch(entry){
  case 9601201: return !(r(101000) && !r(101001)) && !(r(101050) && !r(101053));   // the crypt, then Andorhal
  case 9601200: case 9601202: case 9601203: case 9601204:
   return p->GetQuestStatus(100100)==QUEST_STATUS_NONE && !r(100100);   // they go home once Aldric sends the player south
  default: return true;
 }
}
// Malrec's two places: the gathering spot while the others are still at the Ruins, his own place after.
bool SlotWanted(Player* p,unsigned i) {
 if(slots[i].pos.entry!=9601201)return true;
 bool together=p->GetQuestStatus(100100)==QUEST_STATUS_NONE && !p->GetQuestRewardStatus(100100);
 return (i==1)==together;
}
void Clear(Player* p,State& s){for(auto& g:s.actors)Remove(p,g);}
void Cleanup(Player* p){std::lock_guard<std::mutex> l(lock);auto it=states.find(p->GetGUID());if(it!=states.end()){Clear(p,it->second);states.erase(it);}}
class AshesHQ : public PlayerScript {
public: AshesHQ():PlayerScript("ashes_hq_player"){}
 void OnPlayerUpdate(Player* p,uint32 diff) override {
  std::lock_guard<std::mutex> l(lock);
  auto it=states.find(p->GetGUID());
  float dx=p->GetPositionX()-1802.0692f,dy=p->GetPositionY()-57.490855f;
  bool near=p->IsInWorld()&&p->IsAlive()&&p->GetMapId()==0&&p->getRace(true)==RACE_UNDEAD_PLAYER&&p->getClass()==CLASS_PALADIN&&dx*dx+dy*dy<10000.0f&&std::abs(p->GetPositionZ()-62.54f)<12.0f;
  unsigned stage=near?Stage(p):0;
  if(!stage){if(it!=states.end()){Clear(p,it->second);states.erase(it);}return;}
  State& s=states[p->GetGUID()];
  if(s.phase!=p->GetPhaseMask()){Clear(p,s);s.phase=p->GetPhaseMask();s.poll=0;s.walkPoll=0;s.outward=false;}
  if(s.walkPoll<=diff){
   s.walkPoll=12000;s.outward=!s.outward;
   for(auto const& w:walks){
    Creature* c=Find(p,s.actors[w.slot]);if(!c||c->IsInCombat()||!c->IsAlive())continue;
    auto const& a=slots[w.slot].pos;
    float x=s.outward?w.x:a.x,y=s.outward?w.y:a.y,z=s.outward?w.z:a.z;
    float floor=p->GetMap()->GetHeight(p->GetPhaseMask(),x,y,z+2.f,true,5.f);
    if(!std::isfinite(floor)||std::abs(floor-z)>1.5f)continue;
    PathGenerator path(c);
    if(!path.CalculatePath(x,y,floor,false)||path.GetPathType()!=PATHFIND_NORMAL||path.getPathLength()>12.f)continue;
    c->GetMotionMaster()->MovePoint(1,x,y,floor,FORCED_MOVEMENT_WALK,0.f,a.o,true,false);
   }
  }else s.walkPoll-=diff;
  if(s.poll>diff){s.poll-=diff;return;}s.poll=2000;++s.beat;
  for(unsigned i=0;i<Count;++i){if(slots[i].pos.entry!=9601211||(s.beat+i)%3==0)continue;
   bool walking=false;for(auto const& w:walks)if(w.slot==i)walking=true;
   if(walking)continue;
   if(Creature* c=Find(p,s.actors[i]))if(!c->IsInCombat()&&!c->isMoving())c->HandleEmoteCommand(EMOTE_ONESHOT_ATTACK1H);}
  for(unsigned i=0;i<Count;++i){auto const& slot=slots[i];
   if(slot.stage>stage || !Present(p,slot.pos.entry) || !SlotWanted(p,i)){Remove(p,s.actors[i]);continue;}
   if(Find(p,s.actors[i]))continue;
   s.actors[i].Clear();auto const& a=slot.pos;
   float floor=p->GetMap()->GetHeight(p->GetPhaseMask(),a.x,a.y,a.z+2.0f,true,5.0f);
   if(!std::isfinite(floor)||std::abs(floor-a.z)>1.5f)continue;
   if(i>=5){
    PathGenerator path(p);
    if(!path.CalculatePath(a.x,a.y,floor,false)||path.GetPathType()!=PATHFIND_NORMAL||path.getPathLength()>140.f)continue;
   }
   if(Creature* c=p->SummonCreature(a.entry,a.x,a.y,floor,a.o,TEMPSUMMON_MANUAL_DESPAWN,0,nullptr,true)){
    s.actors[i]=c->GetGUID();
    // Native stock emotes: work on stationary labourers, ready stance on stationary guards.
    bool walking=false;for(auto const& w:walks)if(w.slot==i)walking=true;
    if(!walking&&a.entry==9601212)c->SetUInt32Value(UNIT_NPC_EMOTESTATE,45);
   }
  }
 }
 void OnPlayerBeforeLogout(Player* p) override {Cleanup(p);}
 bool OnPlayerBeforeTeleport(Player* p,uint32,float,float,float,float,uint32,Unit*) override {Cleanup(p);return true;}
};
}
void AddSC_ashes_hq(){new AshesHQ();}
