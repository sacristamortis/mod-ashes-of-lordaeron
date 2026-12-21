// SP-0.6 regional staging candidate. No existing NPC AI, spawn, gossip or shared source changes.
#include "ScriptMgr.h"
#include "Player.h"
#include "Creature.h"
#include "Group.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "MotionMaster.h"
#include "Pet.h"
#include <algorithm>
#include "../../shared/PersonalActors.h"
#include <array>
#include <map>
#include <mutex>

namespace
{
using Ashes::PersonalActors::ActorPosition;
using Ashes::PersonalActors::Near;
constexpr uint32 Briefing = 96642, Practice = 100105, Scout = 96654, Heal = 100106;
constexpr uint32 QuinnActor = 9600204, PatientActor = 9600205;
struct Step { uint32 quest, credit; ActorPosition actor; uint32 delay; char const* start; char const* finish; };
// Exact positions of existing phase-one map-0 actor spawns; not new placement coordinates.
constexpr std::array<Step,3> BriefingSteps{{
 {Briefing,9600200,{1950,1290.69f,1204.7f,52.8049f,2.98451f},5000,
  "Hadrec wants to know whether word can come back from the shore faster than the Scourge can follow it. Quinn says it can.",
  "Then walk his route from the rise to Erland's house and find where a runner could stop and look back. Let Erland hear it before Hadrec does."},
 {Briefing,9600201,{1951,1314.01f,1205.91f,58.5953f,3.28122f},5000,
  "No load, then. I shall follow you as far as Erland. I want to stop somewhere along the track and look back before we go on.",
  "I made the walk. And I know where I would turn back with a pack. Erland can put that in the report."},
 {Briefing,9600202,{1978,1409.68f,1090.26f,53.7694f,5.95157f},5000,
  "You came by Quinn's route? Tell me about the halt, while it is still fresh in your mind.",
  "That will go with the report. Tell Hadrec where a runner could stop, not just where he arrived."}
}};
constexpr Step PracticeStep{Practice,9600203,{6739,510.916f,1636.47f,126.027f,4.31096f},4000,
 "A moment, please. Let me see whether you can keep your attention upon it while we stand here.",
 "Thank you. You kept at it without making a ceremony of the thing. Tell your brother that is what I saw. I cannot tell him what it would do for me in a fight."};
// Actual ranks from spell_ranks, all <=60 trainer progression; no invented spells.
constexpr std::array<uint32,7> AuraRanks{{465,10290,643,10291,1032,10292,10293}};
struct State { uint32 credit=0, remaining=0; ObjectGuid actor; };
std::map<ObjectGuid,State> states;
std::mutex stateLock;
using Ashes::PersonalActors::Spawn;
using Ashes::PersonalActors::Find;
using Ashes::PersonalActors::Remove;
struct EscortState { ObjectGuid actor; uint32 elapsed=0, haltTime=0; bool halted=false, inspected=false; };
struct HealState { ObjectGuid actor; uint32 before=0, holyHits=0, ownerHeals=0; bool otherHit=false; };
struct ScoutState { ObjectGuid target; uint32 credit=0, elapsed=0; };
std::map<ObjectGuid,EscortState> escorts;
std::map<ObjectGuid,HealState> patients;
std::map<ObjectGuid,ScoutState> scouts;
constexpr std::array<uint32,13> HolyLight{{635,639,647,1026,1042,3472,10328,10329,25292,27135,27136,48781,48782}};
struct Observation { uint32 quest,actor,credit,prior,otherPrior,minLevel; float x0,x1,y0,y1,nearRange,farRange; };
constexpr std::array<Observation,6> observations{{
 {Scout,1782,9600206,96630,0,14,440,550,900,1040,20,40},
 {Scout,1924,9600207,96630,0,14,-570,-450,1240,1480,20,40},
 {100800,1765,9600208,0,0,10,1300,1550,500,800,20,40},
 {100800,1778,9600209,0,0,10,900,1300,1250,1610,20,40},
 {96609,1766,9600211,96608,0,12,1160,1395,1010,1395,30,45},
 {96610,1869,9600212,425,449,13,650,790,1030,1240,30,45}
}};
constexpr std::array<uint32,4> HunterDonors{{6062,6083,6082,6081}};
constexpr std::array<uint32,5> HunterSpells{{1515,883,2641,6991,982}};
bool Common(Player* p)
{
    return p->IsInWorld() && p->IsAlive() && p->GetMapId()==0 && p->GetZoneId()==130;   // 3.3.1: every Horde race, not only Forsaken
}
bool Solo(Player* p) { return Common(p) && !p->GetGroup(); }
bool Active(Player* p,uint32 quest,uint32 prerequisite,uint32 level,uint32 credit)
{
    return p->GetLevel()>=level && p->GetQuestStatus(quest)==QUEST_STATUS_INCOMPLETE && p->GetQuestRewardStatus(prerequisite) && !p->GetReqKillOrCastCurrentCount(quest,credit);
}
bool Owned(Player* p,Creature* c)
{
    return c && c->IsAlive() && c->ToTempSummon() && c->ToTempSummon()->GetSummonerGUID()==p->GetGUID() && (p->GetPhaseMask()&c->GetPhaseMask());
}
ActorPosition PlayerPosition(Player* p,uint32 entry)
{
    return {entry,p->GetPositionX(),p->GetPositionY(),p->GetPositionZ(),p->GetOrientation()};
}
template<class T> void ClearActor(Player* p,T& m)
{
    auto i=m.find(p->GetGUID()); if(i!=m.end()){Remove(p,i->second.actor);m.erase(i);}
}


bool BaseReady(Player* p)
{
    return p->IsInWorld() && p->IsAlive() &&   // 3.3.1: every Horde race (96610, 96654)
        p->GetMapId()==0 && p->GetZoneId()==130 && !p->IsInCombat() &&
        (!p->GetGroup() || !p->GetGroup()->isRaidGroup());
}
bool OwnAura(Player* p)
{
    for (uint32 id : AuraRanks)
        if (p->HasSpell(id) && p->HasAura(id,p->GetGUID())) return true;
    return false;
}
Step const* NextStep(Player* p)
{
    if(!p->GetGroup() && p->GetLevel()>=14 && p->GetQuestStatus(Briefing)==QUEST_STATUS_INCOMPLETE && p->GetQuestRewardStatus(96611))
        for (Step const& step : BriefingSteps)
            if(!p->GetReqKillOrCastCurrentCount(Briefing,step.credit)) return &step;
    if(p->GetLevel()>=13 && p->getClass()==CLASS_PALADIN && p->GetQuestStatus(Practice)==QUEST_STATUS_INCOMPLETE &&
       p->GetQuestRewardStatus(100104) && !p->GetReqKillOrCastCurrentCount(Practice,PracticeStep.credit) && OwnAura(p)) return &PracticeStep;
    return nullptr;
}
Creature* AtActor(Player* p,Step const& step)
{
    if(!Near(p,step.actor,6.0f)) return nullptr;
    Creature* c=p->FindNearestCreature(step.actor.entry,7.0f,true);
    if(!c || !p->IsWithinDistInMap(c,5.0f) || !p->IsWithinLOSInMap(c)) return nullptr;
    // Native interaction checks reject inaccessible/dead/hostile actors.
    return p->GetNPCIfCanInteractWith(c->GetGUID(),UNIT_NPC_FLAG_QUESTGIVER);
}
// Use the original Quinn post as start and the original Erland post as destination.
// The personal actor follows with native movement; there is no teleport or simulated arrival.
bool EscortTick(Player* p,uint32 diff)
{
    auto key=p->GetGUID();
    if(!Solo(p) || !Active(p,Briefing,96611,14,9600201) || !p->GetReqKillOrCastCurrentCount(Briefing,9600200))
    { ClearActor(p,escorts); return false; }
    auto it=escorts.find(key);
    if(it==escorts.end())
    {
        if(p->IsInCombat() || !AtActor(p,BriefingSteps[1])) return false;
        auto c=Spawn(p,PlayerPosition(p,QuinnActor),180000);
        if(!Owned(p,c)) { if(c)c->DespawnOrUnsummon();return false; }
        c->GetMotionMaster()->MoveFollow(p,2.0f,3.14159f);
        c->Say(BriefingSteps[1].start,LANG_UNIVERSAL);c->HandleEmoteCommand(EMOTE_ONESHOT_TALK);
        escorts[key]={c->GetGUID(),0,0,false,false};return true;
    }
    Creature* c=Find(p,it->second.actor);
    if(!Owned(p,c) || !p->IsWithinDistInMap(c,18.0f) || diff>=180000-it->second.elapsed)
    { ClearActor(p,escorts);return true; }
    auto& walk=it->second;
    walk.elapsed+=diff;
    // Quinn chooses a halt along the actual walked route, not a fabricated waypoint.
    // He stops following until his companion returns within sight and stays beside him.
    // Combat or separation interrupts the inspection; no credit merely for reaching Erland.
    float dx=c->GetPositionX()-BriefingSteps[1].actor.x, dy=c->GetPositionY()-BriefingSteps[1].actor.y;
    if(!walk.halted && !p->IsInCombat() && dx*dx+dy*dy>=35.0f*35.0f && p->IsWithinDistInMap(c,7.0f) && p->IsWithinLOSInMap(c))
    {
        c->GetMotionMaster()->MoveIdle();
        c->Say("Here. Wait beside me a moment. Look back at the ground we just crossed. A man carrying the relief's pack would need somewhere to put it down.",LANG_UNIVERSAL);c->HandleEmoteCommand(EMOTE_ONESHOT_TALK);
        walk.halted=true;walk.haltTime=0;return true;
    }
    if(walk.halted && !walk.inspected)
    {
        if(p->IsInCombat() || !p->IsWithinDistInMap(c,4.0f) || !p->IsWithinLOSInMap(c)) {walk.haltTime=0;return true;}
        if(diff<4000-walk.haltTime){walk.haltTime+=diff;return true;}
        walk.inspected=true;
        c->Say("Good. We can see our way back from here. I ought to have thought of that before I marked the path. Come; Erland is waiting.",LANG_UNIVERSAL);c->HandleEmoteCommand(EMOTE_ONESHOT_TALK);
        c->GetMotionMaster()->MoveFollow(p,2.0f,3.14159f);
        return true;
    }
    if(walk.inspected && !p->IsInCombat() && walk.elapsed>=12000 && AtActor(p,BriefingSteps[2]) && p->IsWithinDistInMap(c,7.0f) && p->IsWithinLOSInMap(c))
    {
        c->Say(BriefingSteps[1].finish,LANG_UNIVERSAL);c->HandleEmoteCommand(EMOTE_ONESHOT_TALK);ClearActor(p,escorts);p->KilledMonsterCredit(9600201);
    }
    return true;
}
void PatientTick(Player* p)
{
    auto key=p->GetGUID();
    if(!Solo(p) || p->getClass()!=CLASS_PALADIN || !Active(p,Heal,100102,12,PatientActor) || p->IsInCombat() || !Near(p,PracticeStep.actor,10.0f))
    { ClearActor(p,patients);return; }
    auto it=patients.find(key);
    if(it==patients.end())
    {
        if(!AtActor(p,PracticeStep))return;
        Creature* c=Spawn(p,PlayerPosition(p,PatientActor),120000);
        if(!Owned(p,c)){if(c)c->DespawnOrUnsummon();return;}
        uint32 h=std::max<uint32>(1,c->GetMaxHealth()/2);c->SetHealth(h);
        if(c->GetHealth()>=c->GetMaxHealth()){c->DespawnOrUnsummon();return;}
        c->Say("I can stand here for a moment. If it hurts, I shall tell you. I would rather you waited for me to say so.",LANG_UNIVERSAL);c->HandleEmoteCommand(EMOTE_ONESHOT_TALK);
        patients[key]={c->GetGUID(),c->GetHealth(),0,0,false};return;
    }
    Creature* c=Find(p,it->second.actor);
    if(!Owned(p,c) || !p->IsWithinDistInMap(c,10.0f) || !p->IsWithinLOSInMap(c)){ClearActor(p,patients);return;}
    auto& h=it->second;
    if(h.holyHits==1 && h.ownerHeals==1 && !h.otherHit && c->GetHealth()>h.before)
    {
        c->Say("That helped. Thank you. I can finish my own work now.",LANG_UNIVERSAL);c->HandleEmoteCommand(EMOTE_ONESHOT_TALK);
        ClearActor(p,patients);p->KilledMonsterCredit(PatientActor);return;
    }
    // Fail closed on ambiguous attribution. The two native callbacks must occur
    // between the same player updates, with one owner heal and one Holy Light hit.
    // Do not infer a heal from the spell hit alone or from an unrelated later heal.
    if(c->GetHealth()!=h.before)c->SetHealth(h.before);
    h.holyHits=0;h.ownerHeals=0;h.otherHit=false;
}
class ashes_silverpine_patient : public CreatureScript
{
public:
    ashes_silverpine_patient():CreatureScript("ashes_silverpine_patient"){}
    struct AI : ScriptedAI
    {
        AI(Creature* c):ScriptedAI(c){}
        bool ValidOwner(Player* p)
        {
            return p && Solo(p) && p->getClass()==CLASS_PALADIN && Active(p,Heal,100102,12,PatientActor) && !p->IsInCombat() && Owned(p,me) && p->IsWithinDistInMap(me,10.0f) && p->IsWithinLOSInMap(me);
        }
        // Signature from pinned SmartAI::HealReceived(Unit*,uint32&).
        // Only this temporary personal trial actor refuses unrelated healing.
        void HealReceived(Unit* doneBy,uint32& addhealth) override
        {
            Player* p=doneBy?doneBy->ToPlayer():nullptr;
            if(!ValidOwner(p)){addhealth=0;return;}
            std::lock_guard<std::mutex> l(stateLock);auto it=patients.find(p->GetGUID());
            if(it==patients.end() || it->second.actor!=me->GetGUID()){addhealth=0;return;}
            if(addhealth && me->GetHealth()<me->GetMaxHealth())++it->second.ownerHeals;
        }
        void SpellHit(Unit* caster,SpellInfo const* spell) override
        {
            Player* p=caster?caster->ToPlayer():nullptr;
            if(!spell || !ValidOwner(p))return;
            std::lock_guard<std::mutex> l(stateLock);auto it=patients.find(p->GetGUID());
            if(it==patients.end() || it->second.actor!=me->GetGUID())return;
            if(p->HasSpell(spell->Id) && std::find(HolyLight.begin(),HolyLight.end(),spell->Id)!=HolyLight.end())++it->second.holyHits;
            else it->second.otherHit=true;
        }
    };
    CreatureAI* GetAI(Creature* c) const override { return new AI(c); }
};
bool HunterLane(Player* p)
{
    if(p->getClass()!=CLASS_HUNTER || p->GetLevel()<10)return false;
    for(auto q:HunterDonors)if(p->GetQuestStatus(q)!=QUEST_STATUS_NONE || p->GetQuestRewardStatus(q))return false;
    return true;
}
void PetTick(Player* p)
{
    if(!BaseReady(p) || !HunterLane(p) || !Active(p,100802,100801,10,9600210))return;
    for(auto spell:HunterSpells)if(!p->HasSpell(spell))return;
    if(!Near(p,{6389,499.653f,1626.22f,125.748f,0},6.0f))return;
    auto npc=p->FindNearestCreature(6389,7.0f,true);
    if(!npc || !p->IsWithinLOSInMap(npc) || !p->GetNPCIfCanInteractWith(npc->GetGUID(),UNIT_NPC_FLAG_QUESTGIVER))return;
    auto pet=p->GetPet();
    if(!pet || !pet->IsAlive() || pet->getPetType()!=HUNTER_PET || !(p->GetPhaseMask()&pet->GetPhaseMask()) || !p->IsWithinDistInMap(pet,20.0f) || !p->IsWithinLOSInMap(pet))return;
    auto entry=pet->GetEntry();
    if(entry!=1765 && entry!=1766 && entry!=1778 && entry!=1780)return;
    p->KilledMonsterCredit(9600210);
}
void ScoutTick(Player* p,uint32 diff)
{
    auto key=p->GetGUID();
    if(!BaseReady(p)){scouts.erase(key);return;}
    bool hunter=HunterLane(p) && p->GetQuestStatus(100800)==QUEST_STATUS_INCOMPLETE;
    for(auto spell:HunterSpells)if(hunter && p->HasSpell(spell))hunter=false;
    for(auto const& o:observations)
    {
        if(o.quest==100800 && !hunter)continue;
        if(p->GetLevel()<o.minLevel || p->GetQuestStatus(o.quest)!=QUEST_STATUS_INCOMPLETE || p->GetReqKillOrCastCurrentCount(o.quest,o.credit))continue;
        if((o.prior && !p->GetQuestRewardStatus(o.prior)) || (o.otherPrior && !p->GetQuestRewardStatus(o.otherPrior)))continue;
        if(p->GetPositionX()<o.x0-o.farRange || p->GetPositionX()>o.x1+o.farRange || p->GetPositionY()<o.y0-o.farRange || p->GetPositionY()>o.y1+o.farRange)continue;
        auto c=p->FindNearestCreature(o.actor,o.farRange,true);
        if(!c || !(p->GetPhaseMask()&c->GetPhaseMask()) || !p->IsWithinLOSInMap(c) || p->IsWithinDistInMap(c,o.nearRange) || !p->IsWithinDistInMap(c,o.farRange) || c->GetPositionX()<o.x0 || c->GetPositionX()>o.x1 || c->GetPositionY()<o.y0 || c->GetPositionY()>o.y1)continue;
        auto& st=scouts[key];if(st.credit!=o.credit || st.target!=c->GetGUID()){st={c->GetGUID(),o.credit,0};return;}
        if(diff>=3000-st.elapsed){scouts.erase(key);p->KilledMonsterCredit(o.credit);}else st.elapsed+=diff;
        return;
    }
    scouts.erase(key);
}
void Cleanup(Player* p)
{
    std::lock_guard<std::mutex> l(stateLock); states.erase(p->GetGUID());scouts.erase(p->GetGUID());ClearActor(p,escorts);ClearActor(p,patients);
}
void Tick(Player* p,uint32 diff)
{
    // 3.3.1: every Horde race takes part (96610, 96654); the quests themselves decide who is eligible.
    if(p->GetTeamId(true)!=TEAM_HORDE)return;
    std::lock_guard<std::mutex> l(stateLock);
    auto key=p->GetGUID();
    // 2.7.1: watching and escorting creatures are replaced by scouting places (shared field engine).
    scouts.erase(key);ClearActor(p,escorts);PatientTick(p);PetTick(p);
    if(!BaseReady(p)){states.erase(key);return;}
    Step const* step=NextStep(p);
    // Two optional quests may coexist: don't block class practice while briefing actor is elsewhere.
    // Never fall back to the old timed listening credit for the escorted leg.
    if(step && step->credit==9600201)step=nullptr;
    Creature* actor=step?AtActor(p,*step):nullptr;
    if(!actor && p->getClass()==CLASS_PALADIN && p->GetLevel()>=13 && p->GetQuestStatus(Practice)==QUEST_STATUS_INCOMPLETE &&
       p->GetQuestRewardStatus(100104) && !p->GetReqKillOrCastCurrentCount(Practice,PracticeStep.credit) && OwnAura(p))
    { step=&PracticeStep; actor=AtActor(p,*step); }
    if(!actor){states.erase(key);return;}
    auto it=states.find(key);
    if(it==states.end() || it->second.credit!=step->credit || it->second.actor!=actor->GetGUID())
    {
        actor->Say(step->start,LANG_UNIVERSAL);actor->HandleEmoteCommand(EMOTE_ONESHOT_TALK);
        states[key]=State{step->credit,step->delay,actor->GetGUID()};return;
    }
    if(diff<it->second.remaining){it->second.remaining-=diff;return;}
    // Every prerequisite, aura (if appropriate), position and actor has just been rechecked.
    // Credit entries have no physical spawn and no overlap with stock objective IDs.
    actor->Say(step->finish,LANG_UNIVERSAL);actor->HandleEmoteCommand(EMOTE_ONESHOT_TALK);
    states.erase(key);
    p->KilledMonsterCredit(step->credit);
}
class ashes_silverpine_player : public PlayerScript
{
public:
    ashes_silverpine_player():PlayerScript("ashes_silverpine_player"){}
    void OnPlayerUpdate(Player* p,uint32 diff) override {Tick(p,diff);}
    void OnPlayerBeforeLogout(Player* p) override {Cleanup(p);}
    bool OnPlayerBeforeTeleport(Player* p,uint32,float,float,float,float,uint32,Unit*) override {Cleanup(p);return true;}
};
}
void AddAshesSilverpineScripts(){new ashes_silverpine_player();new ashes_silverpine_patient();}
