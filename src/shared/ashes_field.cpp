// Ashes of Lordaeron 2.7: quest-driven personal actors, exploration credit and gossip-started scenes.
// Data is generated from the campaign content source into ashes_field_data.h.
#include "ScriptMgr.h"
#include "Player.h"
#include "Creature.h"
#include "ScriptedGossip.h"
#include "ObjectAccessor.h"
#include "TemporarySummon.h"
#include "Map.h"
#include "PersonalActors.h"
#include "ScriptedCreature.h"
#include <array>
#include <cmath>
#include <map>
#include <list>
#include <set>
#include <mutex>
#include <string>
#include <vector>
namespace
{
using namespace Ashes::PersonalActors;
// anchor==0: fixed position (map,x,y,z,o) instead of a place relative to an anchor NPC.
struct FieldActor { uint32 entry, anchor; float dist, angle; uint32 needRewarded, untilRewarded, needTaken, healthPct, stand, map; float x, y, z, o; uint32 weapon, hideWhileTaken; };
// A permanent world spawn of `entry` that this player no longer sees once the story has moved it.
struct StaticHide { uint32 entry, needRewarded, untilRewarded, needTaken; };
struct HealTarget { uint32 entry, quest, credit; };
struct ExplorePoint { uint32 quest, credit, map; float x, y, z, radius; };
struct SceneLine { int32 speaker; uint32 delay; uint32 emote; char const* text; };
struct SceneDef { uint32 quest, credit, host; char const* option; std::vector<uint32> cast; std::vector<SceneLine> lines; uint32 after; };
#include "ashes_field_data.h"

bool Taken(Player* p,uint32 q){auto s=p->GetQuestStatus(q);return s==QUEST_STATUS_INCOMPLETE||s==QUEST_STATUS_COMPLETE;}
bool Wanted(Player* p,FieldActor const& f)
{
    if(f.needRewarded && !p->GetQuestRewardStatus(f.needRewarded))return false;
    if(f.untilRewarded && p->GetQuestRewardStatus(f.untilRewarded))return false;
    if(f.needTaken && !Taken(p,f.needTaken))return false;
    if(f.hideWhileTaken && Taken(p,f.hideWhileTaken))return false;
    return true;
}
bool Hidden(Player* p,StaticHide const& h)
{
    if(!h.entry)return false;
    if(h.needRewarded && !p->GetQuestRewardStatus(h.needRewarded))return false;
    if(h.untilRewarded && p->GetQuestRewardStatus(h.untilRewarded))return false;
    if(h.needTaken && !Taken(p,h.needTaken))return false;
    return true;
}
struct PlayerState
{
    std::array<ObjectGuid,std::size(Actors)> actors{};
    std::set<ObjectGuid> hidden;   // permanent spawns already removed from this client
    uint32 poll=0, phase=0;
    // scene
    int32 scene=-1; uint32 next=0, remaining=0;
};
std::map<ObjectGuid,PlayerState> states;
std::mutex guard;

Creature* ActorFor(Player* p,PlayerState& s,uint32 entry)
{
    for(std::size_t i=0;i<std::size(Actors);++i)
        if(Actors[i].entry==entry)if(Creature* c=Find(p,s.actors[i]))return c;
    // A permanent world NPC may also take part in a scene.
    if(Creature* c=p->FindNearestCreature(entry,25.0f,true))
        if(!c->ToTempSummon())return c;
    return nullptr;
}
void ClearAll(Player* p,PlayerState& s){for(auto& g:s.actors)Remove(p,g);s.scene=-1;s.hidden.clear();}
bool Place(Player* p,Creature* anchor,FieldActor const& f,Position& out)
{
    static float const tries[]={0.f,0.6f,-0.6f,1.2f,-1.2f};
    for(float t:tries)
    {
        float o=anchor->GetOrientation()+f.angle+t;
        float x=anchor->GetPositionX()+f.dist*std::cos(o), y=anchor->GetPositionY()+f.dist*std::sin(o);
        float z=anchor->GetMap()->GetHeight(p->GetPhaseMask(),x,y,anchor->GetPositionZ()+2.0f,true,5.0f);
        if(!std::isfinite(z) || std::abs(z-anchor->GetPositionZ())>1.5f)continue;
        if(!anchor->IsWithinLOS(x,y,z+1.0f))continue;
        out.Relocate(x,y,z,std::atan2(anchor->GetPositionY()-y,anchor->GetPositionX()-x));
        return true;
    }
    return false;
}
void UpdateActors(Player* p,PlayerState& s)
{
    for(std::size_t i=0;i<std::size(Actors);++i)
    {
        FieldActor const& f=Actors[i];
        Position pos;bool want;
        Creature* anchor=nullptr;
        if(f.anchor){anchor=p->FindNearestCreature(f.anchor,60.0f,true);want=anchor && Wanted(p,f) && !anchor->IsInCombat();}
        else{
            float dx=p->GetPositionX()-f.x, dy=p->GetPositionY()-f.y;
            want=p->GetMapId()==f.map && dx*dx+dy*dy<=60.0f*60.0f && std::abs(p->GetPositionZ()-f.z)<8.0f && Wanted(p,f);
        }
        Creature* have=Find(p,s.actors[i]);
        if(!want){if(have || s.actors[i])Remove(p,s.actors[i]);continue;}
        if(have)continue;
        s.actors[i].Clear();
        if(f.anchor){if(!Place(p,anchor,f,pos))continue;}
        else{
            float z=p->GetMap()->GetHeight(p->GetPhaseMask(),f.x,f.y,f.z+2.0f,true,5.0f);
            if(!std::isfinite(z) || std::abs(z-f.z)>1.5f)z=f.z;
            pos.Relocate(f.x,f.y,z,f.o);
        }
        if(Creature* c=p->SummonCreature(f.entry,pos.GetPositionX(),pos.GetPositionY(),pos.GetPositionZ(),pos.GetOrientation(),TEMPSUMMON_MANUAL_DESPAWN,0,nullptr,true))
        {
            s.actors[i]=c->GetGUID();
            if(f.healthPct && f.healthPct<100)c->SetHealth(std::max<uint32>(1,c->GetMaxHealth()*f.healthPct/100));
            if(f.stand)c->SetStandState(f.stand);
            if(f.weapon)c->SetUInt32Value(UNIT_VIRTUAL_ITEM_SLOT_ID,f.weapon);
        }
    }
}
// The core has no per-player visibility hook, so a moved permanent spawn is destroyed on this client only.
// The server keeps it in the client's visible set, so it is not re-sent until the player leaves visibility
// range; when it is sent again it is destroyed again on the next poll.
void UpdateHides(Player* p,PlayerState& s)
{
    std::set<ObjectGuid> seen;
    for(auto const& h:Hides)
    {
        if(!Hidden(p,h))continue;
        std::list<Creature*> found;p->GetCreatureListWithEntryInGrid(found,h.entry,150.0f);
        for(Creature* c:found)
        {
            if(c->ToTempSummon())continue;   // our own personal actors are never hidden
            if(!p->HaveAtClient(c))continue;
            seen.insert(c->GetGUID());
            if(s.hidden.insert(c->GetGUID()).second)c->DestroyForPlayer(p);
        }
    }
    for(auto it=s.hidden.begin();it!=s.hidden.end();)
        if(!seen.count(*it))it=s.hidden.erase(it);else ++it;
}
void UpdateExplore(Player* p)
{
    for(auto const& e:Explores)
    {
        if(p->GetQuestStatus(e.quest)!=QUEST_STATUS_INCOMPLETE || p->GetMapId()!=e.map)continue;
        if(p->GetReqKillOrCastCurrentCount(e.quest,e.credit))continue;
        float dx=p->GetPositionX()-e.x, dy=p->GetPositionY()-e.y, dz=p->GetPositionZ()-e.z;
        if(dx*dx+dy*dy<=e.radius*e.radius && std::abs(dz)<20.0f)p->KilledMonsterCredit(e.credit);
    }
}
Creature* Speaker(Player* p,PlayerState& s,SceneDef const& d,int32 who)
{
    if(who==0)return p->FindNearestCreature(d.host,30.0f,true);
    if(who>0 && std::size_t(who)<=d.cast.size())return ActorFor(p,s,d.cast[who-1]);
    return nullptr;
}
bool SceneReady(Player* p,PlayerState& s,SceneDef const& d)
{
    if(p->GetQuestStatus(d.quest)!=QUEST_STATUS_INCOMPLETE || p->GetReqKillOrCastCurrentCount(d.quest,d.credit) || p->IsInCombat())return false;
    if(d.after && !p->GetReqKillOrCastCurrentCount(d.quest,d.after))return false;
    Creature* host=p->FindNearestCreature(d.host,12.0f,true);
    if(!host || !p->IsWithinLOSInMap(host))return false;
    for(uint32 e:d.cast)if(!ActorFor(p,s,e))return false;
    return true;
}
void UpdateScene(Player* p,PlayerState& s,uint32 diff)
{
    if(s.scene<0)return;
    SceneDef const& d=Scenes[s.scene];
    if(!SceneReady(p,s,d)){s.scene=-1;return;}
    if(s.remaining>diff){s.remaining-=diff;return;}
    if(s.next>=d.lines.size()){p->KilledMonsterCredit(d.credit);s.scene=-1;return;}
    SceneLine const& l=d.lines[s.next++];
    if(l.speaker<0){if(l.emote)p->HandleEmoteCommand(l.emote);}
    else if(Creature* c=Speaker(p,s,d,l.speaker))
    {
        if(l.text && *l.text)
        {
            std::string t=l.text;
            for(std::size_t n=t.find("$n");n!=std::string::npos;n=t.find("$n",n+p->GetName().size()))t.replace(n,2,p->GetName());
            c->Say(t,LANG_UNIVERSAL);
        }
        if(l.emote)c->HandleEmoteCommand(l.emote);
    }
    s.remaining=l.delay;
}
class ashes_field_player : public PlayerScript
{
public:
    ashes_field_player():PlayerScript("ashes_field_player"){}
    void OnPlayerUpdate(Player* p,uint32 diff) override
    {
        if(!p->IsInWorld())return;
        std::lock_guard<std::mutex> l(guard);
        PlayerState& s=states[p->GetGUID()];
        if(s.phase!=p->GetPhaseMask()){ClearAll(p,s);s.phase=p->GetPhaseMask();s.poll=0;}
        UpdateScene(p,s,diff);
        if(s.poll>diff){s.poll-=diff;return;}
        s.poll=1000;
        if(!p->IsAlive()){ClearAll(p,s);return;}
        UpdateHides(p,s);UpdateActors(p,s);UpdateExplore(p);
    }
    void OnPlayerBeforeLogout(Player* p) override
    {
        std::lock_guard<std::mutex> l(guard);auto it=states.find(p->GetGUID());
        if(it!=states.end()){ClearAll(p,it->second);states.erase(it);}
    }
    bool OnPlayerBeforeTeleport(Player* p,uint32,float,float,float,float,uint32,Unit*) override
    {
        std::lock_guard<std::mutex> l(guard);auto it=states.find(p->GetGUID());
        if(it!=states.end()){ClearAll(p,it->second);states.erase(it);}
        return true;
    }
};
class ashes_scene_host : public CreatureScript
{
public:
    ashes_scene_host():CreatureScript("ashes_scene_host"){}
    bool OnGossipHello(Player* p,Creature* c) override
    {
        // Native menu first (quests, greeting, trainer/vendor options), then the scene option.
        p->PrepareGossipMenu(c,c->GetCreatureTemplate()->GossipMenuId,true);
        std::lock_guard<std::mutex> l(guard);PlayerState& s=states[p->GetGUID()];
        for(std::size_t i=0;i<std::size(Scenes);++i)
            if(Scenes[i].host==c->GetEntry() && s.scene<0 && SceneReady(p,s,Scenes[i]))
                AddGossipItemFor(p,GOSSIP_ICON_CHAT,Scenes[i].option,GOSSIP_SENDER_MAIN,GOSSIP_ACTION_INFO_DEF+uint32(i));
        p->SendPreparedGossip(c);
        return true;
    }
    bool OnGossipSelect(Player* p,Creature* c,uint32 sender,uint32 action) override
    {
        // Options that are not ours (trainer, vendor, native gossip) go back to the core.
        if(sender!=GOSSIP_SENDER_MAIN || action<GOSSIP_ACTION_INFO_DEF || action-GOSSIP_ACTION_INFO_DEF>=std::size(Scenes))return false;
        CloseGossipMenuFor(p);
        std::size_t i=action-GOSSIP_ACTION_INFO_DEF;
        if(Scenes[i].host!=c->GetEntry())return true;
        std::lock_guard<std::mutex> l(guard);PlayerState& s=states[p->GetGUID()];
        if(s.scene>=0 || !SceneReady(p,s,Scenes[i]))return true;
        s.scene=int32(i);s.next=0;s.remaining=500;
        return true;
    }
};
}
namespace {
class ashes_heal_target : public CreatureScript
{
public:
    ashes_heal_target():CreatureScript("ashes_heal_target"){}
    struct AI : ScriptedAI
    {
        AI(Creature* c):ScriptedAI(c){}
        bool done=false;
        void HealReceived(Unit* healer,uint32& amount) override
        {
            Player* p=healer?healer->ToPlayer():nullptr;
            if(done || !p || !amount)return;
            TempSummon* ts=me->ToTempSummon();
            if(!ts || ts->GetSummonerGUID()!=p->GetGUID())return;
            for(auto const& h:Heals)
                if(h.entry==me->GetEntry() && p->GetQuestStatus(h.quest)==QUEST_STATUS_INCOMPLETE)
                {
                    done=true;p->KilledMonsterCredit(h.credit);
                    if(me->getStandState()!=UNIT_STAND_STATE_STAND)me->SetStandState(UNIT_STAND_STATE_STAND);
                    break;
                }
        }
        void UpdateAI(uint32) override {}
    };
    CreatureAI* GetAI(Creature* c) const override {return new AI(c);}
};
}
void AddSC_ashes_field(){new ashes_field_player();new ashes_scene_host();new ashes_heal_target();}
