#pragma once
#include "Player.h"
#include "Creature.h"
#include "ObjectAccessor.h"
#include "TemporarySummon.h"
#include <cmath>
namespace Ashes::PersonalActors {
struct ActorPosition { uint32 entry; float x,y,z,o; };
inline bool Near(Player* p, ActorPosition const& a, float range)
{
    if (!p->IsInWorld() || p->GetMapId() != 0) return false;
    float dx=p->GetPositionX()-a.x, dy=p->GetPositionY()-a.y, dz=p->GetPositionZ()-a.z;
    return dx*dx+dy*dy+dz*dz <= range*range && std::abs(dz)<2.5f;
}
inline Creature* Find(Player* p, ObjectGuid const& g)
{
    return g && p->IsInWorld() ? ObjectAccessor::GetCreature(*p,g) : nullptr;
}
inline void Remove(Player* p, ObjectGuid& guid)
{
    if (Creature* c=Find(p,guid)) c->DespawnOrUnsummon();
    guid.Clear();
}
inline Creature* Spawn(Player* p, ActorPosition const& a, uint32 ttl)
{
    // Pinned SmartScript.cpp uses this exact coordinate overload with personalSpawn=true.
    return p->SummonCreature(a.entry,a.x,a.y,a.z,a.o,TEMPSUMMON_TIMED_DESPAWN,ttl,nullptr,true);
}
}
