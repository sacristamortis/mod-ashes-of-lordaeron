// Made by content/r400.py. The ways themselves are rows of the client table TransportAnimation (patch-X).
#pragma once
#include "Define.h"
namespace Ashes::Arrival
{
struct Flight { uint32 entry, rest, over; };   // object, milliseconds to its rest, and to the chapel
constexpr Flight Flights[] = { {9600345, 130000, 65705} };
constexpr uint32 Stands = 9600347, Hold = 9600348, Necropolis = 9600349, NecropolisDisplay = 6678, HoldDisplay = 9706, NaxxDisplay = 6637;
constexpr float Chapel[] = {2301.9000f, -5346.3000f, 205.0000f};
constexpr float Rest[] = {3067.1000f, -3533.4000f, 231.9000f};
constexpr float Sea = 5.2686f;
}
