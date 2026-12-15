// AL-0.4 regional candidate; existing sites, personal transient actors, direct player credit.
#include "ScriptMgr.h"
#include "Player.h"
#include "Creature.h"
#include "GameObject.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "ScriptedGossip.h"
#include "../../shared/PersonalActors.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <map>
#include <iterator>
#include <mutex>
namespace {
using namespace Ashes::PersonalActors;
enum class Mode { Observe, Companion, Heal };
struct Site { uint32 quest,entry,anchor,zone,min; float x,y,z; Mode mode; char const* first; char const* second; char const* question; char const* confirm; };
#include "ashes_alterac_sites.h"
struct State { ObjectGuid actor; uint32 entry=0, step=0, delay=0, poll=0, age=0, initialHealth=0, observedHealth=0, offered=0; bool healPending=false; };
std::map<ObjectGuid,State> active;
std::mutex guard;
bool Base(Player* p) { return p->IsInWorld() && p->IsAlive() && p->GetMapId()==0 && p->getRace(true)==RACE_UNDEAD_PLAYER && (p->GetPhaseMask()&1u) && !p->IsInCombat() && !p->IsMounted() && !p->IsInFlight() && !p->GetVehicle(); }
bool Ready(Player* p, Site const& s) {
    return Base(p) && p->GetLevel()>=s.min && (s.mode!=Mode::Heal || p->getClass()==CLASS_PALADIN) && p->GetQuestStatus(s.quest)==QUEST_STATUS_INCOMPLETE && !p->GetReqKillOrCastCurrentCount(s.quest,s.entry);
}
bool AtSite(Player* p,Site const& s) {
    float dx=p->GetPositionX()-s.x,dy=p->GetPositionY()-s.y,dz=p->GetPositionZ()-s.z;
    if (s.mode==Mode::Heal) {
        // Actual open ground chosen by the player, not a guessed static floor coordinate.
        if (dx*dx+dy*dy<36.f || dx*dx+dy*dy>225.f || std::abs(dz)>3.f) return false;
        Creature* anchor=p->FindNearestCreature(s.anchor,20.f,true);
        return anchor && (anchor->GetPhaseMask()&p->GetPhaseMask()) && p->IsWithinLOSInMap(anchor);
    }
    if(dx*dx+dy*dy+dz*dz>64.f || std::abs(dz)>3.f) return false;
    GameObject* go=p->FindNearestGameObject(s.anchor,9.f,true);
    return go && (go->GetPhaseMask()&p->GetPhaseMask()) && p->IsWithinLOSInMap(go);
}
void Reset(Player* p,State& s) { Remove(p,s.actor);s.entry=0;s.step=0;s.delay=0;s.age=0;s.initialHealth=0;s.observedHealth=0;s.offered=0;s.healPending=false; }
void Cleanup(Player* p) { std::lock_guard<std::mutex> l(guard); auto it=active.find(p->GetGUID()); if(it!=active.end()){Reset(p,it->second);active.erase(it);} }
Site const* Select(Player* p) {
    for(auto const& s:Sites) if(Ready(p,s) && AtSite(p,s)) return &s;
    return nullptr;
}
void Tick(Player* p,uint32 diff) {
    // Cheap gate before locking, no persistent record for unrelated characters.
    bool relevant=false;
    if(Base(p)) for(auto const& s:Sites) if(p->GetQuestStatus(s.quest)==QUEST_STATUS_INCOMPLETE){relevant=true;break;}
    std::lock_guard<std::mutex> l(guard);
    auto it=active.find(p->GetGUID());
    if(!relevant){if(it!=active.end()){Reset(p,it->second);active.erase(it);}return;}
    State& st=active[p->GetGUID()];
    if(st.poll>diff){st.poll-=diff;return;} st.poll=500;
    Site const* s=Select(p);
    if(!s){Reset(p,st);return;}
    if(st.entry!=s->entry){Reset(p,st);st.entry=s->entry;}
    if(s->mode==Mode::Observe){
        // Require a continuous brief inspection, not credit from a passing mount or combat.
        st.age+=500;if(st.age>=1500){p->KilledMonsterCredit(s->entry);Reset(p,st);}return;
    }
    if(st.actor && (!Find(p,st.actor) || !p->IsWithinDistInMap(Find(p,st.actor),8.f) || !p->IsWithinLOSInMap(Find(p,st.actor)))){Reset(p,st);return;}
    if(!st.actor){
        ActorPosition pos{s->entry,p->GetPositionX(),p->GetPositionY(),p->GetPositionZ(),p->GetOrientation()};
        Creature* c=Spawn(p,pos,45000);if(!c){Reset(p,st);return;}
        st.actor=c->GetGUID();st.step=0;st.delay=2000;st.age=0;
        if(s->mode==Mode::Heal){st.initialHealth=std::max<uint32>(1,c->GetMaxHealth()/4);c->SetHealth(st.initialHealth);st.observedHealth=st.initialHealth;}
        c->Say(s->first,LANG_UNIVERSAL);return;
    }
    st.age+=500;if(st.age>=40000){Reset(p,st);return;}
    if(s->mode==Mode::Heal){
        Creature* actor=Find(p,st.actor);if(!actor){Reset(p,st);return;}
        uint32 hp=actor->GetHealth();
        if(st.healPending && hp>st.initialHealth && hp>st.observedHealth){
            actor->Say(s->second,LANG_UNIVERSAL);p->KilledMonsterCredit(s->entry);Reset(p,st);return;
        }
        // A wrong spell or an earlier heal is not proof of this owner's successful Holy Light.
        st.healPending=false;st.observedHealth=hp;
        if(hp>=actor->GetMaxHealth())Reset(p,st); // A fully healed wrong-spell patient must be retryable.
    }
    // Companion credit is awarded only through explicit owner gossip.
}
class ashes_al_player : public PlayerScript {
public: ashes_al_player():PlayerScript("ashes_al_player"){}
    void OnPlayerUpdate(Player* p,uint32 diff) override {Tick(p,diff);}
    void OnPlayerBeforeLogout(Player* p) override {Cleanup(p);}
    bool OnPlayerBeforeTeleport(Player* p,uint32,float,float,float,float,uint32,Unit*) override {Cleanup(p);return true;}
};
// Only the actual personal actor, correct active quest, current site and owner may interact.
Site const* CompanionSite(Player* p,Creature* c,State const& st){
    if(!c || st.actor!=c->GetGUID() || !p->IsWithinDistInMap(c,5.f) || !p->IsWithinLOSInMap(c))return nullptr;
    for(auto const& s:Sites)if(s.mode==Mode::Companion && s.entry==st.entry && Ready(p,s) && AtSite(p,s))return &s;
    return nullptr;
}
class ashes_al_companion : public CreatureScript {
public: ashes_al_companion():CreatureScript("ashes_al_companion"){}
    bool OnGossipHello(Player* p,Creature* c) override {
        std::lock_guard<std::mutex> l(guard);
        auto it=active.find(p->GetGUID());if(it==active.end())return true;
        State& st=it->second;auto s=CompanionSite(p,c,st);if(!s || st.step>1)return true;
        st.offered=GOSSIP_ACTION_INFO_DEF+1+st.step;
        AddGossipItemFor(p,GOSSIP_ICON_CHAT,st.step==0?s->question:s->confirm,GOSSIP_SENDER_MAIN,st.offered);
        SendGossipMenuFor(p,p->GetGossipTextId(c),c->GetGUID());return true;
    }
    bool OnGossipSelect(Player* p,Creature* c,uint32 sender,uint32 action) override {
        CloseGossipMenuFor(p);
        std::lock_guard<std::mutex> l(guard);
        auto it=active.find(p->GetGUID());if(it==active.end() || sender!=GOSSIP_SENDER_MAIN)return true;
        State& st=it->second;auto s=CompanionSite(p,c,st);if(!s || st.step>1 || action!=st.offered || action!=GOSSIP_ACTION_INFO_DEF+1+st.step)return true;
        st.offered=0;
        if(st.step==0){c->Say(s->second,LANG_UNIVERSAL);st.step=1;return true;}
        p->KilledMonsterCredit(s->entry);st.step=2; // Despawn on next tick, not inside gossip callback.
        return true;
    }
};
class ashes_al_outrider : public CreatureScript {
public: ashes_al_outrider():CreatureScript("ashes_al_outrider"){}
    struct AI : ScriptedAI {
        explicit AI(Creature* c):ScriptedAI(c){}
        void SpellHit(Unit* caster,SpellInfo const* spell) override {
            if(!caster || !spell || std::find(std::begin(HealRanks),std::end(HealRanks),spell->Id)==std::end(HealRanks))return;
            Player* p=caster->ToPlayer();if(!p)return;
            std::lock_guard<std::mutex> l(guard);
            auto it=active.find(p->GetGUID()); if(it==active.end())return;
            State& st=it->second;auto site=std::find_if(std::begin(Sites),std::end(Sites),[&](Site const& x){return x.mode==Mode::Heal && x.entry==st.entry;});if(site==std::end(Sites))return;auto const& s=*site;
            if(st.entry!=s.entry || st.actor!=me->GetGUID() || !Ready(p,s) || !AtSite(p,s) || !p->IsWithinDistInMap(me,8.f) || !p->IsWithinLOSInMap(me))return;
            // Actual targeted Holy Light hit, not a self-aura, proximity or group credit.
            // Engine effect ordering and actual restored HP remain native/live acceptance gates.
            st.healPending=true;
            // No despawn inside the spell callback; next tick cleans up, TTL is a backstop.
        }
    };
    CreatureAI* GetAI(Creature* c) const override {return new AI(c);}
};
}
void AddSC_ashes_alterac() {new ashes_al_player();new ashes_al_companion();new ashes_al_outrider();}
