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
constexpr uint32 SceneQuest = 96012, HealQuest = 96010, Host = 9600103;
constexpr uint32 Required[] = {96001,96006,96007,96009,96010};
using namespace Ashes::PersonalActors;
struct SceneLine { uint32 speaker, delay, emote; char const* text; };
#include "ashes_scene_data.h"
struct State
{
    ObjectGuid field;
    std::array<ObjectGuid,5> actors{};
    bool running = false;
    uint32 next = 0, remaining = 0, poll = 0, phase = 0;
};
// Map threads can update different players simultaneously. No raw object pointer survives a tick.
std::map<ObjectGuid, State> states;
std::mutex stateLock;

bool Eligible(Player* p) { return p->getRace(true) == RACE_UNDEAD_PLAYER && p->getClass() == CLASS_PALADIN && p->IsAlive(); }
bool Ready(Player* p)
{
    if (!Eligible(p) || p->GetLevel() < 12 || p->GetQuestStatus(SceneQuest) != QUEST_STATUS_INCOMPLETE)
        return false;
    for (uint32 id : Required)
        if (!p->GetQuestRewardStatus(id)) return false;
    return true;
}
bool AtMeeting(Player* p) { return Near(p,Gathering[0],13.0f); }
void ResetScene(Player* p, State& s)
{
    for (ObjectGuid& g : s.actors) Remove(p,g);
    s.running=false; s.next=0; s.remaining=0;
}
bool AllPresent(Player* p, State const& s)
{
    for (auto const& g:s.actors) if (!Find(p,g)) return false;
    return true;
}
void Cleanup(Player* p)
{
    std::lock_guard<std::mutex> l(stateLock);
    auto it=states.find(p->GetGUID()); if(it==states.end()) return;
    Remove(p,it->second.field); ResetScene(p,it->second); states.erase(it);
}
void Tick(Player* p, uint32 diff)
{
    std::lock_guard<std::mutex> l(stateLock);
    auto it=states.find(p->GetGUID());
    // Allocate state only while relevant; leave all other races/classes and world areas alone.
    bool valid=Eligible(p) && p->GetMapId()==0 && p->IsInWorld();
    if (!valid)
    {
        if(it!=states.end()){Remove(p,it->second.field);ResetScene(p,it->second);states.erase(it);}return;
    }
    auto status=p->GetQuestStatus(96003);
    bool needField=Near(p,Field,24.0f) && (status==QUEST_STATUS_INCOMPLETE || status==QUEST_STATUS_COMPLETE || (p->GetQuestRewardStatus(96003) && p->GetQuestStatus(96004)==QUEST_STATUS_NONE && !p->GetQuestRewardStatus(96004)));
    bool needScene=Ready(p) && AtMeeting(p);
    if(!needField && !needScene && it==states.end())return;
    State& s=states[p->GetGUID()];
    // Personal actors inherit the phase at creation. Recreate them after a phase transition;
    // never alter the player's phase mask or continue a scene with stale actors.
    if(s.phase!=p->GetPhaseMask())
    {
        Remove(p,s.field); ResetScene(p,s); s.phase=p->GetPhaseMask(); s.poll=0;
    }
    if(!needField)Remove(p,s.field);
    if(!needScene)ResetScene(p,s);
    if(!needField && !needScene){states.erase(p->GetGUID());return;}
    if(s.poll<=diff)
    {
        s.poll=1000;
        if(needField && !Find(p,s.field))
        {
            s.field.Clear(); if(Creature* c=Spawn(p,Field,120000))s.field=c->GetGUID();
        }
        if(needScene && !AllPresent(p,s))
        {
            // Losing any actor mid-scene invalidates the run; no partial completion.
            ResetScene(p,s);
            for(std::size_t n=0;n<s.actors.size();++n)
            {
                Creature* c=Spawn(p,Gathering[n],180000);
                if(!c){ResetScene(p,s);break;}
                s.actors[n]=c->GetGUID();
            }
        }
    }
    else s.poll-=diff;
    if(!needScene || !s.running)return;
    if(!AllPresent(p,s) || p->IsInCombat() || !p->IsWithinLOSInMap(Find(p,s.actors[0]))) {ResetScene(p,s);return;}
    if(s.remaining>diff){s.remaining-=diff;return;}
    if(s.next==std::size(Lines))
    {
        // The last line has finished. The pinned PlayerQuest.cpp method is direct player credit,
        // unlike SmartAI action 33 which can reward a whole group. No other quest uses this entry.
        if(Ready(p))p->KilledMonsterCredit(Host);
        ResetScene(p,s);return;
    }
    SceneLine const& line=Lines[s.next++];std::string text=line.text;
    for (std::size_t n=text.find("$n");n!=std::string::npos;n=text.find("$n",n+p->GetName().size()))text.replace(n,2,p->GetName());
    Creature* speaker=Find(p,s.actors[line.speaker]);
    speaker->Say(text,LANG_UNIVERSAL);
    if(line.emote)speaker->HandleEmoteCommand(line.emote);   // one-shot gesture; never changes the scene state
    s.remaining=line.delay;
}

