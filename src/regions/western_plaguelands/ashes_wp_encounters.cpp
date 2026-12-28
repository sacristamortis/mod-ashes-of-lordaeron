// Western Plaguelands regional staging source. Central owns loader registration and native tests.
#include "ScriptMgr.h"
#include "Player.h"
#include "Creature.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "ObjectAccessor.h"
#include "TemporarySummon.h"
#include "SpellInfo.h"
#include "MotionMaster.h"
#include "GameObject.h"
#include "../../shared/PersonalActors.h"
#include <algorithm>
#include <iterator>
#include <map>
#include <mutex>
#include <cmath>

namespace
{
using namespace Ashes::PersonalActors;
struct Encounter { uint32 quest, prior, extra, entry, min, classMask, zone, area; ActorPosition anchor,destination; bool heal,escort; char const* opening; char const* choices[2]; char const* responses[2]; char const* last; char const* confirm; char const* mid; uint32 guest,guestPrereq; char const* guestResponses[2]; char const* jointReply; };
#include "wp_encounters_data.h"
struct State { Encounter const* encounter=nullptr; ObjectGuid actor,guest; uint32 stage=0, startHealth=0, retry=0, jointElapsed=0, choice=0; bool received=false, hit=false, rejected=false, midSpoken=false; };
std::map<ObjectGuid,State> active;
std::mutex stateLock;
// Regional inspections use stock gameobjects without clicking, modifying, or spawning them.
struct Inspection { uint32 quest,prior,entry,min,go,spawn; ActorPosition position; };
#include "wp_inspections_data.h"
struct InspectionState { uint32 entry=0,elapsed=0; };
std::map<ObjectGuid,InspectionState> inspections;
std::mutex inspectionLock;
void ClearInspection(Player* p)
{
    std::lock_guard<std::mutex> l(inspectionLock); inspections.erase(p->GetGUID());
}
void Inspect(Player* p,uint32 diff)
{
    // Never use a coordinate alone as proof. Exact existing spawn identity, alive eligible
    // player, normal phase, floor, LOS and a sustained close inspection must all agree.
    Inspection const* found=nullptr;
    if(p->IsInWorld() && p->IsAlive() && p->GetMapId()==0 && p->GetZoneId()==28 &&
       p->getRace(true)==RACE_UNDEAD_PLAYER && (p->GetPhaseMask()&1) &&
       !p->IsInCombat() && !p->IsMounted() && !p->IsFlying() && !p->IsInWater())
    {
        for(Inspection const& e:Inspections)
        {
            if(!Near(p,e.position,10.0f) || p->GetLevel()<e.min ||
               p->GetQuestStatus(e.quest)!=QUEST_STATUS_INCOMPLETE || !p->GetQuestRewardStatus(e.prior) ||
               p->GetReqKillOrCastCurrentCount(e.quest,static_cast<int32>(e.entry)))continue;
            GameObject* go=p->FindNearestGameObject(e.go,12.0f,true);
            if(go && go->GetSpawnId()==e.spawn && p->IsWithinDistInMap(go,10.0f) && p->IsWithinLOSInMap(go))
            {found=&e;break;}
        }
    }
    bool credit=false;
    {
        std::lock_guard<std::mutex> l(inspectionLock);
        if(!found){inspections.erase(p->GetGUID());return;}
        InspectionState& s=inspections[p->GetGUID()];
        if(s.entry!=found->entry){s.entry=found->entry;s.elapsed=0;}
        s.elapsed+=std::min<uint32>(diff,250); // a stalled or initial large tick cannot complete it
        if(s.elapsed>=3000){inspections.erase(p->GetGUID());credit=true;}
    }
    // Direct credit outside the state lock; quest log retains each distinct site separately.
    if(credit)p->KilledMonsterCredit(found->entry);
}
constexpr uint32 First=GOSSIP_ACTION_INFO_DEF+30, Second=First+1, Confirm=First+2;

bool Ready(Player* p, Encounter const& e)
{
    return p->IsInWorld() && p->IsAlive() && p->getRace(true)==RACE_UNDEAD_PLAYER &&
        (!e.classMask || p->getClass()==CLASS_PALADIN) && p->GetLevel()>=e.min &&
        p->GetQuestStatus(e.quest)==QUEST_STATUS_INCOMPLETE && p->GetQuestRewardStatus(e.prior) && (!e.extra || p->GetQuestRewardStatus(e.extra)) && (!e.guestPrereq || p->GetQuestRewardStatus(e.guestPrereq)) &&
        !p->GetReqKillOrCastCurrentCount(e.quest,static_cast<int32>(e.entry));
}
bool InRegion(Player* p,Encounter const& e)
{
    return p->GetMapId()==0 && p->GetZoneId()==e.zone && p->GetAreaId()==e.area &&
        (p->GetPhaseMask()&1) && !p->IsMounted() && !p->IsFlying() && !p->IsInWater();
}
bool AtSite(Player* p,Encounter const& e)
{
    return InRegion(p,e) && !p->IsInCombat() && Near(p,e.anchor,12.0f);
}
bool AtDestination(Player* p,Creature* c,Encounter const& e)
{
    float dx=c->GetPositionX()-e.destination.x,dy=c->GetPositionY()-e.destination.y,dz=c->GetPositionZ()-e.destination.z;
    float const radius=e.guest?8.0f:12.0f;
    return Near(p,e.destination,radius) && dx*dx+dy*dy+dz*dz<=radius*radius && std::abs(dz)<3.0f &&
        p->IsWithinDistInMap(c,8.0f) && p->IsWithinLOSInMap(c) && !p->IsInCombat();
}
bool EscortValid(Player* p,Creature* c,State const& s)
{
    Encounter const& e=*s.encounter;float dx=p->GetPositionX()-e.anchor.x,dy=p->GetPositionY()-e.anchor.y;
    return s.actor==c->GetGUID() && c->GetEntry()==e.entry && Ready(p,e) && InRegion(p,e) && dx*dx+dy*dy<=(e.guest?35.0f*35.0f:130.0f*130.0f) && p->IsWithinDistInMap(c,25.0f);
}
bool MaySpawn(Player* p,Encounter const& e)
{
    // Use a real player's current position near the verified staffed endpoint, never a guessed static coordinate.
    // Leave the original NPC's position clear. Central must verify terrain, clipping, phase and reachability in game.
    float dx=p->GetPositionX()-e.anchor.x, dy=p->GetPositionY()-e.anchor.y;
    return dx*dx+dy*dy>=9.0f && (!e.guest || !Near(p,e.destination,8.0f));
}
void Clear(Player* p,State& s) { Remove(p,s.guest); Remove(p,s.actor); s=State{}; }
void Cleanup(Player* p)
{
    std::lock_guard<std::mutex> l(stateLock);
    auto i=active.find(p->GetGUID());if(i!=active.end()){Clear(p,i->second);active.erase(i);}
}
bool ValidActor(Player* p,Creature* c,State const& s,float range)
{
    return s.encounter && s.actor==c->GetGUID() && c->GetEntry()==s.encounter->entry &&
        Ready(p,*s.encounter) && AtSite(p,*s.encounter) && p->IsWithinDistInMap(c,range) && p->IsWithinLOSInMap(c);
}
bool GuestValid(Player* p,State const& s)
{
    Creature* guest=Find(p,s.guest);
    return guest && guest->GetEntry()==s.encounter->guest && p->IsWithinDistInMap(guest,8.0f) && p->IsWithinLOSInMap(guest);
}
void Credit(Player* p, Creature* c, State& s)
{
    // Direct player credit from pinned PlayerQuest.cpp, never group RewardPlayerAndGroupAtEvent.
    if (s.encounter->escort ? (!EscortValid(p,c,s) || !AtDestination(p,c,*s.encounter)) : !ValidActor(p,c,s,12.0f))return;
    if(s.encounter->guest && (s.stage!=4 || s.jointElapsed<4000 || !GuestValid(p,s)))return;
    c->Say(s.encounter->last,LANG_UNIVERSAL);
    p->KilledMonsterCredit(s.encounter->entry);
    // No repeat credit, even if an external quest hook leaves status incomplete.
    s.stage=3;
}
void Tick(Player* p,uint32 diff)
{
    // The global hook returns before scanning quest states for every unrelated region.
    if(!p->IsInWorld() || p->GetMapId()!=0 || (p->GetAreaId()!=152 && p->GetAreaId()!=197)) { Cleanup(p);return; }
    std::lock_guard<std::mutex> l(stateLock);
    auto it=active.find(p->GetGUID());
    if(it!=active.end())
    {
        State& s=it->second;
        if(!s.encounter)
        {
            if(s.retry>diff){s.retry-=diff;return;}active.erase(it);
        }
        else
        {
            Creature* c=Find(p,s.actor);
            bool following=s.encounter->escort && (s.stage==2 || s.stage==4);
            if(!c || s.stage==3 || (following ? !EscortValid(p,c,s) : !ValidActor(p,c,s,12.0f)))
            {Clear(p,s);s.retry=1500;return;}
            if(following)
            {
                // No combat invulnerability for the player, no teleport, no simulated kill or protection credit.
                // The scout must physically arrive. Losing the scout, leaving the corridor or teleporting resets.
                if(s.stage==2 && !s.midSpoken && *s.encounter->mid)
                {
                    float dx=c->GetPositionX()-s.encounter->anchor.x,dy=c->GetPositionY()-s.encounter->anchor.y;
                    if(dx*dx+dy*dy>=400.0f){c->Say(s.encounter->mid,LANG_UNIVERSAL);s.midSpoken=true;}
                }
                if(s.encounter->guest)
                {
                    if(s.stage==2 && AtDestination(p,c,*s.encounter))
                    {
                        // Both the scout and player have walked to the existing staffed site.
                        // Spawn guest only at the player's verified standing point, clear of the
                        // original NPC and scout. No fabricated static position or teleport.
                        auto const& d=s.encounter->destination;
                        float dx=p->GetPositionX()-d.x,dy=p->GetPositionY()-d.y;
                        if(dx*dx+dy*dy<9.0f || p->IsWithinDistInMap(c,1.5f))return;
                        ActorPosition pos{s.encounter->guest,p->GetPositionX(),p->GetPositionY(),p->GetPositionZ(),p->GetOrientation()};
                        Creature* guest=Spawn(p,pos,90000);
                        if(!guest){Clear(p,s);s.retry=1500;return;}
                        s.guest=guest->GetGUID();s.stage=4;s.jointElapsed=0;
                        guest->Say(s.encounter->guestResponses[s.choice],LANG_UNIVERSAL);
                    }
                    else if(s.stage==4)
                    {
                        if(!AtDestination(p,c,*s.encounter) || !GuestValid(p,s)){Clear(p,s);s.retry=1500;return;}
                        uint32 previous=s.jointElapsed;s.jointElapsed+=std::min<uint32>(diff,250);
                        if(previous<2000 && s.jointElapsed>=2000)c->Say(s.encounter->jointReply,LANG_UNIVERSAL);
                        if(s.jointElapsed>=4000)Credit(p,c,s);
                    }
                }
                else if(AtDestination(p,c,*s.encounter))Credit(p,c,s);
                return;
            }
            if(s.encounter->heal && (s.received || s.hit || s.rejected || c->GetHealth()!=s.startHealth))
            {
                // Match one effective owner heal and one allowlisted owner spell hit in the
                // same update interval; never combine an expired hit with a later heal.
                if(s.received && s.hit && !s.rejected && c->GetHealth()>s.startHealth) {Credit(p,c,s);return;}
                s.received=false;s.hit=false;s.rejected=false;c->SetHealth(s.startHealth);
            }
            return;
        }
    }
    for(Encounter const& e:Encounters)
    {
        if(!AtSite(p,e) || !Ready(p,e) || !MaySpawn(p,e))continue;
        ActorPosition pos{e.entry,p->GetPositionX(),p->GetPositionY(),p->GetPositionZ(),p->GetOrientation()};
        if(Creature* c=Spawn(p,pos,90000))
        {
            State s;s.encounter=&e;s.actor=c->GetGUID();
            if(e.heal){s.startHealth=std::max<uint32>(1,c->GetMaxHealth()/2);c->SetHealth(s.startHealth);}
            c->Say(e.opening,LANG_UNIVERSAL);active.emplace(p->GetGUID(),s);
        }
        else {State s;s.retry=1500;active.emplace(p->GetGUID(),s);}
        return; // At most one private actor per player; different overlapping quests are served in declaration order.
    }
}
class ashes_wp_player : public PlayerScript
{
public:
    ashes_wp_player():PlayerScript("ashes_wp_player"){}
    void OnPlayerUpdate(Player* p,uint32 diff) override {Inspect(p,diff);Tick(p,diff);}
    void OnPlayerBeforeLogout(Player* p) override {ClearInspection(p);Cleanup(p);}
    bool OnPlayerBeforeTeleport(Player* p,uint32,float,float,float,float,uint32,Unit*) override {ClearInspection(p);Cleanup(p);return true;}
};
class ashes_wp_personal_actor : public CreatureScript
{
public:
    ashes_wp_personal_actor():CreatureScript("ashes_wp_personal_actor"){}
    bool OnGossipHello(Player* p,Creature* c) override
    {
        CloseGossipMenuFor(p);std::lock_guard<std::mutex> l(stateLock);
        auto it=active.find(p->GetGUID());if(it==active.end() || !ValidActor(p,c,it->second,5.0f))return true;
        State& s=it->second;if(s.encounter->heal || s.stage>=2) {
            SendGossipMenuFor(p,p->GetGossipTextId(c),c->GetGUID());return true;
        }
        if(s.stage==0){AddGossipItemFor(p,GOSSIP_ICON_CHAT,s.encounter->choices[0],GOSSIP_SENDER_MAIN,First);AddGossipItemFor(p,GOSSIP_ICON_CHAT,s.encounter->choices[1],GOSSIP_SENDER_MAIN,Second);}
        else if(s.stage==1)AddGossipItemFor(p,GOSSIP_ICON_CHAT,s.encounter->confirm,GOSSIP_SENDER_MAIN,Confirm);
        SendGossipMenuFor(p,p->GetGossipTextId(c),c->GetGUID());return true;
    }
    bool OnGossipSelect(Player* p,Creature* c,uint32 sender,uint32 action) override
    {
        CloseGossipMenuFor(p);std::lock_guard<std::mutex> l(stateLock);
        auto it=active.find(p->GetGUID());if(it==active.end() || sender!=GOSSIP_SENDER_MAIN || !ValidActor(p,c,it->second,5.0f))return true;
        State& s=it->second;if(s.encounter->heal || s.stage==3)return true;
        if(s.stage==0 && (action==First || action==Second))
        {s.choice=action==Second;c->Say(s.encounter->responses[s.choice],LANG_UNIVERSAL);s.stage=1;AddGossipItemFor(p,GOSSIP_ICON_CHAT,s.encounter->confirm,GOSSIP_SENDER_MAIN,Confirm);SendGossipMenuFor(p,p->GetGossipTextId(c),c->GetGUID());}
        else if(s.stage==1 && action==Confirm)
        {
            if(s.encounter->escort){s.stage=2;c->GetMotionMaster()->MoveFollow(p,2.0f,3.14159265f);c->Say(s.encounter->guest?"I will come with you. If we are separated, meet me by Garush.":"I will keep close. If we are separated, meet me back at the house.",LANG_UNIVERSAL);}
            else Credit(p,c,s);
        }
        return true;
    }
    struct AI : ScriptedAI
    {
        explicit AI(Creature* c):ScriptedAI(c){}
        void HealReceived(Unit* caster,uint32& amount) override
        {
            if(me->GetEntry()!=9600703)return;
            Player* p=caster?caster->ToPlayer():nullptr;std::lock_guard<std::mutex> l(stateLock);
            auto it=p?active.find(p->GetGUID()):active.end();
            if(it==active.end() || !ValidActor(p,me,it->second,12.0f) || it->second.stage==3){amount=0;return;}
            State& s=it->second;if(amount && me->GetHealth()<me->GetMaxHealth()){if(s.received)s.rejected=true;s.received=true;}
        }
        void SpellHit(Unit* caster,SpellInfo const* spell) override
        {
            if(me->GetEntry()!=9600703 || !caster || !spell)return;
            Player* p=caster->ToPlayer();if(!p)return;
            std::lock_guard<std::mutex> l(stateLock);auto it=active.find(p->GetGUID());
            if(it!=active.end() && ValidActor(p,me,it->second,12.0f) && it->second.stage!=3)
            {
                State& s=it->second;
                if(std::find(std::begin(HealSpells),std::end(HealSpells),spell->Id)==std::end(HealSpells) || s.hit)s.rejected=true;
                else s.hit=true;
            }
        }
    };
    CreatureAI* GetAI(Creature* c) const override {return new AI(c);}
};
}
void AddSC_ashes_western_plaguelands() {new ashes_wp_player();new ashes_wp_personal_actor();}
