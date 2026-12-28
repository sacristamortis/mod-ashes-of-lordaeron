#include "ScriptMgr.h"
#include "Player.h"
#include "Creature.h"
#include "Group.h"
#include "QuestDef.h"
#include <array>
#include <map>
#include <mutex>
#include <algorithm>
namespace {
constexpr uint32 QuestId=96133;
struct Post {uint32 entry,spawn; char const* text;};
constexpr std::array<Post,2> posts{{
 {1735,29775,"I have seen the dead come up from the hollow. Tell Dillinger I can see the approach, but not the carts once they have crossed."},
 {3523,33818,"The carts can make the farm if the road stays open. Tell the guard I will send word before the next load leaves."}
}};
struct State {unsigned next=0;uint32 elapsed=0,phase=0;};
std::map<ObjectGuid,State> active;std::mutex guard;
void Reset(Player* p){std::lock_guard<std::mutex> l(guard);active.erase(p->GetGUID());}
class AshesBridge : public PlayerScript {
public: AshesBridge():PlayerScript("ashes_bridge_player"){}
 void OnPlayerUpdate(Player* p,uint32 diff) override {
  std::lock_guard<std::mutex> l(guard);auto key=p->GetGUID();
  if(!p->IsInWorld()||!p->IsAlive()||p->GetMapId()!=0||p->GetZoneId()!=85||p->GetQuestStatus(QuestId)!=QUEST_STATUS_INCOMPLETE||!p->GetQuestRewardStatus(404)){active.erase(key);return;}
  if(p->IsInCombat()||p->IsFlying()||p->IsFalling()||p->IsMounted()||p->GetTransport()||(p->GetGroup()&&p->GetGroup()->isRaidGroup())){auto i=active.find(key);if(i!=active.end())i->second.elapsed=0;return;}
  State& s=active[key];if(s.phase!=p->GetPhaseMask()){s=State{};s.phase=p->GetPhaseMask();}
  if(s.next>=posts.size()){s=State{};s.phase=p->GetPhaseMask();}
  auto const& post=posts[s.next];Creature* c=p->FindNearestCreature(post.entry,6.0f,true);
  if(!c||c->GetSpawnId()!=post.spawn||c->IsInCombat()||!p->IsWithinDistInMap(c,5.0f)||!p->IsWithinLOSInMap(c)){s.elapsed=0;return;}
  s.elapsed+=std::min(diff,3000u);if(s.elapsed<3000)return;
  c->Say(post.text,LANG_UNIVERSAL);c->HandleEmoteCommand(EMOTE_ONESHOT_TALK);s.elapsed=0;++s.next;
  if(s.next==posts.size()){active.erase(key);p->AreaExploredOrEventHappens(QuestId);}
 }
 void OnPlayerQuestAbandon(Player* p,uint32 id) override {if(id==QuestId)Reset(p);}
 void OnPlayerQuestAccept(Player* p,Quest const* q) override {if(q&&q->GetQuestId()==QuestId)Reset(p);}
 void OnPlayerBeforeLogout(Player* p) override {Reset(p);}
 bool OnPlayerBeforeTeleport(Player* p,uint32,float,float,float,float,uint32,Unit*) override {Reset(p);return true;}
};
}
void AddSC_ashes_bridge(){new AshesBridge();}
