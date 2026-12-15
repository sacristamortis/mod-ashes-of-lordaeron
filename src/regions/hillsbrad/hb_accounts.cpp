// Hillsbrad regional encounters: persistent quest-objective gates, private field rendezvous and local healing.
// Only the audited baseline PersonalActors API is used; native compilation and live behavior remain central gates.
#include "ScriptMgr.h"
#include "Player.h"
#include "Creature.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "SpellInfo.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <iterator>
#include <mutex>
#include <string>
#include "../../shared/PersonalActors.h"

namespace
{
using namespace Ashes::PersonalActors;
struct Account {
    uint32 entry, quest, minimum, classMask;
    ActorPosition anchor;
    uint32 prior, extraPrior;
    char const* extraCallback;
    float fieldRadius;
    uint32 need1, count1, need2, count2, support;
    char const* supportLine;
    bool healing;
    char const* intro; char const* callback; char const* question; char const* answer;
};
#include "hb_accounts_data.h"
struct State {
    ObjectGuid actor, support;
    Account const* account = nullptr;
    uint32 poll = 0;
    bool spoken = false, sampled = false, firstReady = false;
    float x=0,y=0,z=0;
    ActorPosition first{};
};
std::map<ObjectGuid,State> active;
std::mutex stateLock;
constexpr uint32 Ask=GOSSIP_ACTION_INFO_DEF+1, Confirm=GOSSIP_ACTION_INFO_DEF+2;

bool BaseEligible(Player* p)
{
    return p->IsInWorld() && p->IsAlive() && p->getRace(true)==RACE_UNDEAD_PLAYER && p->GetMapId()==0 && p->GetZoneId()==267 && p->GetPhaseMask()==1 && !p->IsInCombat() && !p->IsInFlight() && !p->IsFlying() && !p->IsFalling() && !p->GetTransport() && !p->GetVehicle();
}
bool AtRendezvous(Player* p, Account const& a)
{
    if (!a.fieldRadius) return Near(p,a.anchor,12.0f);
    // Broad field marker is an audited objective-cluster reference, not a summon coordinate.
    // Spawn only on the player's actually occupied ground; zone/phase and air/combat gates are separate.
    float dx=p->GetPositionX()-a.anchor.x, dy=p->GetPositionY()-a.anchor.y;
    return dx*dx+dy*dy<=a.fieldRadius*a.fieldRadius && std::abs(p->GetPositionZ()-a.anchor.z)<=25.0f;
}
bool HasCredit(Player* p, Account const& a, uint32 entry, uint32 count)
{
    return !entry || p->GetReqKillOrCastCurrentCount(a.quest,entry)>=count;
}
bool Eligible(Player* p, Account const& a)
{
    return BaseEligible(p) && p->GetLevel()>=a.minimum && (!a.classMask || p->getClass()==CLASS_PALADIN) && p->GetQuestStatus(a.quest)==QUEST_STATUS_INCOMPLETE && !p->GetReqKillOrCastCurrentCount(a.quest,a.entry) && AtRendezvous(p,a) && HasCredit(p,a,a.need1,a.count1) && HasCredit(p,a,a.need2,a.count2);
}
void RemoveActors(Player* p, State& s)
{
    Remove(p,s.actor); Remove(p,s.support); s.spoken=false; s.sampled=false; s.firstReady=false;
}
void Reset(Player* p, State& s)
{
    RemoveActors(p,s); s.account=nullptr;
}
void Cleanup(Player* p)
{
    std::lock_guard<std::mutex> l(stateLock);
    auto it=active.find(p->GetGUID()); if(it==active.end())return;
    Reset(p,it->second); active.erase(it);
}
Account const* Candidate(Player* p)
{
    for (auto const& a:Accounts) if(Eligible(p,a))return &a;
    return nullptr;
}
bool Nearby(Player* p,Creature* c,float d)
{
    return c && p->IsWithinDistInMap(c,d) && p->IsWithinLOSInMap(c);
}
bool BothPresent(Player* p,State const& s,float d)
{
    return Nearby(p,Find(p,s.actor),d) && (!s.account->support || Nearby(p,Find(p,s.support),d));
}
void Tick(Player* p,uint32 diff)
{
    if (!BaseEligible(p)) { Cleanup(p); return; }
    std::lock_guard<std::mutex> l(stateLock);
    auto it=active.find(p->GetGUID());
    if(it!=active.end() && it->second.account && !Eligible(p,*it->second.account)) { Reset(p,it->second); active.erase(it); it=active.end(); }
    if(it==active.end()) {
        Account const* a=Candidate(p); if(!a)return;
        it=active.emplace(p->GetGUID(),State{}).first; it->second.account=a;
    }
    State& s=it->second;
    if(s.poll>diff) { s.poll-=diff; return; }
    s.poll=1000;
    if(s.actor || s.support) {
        if(BothPresent(p,s,10.0f))return;
        RemoveActors(p,s); // also handles partial expiration and loss of LOS, never leave a partner behind.
    }
    // Two stationary samples at actual occupied ground. At the hub avoid the existing NPC's station.
    if(!s.account->fieldRadius && Near(p,s.account->anchor,2.5f)) {s.sampled=false;return;}
    float x=p->GetPositionX(), y=p->GetPositionY(), z=p->GetPositionZ();
    bool still=s.sampled && std::abs(x-s.x)<0.15f && std::abs(y-s.y)<0.15f && std::abs(z-s.z)<0.1f;
    s.sampled=true; s.x=x; s.y=y; s.z=z;
    if(s.account->support && s.firstReady) {
        float dx=x-s.first.x, dy=y-s.first.y;
        if(dx*dx+dy*dy>64.0f || std::abs(z-s.first.z)>1.5f)s.firstReady=false;
    }
    if(!still)return;
    ActorPosition at{s.account->entry,x,y,z,p->GetOrientation()};
    if(s.account->support) {
        // Co-present actors require two distinct, player-occupied stationary spots. No guessed offset.
        if(!s.firstReady) {s.first={s.account->support,x,y,z,p->GetOrientation()}; s.firstReady=true; return;}
        float dx=x-s.first.x,dy=y-s.first.y;
        if(dx*dx+dy*dy<12.25f)return;
        Creature* other=Spawn(p,s.first,90000);
        if(!other) {RemoveActors(p,s); return;}
        s.support=other->GetGUID();
    }
    if(Creature* c=Spawn(p,at,90000)) {
        s.actor=c->GetGUID(); s.spoken=false;
        if(!BothPresent(p,s,10.0f)) {RemoveActors(p,s);return;}
        if(s.account->healing) {
            // Same pinned SetHealth/CountPctFromMaxHealth idiom as SmartScript; no periodic healing.
            c->SetHealth(c->CountPctFromMaxHealth(50));
            c->Say(s.account->intro,LANG_UNIVERSAL);
        }
    } else RemoveActors(p,s);
}
bool Valid(Player* p,Creature* c,State const& s,float dist=5.0f)
{
    return s.account && s.actor==c->GetGUID() && c->GetEntry()==s.account->entry && Eligible(p,*s.account) && Find(p,s.actor)==c && Nearby(p,c,dist) && (!s.account->support || Nearby(p,Find(p,s.support),10.0f));
}
void Menu(Player* p,Creature* c,State const& s)
{
    if(s.account->healing) {
        c->Say(s.account->question,LANG_UNIVERSAL);
        return;
    }
    AddGossipItemFor(p,GOSSIP_ICON_CHAT,s.spoken?(s.account->entry==9600300?"I will speak with Quinn.":s.account->entry==9600301?"I will give Erland your account.":s.account->entry==9600302?"I will report to Darthalia.":s.account->entry==9600303?"I will ask Humbert what he needs.":s.account->entry==9600304?"I will see to Humbert's work.":s.account->entry==9600305?"I shall remember your words, brother.":s.account->entry==9600306?"I will keep the blade in good repair.":s.account->entry==9600307?"I will carry the report to Humbert.":s.account->entry==9600308?"I will find Quinn and Erland.":s.account->entry==9600309?"I will make sure the carriers know.":"I will take the order to Humbert."):s.account->question,GOSSIP_SENDER_MAIN,s.spoken?Confirm:Ask);
    SendGossipMenuFor(p,p->GetGossipTextId(c),c->GetGUID());
}
void Credit(Player* p, std::map<ObjectGuid,State>::iterator it)
{
    // Objective IDs are unique to a quest; no group reward, persistent native credit prevents duplicate completion.
    p->KilledMonsterCredit(it->second.account->entry);
    Reset(p,it->second); active.erase(it);
}
class hb_player final: public PlayerScript
{
public:
    hb_player():PlayerScript("ashes_hb_player"){}
    void OnPlayerUpdate(Player* p,uint32 diff) override {Tick(p,diff);}
    void OnPlayerBeforeLogout(Player* p) override {Cleanup(p);}
    bool OnPlayerBeforeTeleport(Player* p,uint32,float,float,float,float,uint32,Unit*) override {Cleanup(p);return true;}
};
class hb_account final: public CreatureScript
{
public:
    hb_account():CreatureScript("ashes_hb_personal_account"){}
    bool OnGossipHello(Player* p,Creature* c) override {
        std::lock_guard<std::mutex> l(stateLock); auto it=active.find(p->GetGUID());
        if(it==active.end()||!Valid(p,c,it->second))return true;
        if(it->second.account->healing) {
            SendGossipMenuFor(p,p->GetGossipTextId(c),c->GetGUID());return true;
        }
        Menu(p,c,it->second);return true;
    }
    bool OnGossipSelect(Player* p,Creature* c,uint32 sender,uint32 action) override {
        CloseGossipMenuFor(p);
        std::lock_guard<std::mutex> l(stateLock);auto it=active.find(p->GetGUID());
        if(it==active.end()||sender!=GOSSIP_SENDER_MAIN||!Valid(p,c,it->second))return true;
        State& s=it->second; Account const& a=*s.account;
        if(a.healing)return true; // Gossip cannot satisfy spell objective.
        if(action==Ask&&!s.spoken) {
            c->Say(a.intro,LANG_UNIVERSAL);
            if(a.prior&&p->GetQuestRewardStatus(a.prior)) c->Say(a.callback,LANG_UNIVERSAL);
            if(a.extraPrior&&p->GetQuestRewardStatus(a.extraPrior)) c->Say(a.extraCallback,LANG_UNIVERSAL);
            if(Creature* other=Find(p,s.support))other->Say(a.supportLine,LANG_UNIVERSAL);
            c->Say(a.answer,LANG_UNIVERSAL); s.spoken=true;
            Menu(p,c,s); return true;
        }
        if(action==Confirm&&s.spoken)Credit(p,it);
        return true;
    }
    struct AI : ScriptedAI
    {
        AI(Creature* c):ScriptedAI(c){}
        void SpellHit(Unit* caster, SpellInfo const* spell) override
        {
            if(!caster || !spell || std::find(std::begin(HealSpells),std::end(HealSpells),spell->Id)==std::end(HealSpells))return;
            Player* p=caster->ToPlayer(); if(!p)return;
            std::lock_guard<std::mutex> l(stateLock);auto it=active.find(p->GetGUID());
            if(it==active.end()||!it->second.account->healing||!Valid(p,me,it->second,8.0f))return;
            me->Say(it->second.account->answer,LANG_UNIVERSAL);
            Credit(p,it);
        }
    };
    CreatureAI* GetAI(Creature* c) const override {return new AI(c);}
};
}
void AddSC_ashes_hillsbrad() {new hb_player();new hb_account();}
