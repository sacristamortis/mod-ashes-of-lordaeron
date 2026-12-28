#pragma once
class Player;
// World stages shared with the scene engine (ashes_world_stage.cpp).
namespace Ashes::Stage
{
// The city breaks loose: the dome and the last anchor leave this player's client at once, with a flash of light.
// The stage itself follows when the quest's objective is credited.
void Rise(Player* p);
// The scene was broken off before that. Everything comes back.
void Settle(Player* p);
// The city over the crater (2.9.2). Ready: the client loads it, out of sight. Rise starts it, Vanish ends it behind a
// second flash, Drop takes it away at once. Show plays all of it without a quest (.ashes city).
void Ready(Player* p);
void Vanish(Player* p);
void Drop(Player* p);
bool Show(Player* p);
// Middle of the dome over Dalaran.
constexpr float DalaranX = 273.0f, DalaranY = 362.98f;
}
