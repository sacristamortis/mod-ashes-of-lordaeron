// Staging regional script. Native compile/link, personal visibility and live client gates remain central.
#include "ScriptMgr.h"
#include "Player.h"
#include "Creature.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "ObjectAccessor.h"
#include "TemporarySummon.h"
#include "SpellInfo.h"
#include "MotionMaster.h"
#include "../../shared/PersonalActors.h"
#include <array>
#include <algorithm>
#include <map>
#include <mutex>
#include <iterator>

namespace
{
using namespace Ashes::PersonalActors;
#include "ep_data.h"
struct State
{
    ObjectGuid actor, support, observed;
    Part const* part = nullptr;
    Survey const* survey = nullptr;
    uint32 poll = 0, ticks = 0, supportTime = 0;
    bool ownerHit = false;
    uint32 verifiedHealth=0, healEvents=0, healHits=0;
    bool unexpectedHeal=false;
    float startX = 0, startY = 0, startZ = 0;
};
std::map<ObjectGuid, State> states;
std::mutex stateLock;
bool Local(Player* p)
{
    return p->IsInWorld() && p->IsAlive() && p->getRace(true)==RACE_UNDEAD_PLAYER && p->GetMapId()==0 && p->GetZoneId()==139;
}
bool Pending(Player* p,uint32 quest,uint32 credit)
{
    if (!Local(p) || p->GetLevel()<56 || (quest>=100700 && (p->getClass()!=CLASS_PALADIN || (quest>=100703 && p->GetLevel()<60))) ||
        ((quest==99634 || quest==99636) && p->GetLevel()<60) ||
        (quest==99636 && (!p->GetQuestRewardStatus(425) || !p->GetQuestRewardStatus(449)))) return false;
    return p->GetQuestStatus(quest)==QUEST_STATUS_INCOMPLETE && p->GetReqKillOrCastCurrentCount(quest,int32(credit))==0;
}
void ClearActor(Player* p,State& s)
{
    Remove(p,s.actor); s.part=nullptr; s.ownerHit=false; s.verifiedHealth=s.healEvents=s.healHits=0; s.unexpectedHeal=false;
}
void ClearObservation(State& s){s.observed.Clear();s.survey=nullptr;s.ticks=0;}
void ClearField(Player* p,State& s)
{
    Remove(p,s.support);s.supportTime=0;ClearObservation(s);
}
bool OnFoot(Player* p)
{
    return !p->IsMounted() && !p->IsFlying() && !p->IsFalling() && !p->GetTransport();
}
void SaveOrigin(Player* p,State& s)
{
    s.startX=p->GetPositionX();s.startY=p->GetPositionY();s.startZ=p->GetPositionZ();
}
float Travelled(Player* p,State const& s)
{
    float x=p->GetPositionX()-s.startX,y=p->GetPositionY()-s.startY,z=p->GetPositionZ()-s.startZ;
    return std::sqrt(x*x+y*y+z*z);
}
bool EscortKillsDone(Player* p,Part const& part)
{
    return part.mode!=3 || (p->GetReqKillOrCastCurrentCount(part.quest,int32(part.killA))>=part.countA &&
        p->GetReqKillOrCastCurrentCount(part.quest,int32(part.killB))>=part.countB);
}
void Cleanup(Player* p)
{
    std::lock_guard<std::mutex> l(stateLock);
    auto it=states.find(p->GetGUID());if(it==states.end())return;
    ClearActor(p,it->second); Remove(p,it->second.support);states.erase(it);
}
bool InRange(Player* p, Creature* c,float range)
{
    return c && c->IsAlive() && p->IsWithinDistInMap(c,range) && p->IsWithinLOSInMap(c);
}
Creature* Selected(Player* p)
{
    Unit* u=p->GetSelectedUnit();return u?u->ToCreature():nullptr;
}
Creature* PersonalAtPlayer(Player* p,uint32 entry,uint32 ttl)
{
    // Runtime player standing position, never a fabricated persistent coordinate. Caller checks actual
    // selected anchor, alive/out-of-combat, map/zone and line of sight. One actor at a time.
    if(!OnFoot(p))return nullptr;
    ActorPosition pos{entry,p->GetPositionX(),p->GetPositionY(),p->GetPositionZ(),p->GetOrientation()};
    if (Creature* c=Spawn(p,pos,ttl)) { c->SetReactState(REACT_PASSIVE); return c; }
    return nullptr;
}
void CompletePart(Player* p,State& s)
{
    if (s.part && Pending(p,s.part->quest,s.part->entry)) p->KilledMonsterCredit(s.part->entry);
    ClearActor(p,s);
}
void Tick(Player* p,uint32 diff)
{
    // Avoid map-wide per-player allocations; inactive players only take lock to remove stale state.
    bool eligible=Local(p);
    bool relevant=false;
    if (eligible)
    {
        for (auto const& x:Surveys) if (Pending(p,x.quest,x.credit)){relevant=true;break;}
        if(!relevant) for (auto const& x:Parts) if(Pending(p,x.quest,x.entry)){relevant=true;break;}
    }
    std::lock_guard<std::mutex> l(stateLock);
    auto it=states.find(p->GetGUID());
    if(!eligible || !relevant)
    {
        if(it!=states.end()){ClearActor(p,it->second);Remove(p,it->second.support);states.erase(it);}return;
    }
    State& s=states[p->GetGUID()];
    if (p->IsInCombat()) {ClearActor(p,s);ClearField(p,s);return;}
    if(s.support)
    {
        if(s.supportTime<=diff || !OnFoot(p)) {ClearField(p,s);return;}
        s.supportTime-=diff;
    }
    if(s.poll>diff){s.poll-=diff;return;}s.poll=500;
    // The reconnaissance is not complete at first sight. Quinn must physically return with
    // his owner, on foot, away from the same living champion. No world spawn or group credit.
    if(s.support)
    {
        Creature* ally=Find(p,s.support);Creature* threat=Find(p,s.observed);
        if(!s.survey || !Pending(p,s.survey->quest,s.survey->credit) || !InRange(p,ally,24.0f) ||
            !threat || !threat->IsAlive() || threat->GetZoneId()!=139)
        {ClearField(p,s);return;}
        if(Travelled(p,s)>=15.0f && p->GetDistance(threat)>=50.0f && InRange(p,ally,12.0f))
        {
            ally->Say("That will do. I can show Erland a way out now. Clear the golems when you are ready; I will take this account to him.",LANG_UNIVERSAL);
            p->KilledMonsterCredit(s.survey->credit);ClearField(p,s);
        }
        return;
    }
    if(s.part)
    {
        Creature* actor=Find(p,s.actor);
        if(!Pending(p,s.part->quest,s.part->entry)||!InRange(p,actor,24.0f)){ClearActor(p,s);}
        else if(s.part->mode==3)
        {
            if(!OnFoot(p) || !EscortKillsDone(p,*s.part)){ClearActor(p,s);return;}
            Creature* destination=Selected(p);
            if(destination && destination->GetEntry()==s.part->destination && destination->GetZoneId()==139 &&
                InRange(p,destination,9.0f) && InRange(p,actor,12.0f) &&
                actor->IsWithinDistInMap(destination,12.0f) && Travelled(p,s)>=30.0f)
            {
                actor->Say("Here we are. I think I will sit down for a while.",LANG_UNIVERSAL);
                CompletePart(p,s);
            }
            return;
        }
        else if(s.part->mode==1)
        {
            if(s.healHits==1 && s.healEvents==1 && !s.unexpectedHeal && actor->GetHealth()>s.verifiedHealth)
            {
                s.verifiedHealth=actor->GetHealth();
                if(actor->GetHealthPct()>=80.0f){actor->Say("I think I can stand now. Thank you.",LANG_UNIVERSAL);CompletePart(p,s);return;}
            }
            else if(actor->GetHealth()!=s.verifiedHealth)actor->SetHealth(s.verifiedHealth);
            s.healHits=s.healEvents=0;s.unexpectedHeal=false;return;
        }
        else if(s.ownerHit && s.part->mode==2 && std::any_of(std::begin(ProtectSpells),std::end(ProtectSpells),[&](uint32 spell){return actor->HasAura(spell,p->GetGUID());}))
        {
            actor->Say("I understand. I may yet get away.",LANG_UNIVERSAL);CompletePart(p,s);return;
        }
        else return; // Finish the active encounter before taking another scripted action.
    }
    Creature* c=Selected(p);
    if(!c || !c->IsAlive() || c->GetZoneId()!=139) {ClearObservation(s);return;}
    for (auto const& part:Parts)
    {
        if(!Pending(p,part.quest,part.entry) || !EscortKillsDone(p,part) || c->GetEntry()!=part.anchor || !InRange(p,c,9.0f) || p->GetDistance(c)<3.0f)continue;
        // Parts are ordered by quest and objective. Do not summon a later speaker ahead of an earlier one.
        ClearObservation(s);
        if (Creature* actor=PersonalAtPlayer(p,part.entry,part.mode==3?180000:120000))
        {
            s.actor=actor->GetGUID();s.part=&part;s.ownerHit=false;
            if(part.mode==3)
            {
                SaveOrigin(p,s);actor->GetMotionMaster()->MoveFollow(p,2.0f,3.14159265f);
            }
            if(part.mode==1){actor->SetHealth(std::max<uint32>(1,actor->GetMaxHealth()/4));s.verifiedHealth=actor->GetHealth();s.healHits=s.healEvents=0;s.unexpectedHeal=false;}
            actor->Say(part.mode==1?"Please, I cannot get up without help.":part.mode==2?"Show me how I might be freed.":part.mode==3?"I can walk. Just do not go too fast for me.":"A word with you, if you have a moment.",LANG_UNIVERSAL);
        }
        return;
    }
    // A real, living local target must stay selected and visible for eight half-second polls.
    if(!InRange(p,c,40.0f) || p->GetDistance(c)<25.0f){ClearObservation(s);return;}
    Survey const* found=nullptr;
    for (auto const& survey:Surveys)
        if (survey.target==c->GetEntry() && Pending(p,survey.quest,survey.credit)){found=&survey;break;}
    if(!found){ClearObservation(s);return;}
    if(s.survey!=found || s.observed!=c->GetGUID()) {ClearObservation(s);s.observed=c->GetGUID();s.survey=found;return;}
    if(++s.ticks<8)return;
    // Direct companion accompanies the retreat; no combat AI or damage credit.
    if(found->quest==99633)
    {
        Remove(p,s.support);
        Creature* ally=PersonalAtPlayer(p,9600811,90000);
        if(!ally){ClearObservation(s);return;}
        s.support=ally->GetGUID();s.supportTime=85000;SaveOrigin(p,s);
        ally->GetMotionMaster()->MoveFollow(p,2.0f,3.14159265f);
        ally->Say("I see it. Now walk back with me. Far enough that we have room to turn if it follows. Do not start a fight.",LANG_UNIVERSAL);
        return; // credit only after the actual paired withdrawal above
    }
    if(Pending(p,found->quest,found->credit))p->KilledMonsterCredit(found->credit);
    ClearObservation(s);
}
class ep_player : public PlayerScript
{
public:
    ep_player():PlayerScript("ashes_ep_player"){}
    void OnPlayerUpdate(Player* p,uint32 diff) override {Tick(p,diff);}
    void OnPlayerBeforeLogout(Player* p) override {Cleanup(p);}
    bool OnPlayerBeforeTeleport(Player* p,uint32,float,float,float,float,uint32,Unit*) override {Cleanup(p);return true;}
};
class ep_actor : public CreatureScript
{
public:
    ep_actor():CreatureScript("ashes_ep_personal_actor"){}
    bool OnGossipHello(Player* p,Creature* c) override
    {
        std::lock_guard<std::mutex> l(stateLock);auto it=states.find(p->GetGUID());
        if(it==states.end()||!it->second.part||it->second.actor!=c->GetGUID()||!Pending(p,it->second.part->quest,it->second.part->entry)||p->IsInCombat()||!InRange(p,c,5.0f))return true;
        if(it->second.part->mode) {SendGossipMenuFor(p,p->GetGossipTextId(c),c->GetGUID());return true;}
        AddGossipItemFor(p,GOSSIP_ICON_CHAT,it->second.part->quest==99632 ? (c->GetEntry()==9600810 ? "Who are we looking for?" : c->GetEntry()==9600811 ? "Which way shall we go?" : "How shall we get back to the road?") : it->second.part->quest==99634 ? "How fared the search?" : it->second.part->quest==99636 ? "What is on your mind?" : "What counsel have you for me?",GOSSIP_SENDER_MAIN,GOSSIP_ACTION_INFO_DEF+1);SendGossipMenuFor(p,p->GetGossipTextId(c),c->GetGUID());return true;
    }
    bool OnGossipSelect(Player* p,Creature* c,uint32 sender,uint32 action) override
    {
        CloseGossipMenuFor(p);std::lock_guard<std::mutex> l(stateLock);auto it=states.find(p->GetGUID());
        if(it==states.end()||sender!=GOSSIP_SENDER_MAIN||action!=GOSSIP_ACTION_INFO_DEF+1||!it->second.part||it->second.actor!=c->GetGUID()||it->second.part->mode||!Pending(p,it->second.part->quest,it->second.part->entry)||p->IsInCombat()||!InRange(p,c,5.0f))return true;
        c->Say(it->second.part->line,LANG_UNIVERSAL);
        for (auto const& cb : CentralCallbacks)
            if (cb.quest==it->second.part->quest && cb.actor==it->second.part->entry && p->GetQuestRewardStatus(cb.rewarded))
                c->Say(cb.line,LANG_UNIVERSAL);
        CompletePart(p,it->second);return true;
    }
    struct AI : ScriptedAI
    {
        AI(Creature* c):ScriptedAI(c){}
        void DamageTaken(Unit* /*attacker*/,uint32& damage,DamageEffectType /*type*/,SpellSchoolMask /*school*/) override {damage=0;}
        void HealReceived(Unit* doneBy,uint32& addhealth) override
        {
            Player* p=doneBy?doneBy->ToPlayer():nullptr;
            if(!p){addhealth=0;return;}
            std::lock_guard<std::mutex> l(stateLock);auto it=states.find(p->GetGUID());
            if(it==states.end()||!it->second.part||it->second.actor!=me->GetGUID()||it->second.part->mode!=1||p->IsInCombat()||!Pending(p,it->second.part->quest,it->second.part->entry)||!InRange(p,me,22.0f)){addhealth=0;return;}
            if(addhealth && me->GetHealth()<me->GetMaxHealth())++it->second.healEvents;
        }
        void SpellHit(Unit* caster,SpellInfo const* spell) override
        {
            if(!caster||!spell)return;Player* p=caster->ToPlayer();if(!p)return;
            std::lock_guard<std::mutex> l(stateLock);auto it=states.find(p->GetGUID());
            if(it==states.end()||!it->second.part||it->second.actor!=me->GetGUID()||p->IsInCombat()||!Pending(p,it->second.part->quest,it->second.part->entry)||!InRange(p,me,22.0f))return;
            auto mode=it->second.part->mode;
            if(mode==1){if(p->HasSpell(spell->Id) && std::find(std::begin(HealSpells),std::end(HealSpells),spell->Id)!=std::end(HealSpells))++it->second.healHits;else it->second.unexpectedHeal=true;}
            else if(mode==2 && p->HasSpell(spell->Id) && std::find(std::begin(ProtectSpells),std::end(ProtectSpells),spell->Id)!=std::end(ProtectSpells))it->second.ownerHit=true;
        }
    };
    CreatureAI* GetAI(Creature* c) const override {return new AI(c);}
};
}
void AddSC_ashes_eastern_plaguelands(){new ep_player();new ep_actor();}
