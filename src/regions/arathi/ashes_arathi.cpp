// AR-0.4 regional source. Native compile/link and functional acceptance remain central gates.
// Does not change any original NPC, path, gossip, quest relation or faction.
#include "ScriptMgr.h"
#include "Player.h"
#include "Creature.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "SpellInfo.h"
#include "ObjectAccessor.h"
#include "TemporarySummon.h"
#include "../../shared/PersonalActors.h"
#include <array>
#include <map>
#include <mutex>
#include <algorithm>
#include <iterator>
#include <string>
namespace {
using namespace Ashes::PersonalActors;
enum class Mode { Stock, Personal, Heal };
struct SceneDef { uint32 quest, prior, minLevel, classMask, credit; ActorPosition anchor; Mode mode; std::array<char const*,4> lines; uint32 lineCount, requiredKills, witnessEntry; };
struct DynamicRule { uint32 quest, prior, minLevel, classMask, entry; ActorPosition anchor; bool starter, ender; };
#include "ashes_arathi_data.h"
constexpr uint32 PollMs=1000, LifetimeMs=90000, LineMs=5500, StockRadius=18;
struct State { SceneDef const* def=nullptr; DynamicRule const* dynamic=nullptr; ObjectGuid actor; bool started=false, healed=false, witness=false; uint32 next=0, remaining=0, poll=0, elapsed=0, beforeHeal=0, ownerHeals=0, holyHits=0; bool otherHit=false; };
std::map<ObjectGuid,State> active;
std::mutex stateLock;
std::map<ObjectGuid,uint32> idleScan;
bool Base(Player* p) { return p->IsInWorld() && p->IsAlive() && p->GetMapId()==0 && p->GetZoneId()==45 && p->getRace(true)==RACE_UNDEAD_PLAYER; }
bool Ready(Player* p, SceneDef const& d) {
    if (!Base(p) || p->GetLevel()<d.minLevel || (d.classMask && p->getClass()!=CLASS_PALADIN) || p->GetQuestStatus(d.quest)!=QUEST_STATUS_INCOMPLETE || (d.prior && !p->GetQuestRewardStatus(d.prior))) return false;
    if (d.mode==Mode::Heal && p->GetGroup())return false;
    if (!d.requiredKills) return true;
    // Pinned Player.h / ConditionMgr.cpp: counters are zero-based quest-log objective slots.
    // Mixed field quest: ordinary kills in slot 0, private observation in slot 1.
    auto slot=p->FindQuestSlot(d.quest);
    return slot<MAX_QUEST_LOG_SIZE && p->GetQuestSlotCounter(slot,0)>=d.requiredKills && p->GetQuestSlotCounter(slot,1)==0;
}
// Near uses the audited actor's station, not an arbitrary new placement. Require the actual
// original live, visible actor too; an empty or occupied station cannot give credit.
Creature* Anchor(Player* p, SceneDef const& d) {
    if (!Near(p,d.anchor, d.mode==Mode::Stock ? float(StockRadius) : 14.0f)) return nullptr;
    Creature* c=p->FindNearestCreature(d.anchor.entry,d.mode==Mode::Stock ? 7.0f : 14.0f,true);
    if (!c || !c->IsAlive() || c->IsInCombat() || !p->IsWithinLOSInMap(c)) return nullptr;
    return c;
}
bool DynamicReady(Player* p,DynamicRule const& d) {
    if (!Base(p) || p->GetLevel()<d.minLevel || (d.classMask && p->getClass()!=CLASS_PALADIN) || (d.prior && !p->GetQuestRewardStatus(d.prior))) return false;
    auto st=p->GetQuestStatus(d.quest);
    return (d.starter && st==QUEST_STATUS_NONE && !p->GetQuestRewardStatus(d.quest)) || (d.ender && st==QUEST_STATUS_COMPLETE);
}
Creature* DynamicAnchor(Player* p,DynamicRule const& d) {
    if(!Near(p,d.anchor,14.0f))return nullptr;
    Creature* c=p->FindNearestCreature(d.anchor.entry,14.0f,true);
    return c && c->IsAlive() && !c->IsInCombat() && p->IsWithinLOSInMap(c) ? c : nullptr;
}
void Reset(Player* p, State& s) {
    // Never despawn or manipulate the original actor.
    if (s.dynamic || (s.def && s.def->mode!=Mode::Stock)) Remove(p,s.actor);
    s=State{};
}
void Cleanup(Player* p) {
    std::lock_guard<std::mutex> l(stateLock); auto it=active.find(p->GetGUID());idleScan.erase(p->GetGUID());
    if (it!=active.end()) { Reset(p,it->second); active.erase(it); }
}
void Credit(Player* p, SceneDef const& d) { if (Ready(p,d)) p->KilledMonsterCredit(d.credit); }
void Tick(Player* p,uint32 diff) {
    std::lock_guard<std::mutex> l(stateLock);
    auto it=active.find(p->GetGUID());
    if (!Base(p) || p->IsInCombat()) { idleScan.erase(p->GetGUID()); if(it!=active.end()){Reset(p,it->second);active.erase(it);}return; }
    if(it==active.end()) {
        auto& wait=idleScan[p->GetGUID()];if(wait>diff){wait-=diff;return;}wait=PollMs;
        // No persistent map entry for unrelated players. The cheap station/quest checks precede any grid lookup.
        SceneDef const* found=nullptr; Creature* anchor=nullptr;
        for (auto const& d:Scenes) if (Ready(p,d) && (anchor=Anchor(p,d))) {
            // Do not spawn on top of the original NPC. The player supplies the actual ground location.
            if(d.mode!=Mode::Stock && p->IsWithinDistInMap(anchor,3.0f))continue;
            found=&d;break;
        }
        if(!found){
            for(auto const& d:DynamicRules) if(DynamicReady(p,d) && (anchor=DynamicAnchor(p,d)) && !p->IsWithinDistInMap(anchor,3.0f)) {
                ActorPosition where{d.entry,p->GetPositionX(),p->GetPositionY(),p->GetPositionZ(),d.anchor.o};
                if(Creature* c=Spawn(p,where,LifetimeMs)){State s;s.dynamic=&d;s.actor=c->GetGUID();active.emplace(p->GetGUID(),s);}
                return;
            }
            return;
        }
        State s; s.def=found;
        if(found->mode==Mode::Stock){s.actor=anchor->GetGUID();s.started=true;s.remaining=1000;}
        else {
            ActorPosition where{found->credit,p->GetPositionX(),p->GetPositionY(),p->GetPositionZ(),found->anchor.o};
            Creature* c=Spawn(p,where,LifetimeMs);
            // Failed summon: no credit or state. Retry when the player next qualifies.
            if(!c)return;
            s.actor=c->GetGUID();
            if(found->mode==Mode::Heal){c->SetHealth(std::max<uint32>(1,c->GetMaxHealth()/2));s.beforeHeal=c->GetHealth();}
        }
        active.emplace(p->GetGUID(),s);return;
    }
    State& s=it->second;
    if(s.dynamic){
        auto const& d=*s.dynamic;
        if(!DynamicReady(p,d) || !Near(p,d.anchor,14.0f) || diff>=LifetimeMs-s.elapsed){Reset(p,s);active.erase(it);return;}
        s.elapsed+=diff;if(s.poll>diff){s.poll-=diff;return;}s.poll=PollMs;
        Creature* c=Find(p,s.actor);
        if(!c || !DynamicAnchor(p,d) || !c->IsAlive() || c->IsInCombat() || !p->IsWithinDistInMap(c,9.0f) || !p->IsWithinLOSInMap(c)){Reset(p,s);active.erase(it);}
        return;
    }
    auto const& d=*s.def;
    // Quest abandon, completion, wrong race/class/level, leaving the anchor radius, combat and death all invalidate the run.
    if(!Ready(p,d) || !Near(p,d.anchor,d.mode==Mode::Stock ? float(StockRadius) : 14.0f) || diff>=LifetimeMs-s.elapsed) {Reset(p,s);active.erase(it);return;}
    s.elapsed+=diff;
    if(s.poll>diff){s.poll-=diff;return;}s.poll=PollMs;
    Creature* c=Find(p,s.actor);Creature* anchor=Anchor(p,d);
    if(!c || !anchor || (d.mode==Mode::Stock && c!=anchor) || !c->IsAlive() || c->IsInCombat() || !p->IsWithinDistInMap(c, d.mode==Mode::Stock ? 7.0f : 9.0f) || !p->IsWithinLOSInMap(c)) {
        Reset(p,s);active.erase(it);return;
    }
    // The spell hit only opens the witnessed portion. No credit until the owner has
    // heard the witness, and no removal inside the SpellHit callback.
    if(d.mode==Mode::Heal && !s.witness){
        // Credit requires a real health increase attributable to an approved owner cast.
        s.healed=s.ownerHeals==1 && s.holyHits==1 && !s.otherHit && c->GetHealth()>s.beforeHeal;
        if(!s.healed){
            if(c->GetHealth()!=s.beforeHeal)c->SetHealth(s.beforeHeal);
            s.ownerHeals=0;s.holyHits=0;s.otherHit=false;return;
        }
        if(p->IsWithinDistInMap(anchor,3.0f)){Reset(p,s);active.erase(it);return;}
        Remove(p,s.actor);
        ActorPosition where{d.witnessEntry,p->GetPositionX(),p->GetPositionY(),p->GetPositionZ(),d.anchor.o};
        Creature* w=Spawn(p,where,LifetimeMs);
        if(!w){Reset(p,s);active.erase(it);return;}
        s.actor=w->GetGUID();s.witness=true;s.started=false;s.next=0;s.remaining=0;return;
    }
    if(!s.started)return;
    if(s.remaining>PollMs){s.remaining-=PollMs;return;}
    if(s.next==d.lineCount){Credit(p,d);Reset(p,s);active.erase(it);return;}
    c->Say(d.lines[s.next++],LANG_UNIVERSAL);s.remaining=LineMs;
}
class ashes_arathi_player final : public PlayerScript {
public: ashes_arathi_player():PlayerScript("ashes_arathi_player"){}
    void OnPlayerUpdate(Player* p,uint32 diff) override {Tick(p,diff);}
    void OnPlayerBeforeLogout(Player* p) override {Cleanup(p);}
    bool OnPlayerBeforeTeleport(Player* p,uint32,float,float,float,float,uint32,Unit*) override {Cleanup(p);return true;}
};
class ashes_arathi_witness final : public CreatureScript {
public: ashes_arathi_witness():CreatureScript("ashes_arathi_witness"){}
    bool OnGossipHello(Player* p,Creature* c) override {
        std::lock_guard<std::mutex> l(stateLock);auto it=active.find(p->GetGUID());
        if(it==active.end() || it->second.actor!=c->GetGUID())return true;
        State& s=it->second;
        if(s.dynamic)return !(DynamicReady(p,*s.dynamic) && DynamicAnchor(p,*s.dynamic) && !p->IsInCombat() && p->IsWithinDistInMap(c,5.0f) && p->IsWithinLOSInMap(c));
        if(!s.def || !Ready(p,*s.def) || !Anchor(p,*s.def) || p->IsInCombat() || !p->IsWithinDistInMap(c,5.0f) || !p->IsWithinLOSInMap(c))return true;
        if(s.started || (s.def->mode!=Mode::Personal && !(s.def->mode==Mode::Heal && s.healed && s.witness))) {
            SendGossipMenuFor(p,p->GetGossipTextId(c),c->GetGUID());return true;
        }
        AddGossipItemFor(p,GOSSIP_ICON_CHAT,s.witness ? "The horse has been tended. Will you look at it?" : s.def->quest==98130 ? "Where do you need me, Rane?" : s.def->quest==98132 ? "Which part of the road shall we scout?" : s.def->quest==98133 ? "What did you find at the station?" : s.def->quest==98134 ? "What shall we put in the report?" : s.def->quest==100400 ? "What is wrong with the saddle strap?" : s.def->quest==100403 ? "What work have you for me, brother?" : s.def->quest==100405 ? "How fares the horse, sister?" : "What is required of me, Inquisitor?",GOSSIP_SENDER_MAIN,GOSSIP_ACTION_INFO_DEF+1);
        SendGossipMenuFor(p,p->GetGossipTextId(c),c->GetGUID());return true;
    }
    bool OnGossipSelect(Player* p,Creature* c,uint32 sender,uint32 action) override {
        std::lock_guard<std::mutex> l(stateLock);auto it=active.find(p->GetGUID());
        if(it==active.end() || it->second.actor!=c->GetGUID())return true;
        State& s=it->second;
        if(s.dynamic)return !(DynamicReady(p,*s.dynamic) && DynamicAnchor(p,*s.dynamic) && !p->IsInCombat() && p->IsWithinDistInMap(c,5.0f) && p->IsWithinLOSInMap(c));
        CloseGossipMenuFor(p);if(sender!=GOSSIP_SENDER_MAIN || action!=GOSSIP_ACTION_INFO_DEF+1)return true;
        if((s.def->mode!=Mode::Personal && !(s.def->mode==Mode::Heal && s.healed && s.witness)) || !Ready(p,*s.def) || !Anchor(p,*s.def) || s.started || p->IsInCombat() || !p->IsWithinDistInMap(c,5.0f) || !p->IsWithinLOSInMap(c))return true;
        s.started=true;s.next=0;s.remaining=1000;return true;
    }
    struct AI : ScriptedAI {
        explicit AI(Creature* c):ScriptedAI(c){}
        bool Valid(Player* p,State const& s) {
            return p && !p->GetGroup() && s.def && s.def->mode==Mode::Heal && !s.healed && !s.witness && me->IsAlive() && !me->IsInCombat() && s.actor==me->GetGUID() && Ready(p,*s.def) && Anchor(p,*s.def) && !p->IsInCombat() && p->IsWithinDistInMap(me,9.0f) && p->IsWithinLOSInMap(me);
        }
        void HealReceived(Unit* caster,uint32& amount) override {
            if(me->GetEntry()!=9600510)return;
            Player* p=caster?caster->ToPlayer():nullptr;
            std::lock_guard<std::mutex> l(stateLock);
            if(!p){amount=0;return;}
            auto it=active.find(p->GetGUID());
            if(it==active.end() || !Valid(p,it->second)){amount=0;return;}
            if(amount && me->GetHealth()<me->GetMaxHealth())++it->second.ownerHeals;
        }
        void SpellHit(Unit* caster,SpellInfo const* spell) override {
            Player* p=caster?caster->ToPlayer():nullptr;if(!p || !spell)return;
            std::lock_guard<std::mutex> l(stateLock);auto it=active.find(p->GetGUID());if(it==active.end() || !Valid(p,it->second))return;
            if(p->HasSpell(spell->Id) && std::find(std::begin(HolyLightRanks),std::end(HolyLightRanks),spell->Id)!=std::end(HolyLightRanks))++it->second.holyHits;
            else it->second.otherHit=true;
        }
    };
    CreatureAI* GetAI(Creature* c) const override {return new AI(c);}
};
}
void AddSC_ashes_arathi() { new ashes_arathi_player();new ashes_arathi_witness(); }