class ashes_player : public PlayerScript
{
public:
    ashes_player():PlayerScript("ashes_intro_player"){}
    void OnPlayerUpdate(Player* p,uint32 diff) override {Tick(p,diff);}
    void OnPlayerBeforeLogout(Player* p) override {Cleanup(p);}
    bool OnPlayerBeforeTeleport(Player* p,uint32,float,float,float,float,uint32,Unit*) override {Cleanup(p);return true;}
};
class ashes_gathering : public CreatureScript
{
public:
    ashes_gathering():CreatureScript("ashes_gathering"){}
    bool OnGossipHello(Player* p, Creature* c) override
    {
        std::lock_guard<std::mutex> l(stateLock);
        auto it=states.find(p->GetGUID());
        if(it==states.end() || !Ready(p) || !AtMeeting(p) || it->second.actors[0]!=c->GetGUID() || !AllPresent(p,it->second))return true;
        if(!it->second.running && !p->IsInCombat())AddGossipItemFor(p,GOSSIP_ICON_CHAT,"Everyone is here, Brother Aldric. Say your oath.",GOSSIP_SENDER_MAIN,GOSSIP_ACTION_INFO_DEF+1);
        SendGossipMenuFor(p,p->GetGossipTextId(c),c->GetGUID());return true;
    }
    bool OnGossipSelect(Player* p,Creature* c,uint32 sender,uint32 action) override
    {
        CloseGossipMenuFor(p);
        std::lock_guard<std::mutex> l(stateLock);
        auto it=states.find(p->GetGUID());
        if(it==states.end() || sender!=GOSSIP_SENDER_MAIN || action!=GOSSIP_ACTION_INFO_DEF+1 || !Ready(p) || !AtMeeting(p) || p->IsInCombat())return true;
        State& s=it->second;
        if(s.actors[0]!=c->GetGUID() || s.running || !AllPresent(p,s) || !p->IsWithinDistInMap(c,5.0f) || !p->IsWithinLOSInMap(c))return true;
        s.running=true;s.next=0;s.remaining=1000;return true;
    }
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
        c->Say("If you can get this arm working, sister, I shall count myself fortunate.",LANG_UNIVERSAL);
        s.step=2;s.remaining=4000;break;
    case 2:
        nurse->Say("Hold still. I have you.",LANG_UNIVERSAL);
        // Cast for the visible rite, never require a healing callback for quest credit.
        // The patient's AI suppresses actual incoming heals. No global spell changes.
        nurse->CastSpell(c,HolyLight,true);
        s.step=3;s.remaining=2600;break;
    case 3:
        c->Say("It burns... it's like the crypt fire. Sister, stop!",LANG_UNIVERSAL);
        s.step=4;s.remaining=3000;break;
    case 4:
        nurse->Say("It's closing. I can feel it closing. Only a little longer, I promise you.",LANG_UNIVERSAL);
        nurse->CastSpell(c,HolyLight,true);
        s.step=5;s.remaining=2600;break;
    case 5:
        c->Say("Please...",LANG_UNIVERSAL);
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
