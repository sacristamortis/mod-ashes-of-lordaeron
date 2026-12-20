// Development 0.6. Requires compilation and live validation on the pinned core.
#include "ScriptMgr.h"
#include "Player.h"
#include "Creature.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "ObjectAccessor.h"
#include "TemporarySummon.h"
#include "SpellInfo.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <string>
#include <iterator>
#include "../../shared/PersonalActors.h"

namespace
{
// 2.9.5: the gathering (96012) is a scene of the field engine now, with the five as its actors (ashes_field.cpp).
// What stays here: Mordren on the field during 96003, and the wounded deathguard in the barn.
constexpr uint32 HealQuest = 96010;
using namespace Ashes::PersonalActors;
#include "ashes_scene_data.h"
struct State
{
    ObjectGuid field;
    uint32 phase = 0;
};
// Map threads can update different players simultaneously. No raw object pointer survives a tick.
std::map<ObjectGuid, State> states;
std::mutex stateLock;

bool Eligible(Player* p) { return p->getRace(true) == RACE_UNDEAD_PLAYER && p->getClass() == CLASS_PALADIN && p->IsAlive(); }
void Cleanup(Player* p)
{
    std::lock_guard<std::mutex> l(stateLock);
    auto it=states.find(p->GetGUID()); if(it==states.end()) return;
    Remove(p,it->second.field); states.erase(it);
}
void Tick(Player* p, uint32 /*diff*/)
{
    std::lock_guard<std::mutex> l(stateLock);
    auto it=states.find(p->GetGUID());
    bool valid=Eligible(p) && p->GetMapId()==0 && p->IsInWorld();
    auto status=p->GetQuestStatus(96003);
    bool needField=valid && Near(p,Field,24.0f) && (status==QUEST_STATUS_INCOMPLETE || status==QUEST_STATUS_COMPLETE || (p->GetQuestRewardStatus(96003) && p->GetQuestStatus(96004)==QUEST_STATUS_NONE && !p->GetQuestRewardStatus(96004)));
    if(!needField)
    {
        if(it!=states.end()){Remove(p,it->second.field);states.erase(it);}
        return;
    }
    State& s=states[p->GetGUID()];
    // Personal actors inherit the phase at creation. Recreate them after a phase transition.
    if(s.phase!=p->GetPhaseMask()){Remove(p,s.field);s.phase=p->GetPhaseMask();}
    if(!Find(p,s.field)){s.field.Clear();if(Creature* c=Spawn(p,Field,120000))s.field=c->GetGUID();}
}

class ashes_player : public PlayerScript
{
public:
    ashes_player():PlayerScript("ashes_intro_player"){}
    void OnPlayerUpdate(Player* p,uint32 diff) override {Tick(p,diff);}
    void OnPlayerBeforeLogout(Player* p) override {Cleanup(p);}
    bool OnPlayerBeforeTeleport(Player* p,uint32,float,float,float,float,uint32,Unit*) override {Cleanup(p);return true;}
};
// The old gathering host keeps its script name in the world database; it does nothing any more.
class ashes_gathering : public CreatureScript
{
public:
    ashes_gathering():CreatureScript("ashes_gathering"){}
    bool OnGossipHello(Player*, Creature*) override { return false; }
};
// Personal witness scene, separate from the tested gathering. No player healing is required.
constexpr uint32 Patient=9600199;
constexpr ActorPosition Barn{9600101,2837.1323f,414.37706f,20.908997f,0.4487853f};
constexpr uint32 HolyLight=635;
struct PatientState {ObjectGuid actor;uint32 phase=0,step=0,remaining=0;};
std::map<ObjectGuid,PatientState> patients;
std::mutex patientLock;
// The wounded deathguard lies in the barn from the player's first visit until A Steady Hand is turned in.
// Accepting the quest starts the rite on its own; leaving or fighting resets it, and it replays on return.
bool PatientPending(Player* p) {
    return Eligible(p) && p->IsInWorld() && p->IsAlive() && p->GetLevel()>=8 && Near(p,Barn,30.0f) && !p->GetQuestRewardStatus(HealQuest);
}
bool WitnessReady(Player* p) {
    return PatientPending(p) && p->GetQuestStatus(HealQuest)==QUEST_STATUS_INCOMPLETE && !p->GetReqKillOrCastCurrentCount(HealQuest,Patient) &&
        !p->IsInCombat() && !p->IsMounted();
}
bool PersonalPatient(Player* p,Creature* c,PatientState const& s) {
    return c && c->GetEntry()==Patient && s.actor==c->GetGUID() && c->ToTempSummon() &&
        c->ToTempSummon()->GetSummonerGUID()==p->GetGUID() && s.phase==p->GetPhaseMask() && (p->GetPhaseMask()&c->GetPhaseMask());
}
void PatientCleanup(Player* p) {
    std::lock_guard<std::mutex> l(patientLock);auto it=patients.find(p->GetGUID());
    if(it!=patients.end()){Remove(p,it->second.actor);patients.erase(it);}
}
// The director's spot in the barn, in front of Elenora (2.7.1).
constexpr ActorPosition PatientSpot{Patient,2838.2573f,413.27515f,20.908602f,2.8389297f};
Creature* SpawnPatient(Player* p,Creature* /*nurse*/) {
    return p->SummonCreature(PatientSpot.entry,PatientSpot.x,PatientSpot.y,PatientSpot.z,PatientSpot.o,TEMPSUMMON_MANUAL_DESPAWN,0,nullptr,true);
}
void PatientTick(Player* p,uint32 diff) {
    if(p->getRace(true)!=RACE_UNDEAD_PLAYER || p->getClass()!=CLASS_PALADIN)return;
    std::lock_guard<std::mutex> l(patientLock);auto it=patients.find(p->GetGUID());
    auto reset=[&](){if(it!=patients.end()){Remove(p,it->second.actor);patients.erase(it);}};
    if(!PatientPending(p)){reset();return;}
    Creature* nurse=p->FindNearestCreature(Barn.entry,35.0f,true);
    if(!nurse){reset();return;}
    bool witnessed=p->GetQuestStatus(HealQuest)==QUEST_STATUS_COMPLETE;
    if(it==patients.end()) {
        Creature* c=SpawnPatient(p,nurse);
        if(!c)return;
        PatientState fresh{c->GetGUID(),p->GetPhaseMask(),0,0};
        if(!PersonalPatient(p,c,fresh) || c->GetMaxHealth()<4){c->DespawnOrUnsummon();return;}
        if(witnessed){c->SetCorpseDelay(3600);c->SetHealth(0);c->setDeathState(DeathState::JustDied);fresh.step=8;}
        else{c->SetHealth(std::max<uint32>(1,c->GetMaxHealth()/4));c->SetStandState(UNIT_STAND_STATE_KNEEL);}
        patients.emplace(p->GetGUID(),fresh);return;
    }
    auto& s=it->second;Creature* c=Find(p,s.actor);
    if(!PersonalPatient(p,c,s)){reset();return;}
    if(s.step==8)return;                                   // rite over; the body stays until the quest is turned in
    if(s.step==0) {
        if(!c->IsAlive()){reset();return;}
        // Starts by itself once the quest is accepted and the player is with them.
        if(WitnessReady(p) && p->IsWithinDistInMap(nurse,10.0f) && p->IsWithinLOSInMap(nurse)) {
            if(s.remaining==0){s.remaining=2500;return;}
            if(s.remaining>diff){s.remaining-=diff;return;}
            nurse->Say("Take his hand. I shall try to draw the Light to the wound.",LANG_UNIVERSAL);
            s.step=1;s.remaining=3500;
        } else s.remaining=0;
        return;
    }
    // Interrupted (left the barn, combat, abandoned): put him back as he was; the rite replays on return.
    if(!WitnessReady(p) || !p->IsWithinDistInMap(nurse,20.0f) || (s.step<=5 && !c->IsAlive()) || (s.step>=6 && c->IsAlive())){reset();return;}
    if(s.remaining>diff){s.remaining-=diff;return;}
    switch(s.step) {
    case 1:
        c->Say("I don't... need your... arngh, blasted Light!",LANG_UNIVERSAL);
        s.step=2;s.remaining=4000;break;
    case 2:
        nurse->Say("Hold still. I have you.",LANG_UNIVERSAL);
        // Cast for the visible rite, never require a healing callback for quest credit.
        // The patient's AI suppresses actual incoming heals. No global spell changes.
        nurse->CastSpell(c,HolyLight,true);
        s.step=3;s.remaining=2600;break;
    case 3:
        c->Say("It burns... stop! Stop!",LANG_UNIVERSAL);
        s.step=4;s.remaining=3000;break;
    case 4:
        nurse->Say("It's closing. I can feel it closing. Only a little longer, I promise you.",LANG_UNIVERSAL);
        nurse->CastSpell(c,HolyLight,true);
        s.step=5;s.remaining=2600;break;
    case 5:
        c->Say("Paladin... scum!",LANG_UNIVERSAL);
        c->SetCorpseDelay(3600);c->SetHealth(0);c->setDeathState(DeathState::JustDied);
        s.step=6;s.remaining=3200;break;
    case 6:
        nurse->Say("Can you hear me? ... No. No, I heard you. I heard you.",LANG_UNIVERSAL);
        s.step=7;s.remaining=4500;break;
    case 7:
        p->KilledMonsterCredit(Patient);
        s.step=8;break;
    default:reset();break;
    }
}
class ashes_patient_player : public PlayerScript {
public: ashes_patient_player():PlayerScript("ashes_patient_player"){}
    void OnPlayerUpdate(Player* p,uint32 diff) override {PatientTick(p,diff);}
    void OnPlayerBeforeLogout(Player* p) override {PatientCleanup(p);}
    bool OnPlayerBeforeTeleport(Player* p,uint32,float,float,float,float,uint32,Unit*) override {PatientCleanup(p);return true;}
};
class ashes_elenora_patient : public CreatureScript {
public: ashes_elenora_patient():CreatureScript("ashes_elenora_patient"){}
    struct AI : ScriptedAI {
        AI(Creature* c):ScriptedAI(c){}
        void DamageTaken(Unit*,uint32& damage,DamageEffectType,SpellSchoolMask) override {damage=0;}
        void HealReceived(Unit*,uint32& amount) override {amount=0;}
    };
    CreatureAI* GetAI(Creature* c) const override {return new AI(c);}
};
class ashes_elenora : public CreatureScript {
public: ashes_elenora():CreatureScript("ashes_elenora"){}
    // The rite starts on its own; Elenora keeps her native quests and greeting.
    bool OnGossipHello(Player*,Creature*) override {return false;}
};
}
void AddSC_ashes_introductions()
{
    new ashes_player();new ashes_gathering();new ashes_elenora();new ashes_patient_player();new ashes_elenora_patient();
}
