// Written by Tools/from-game/measures.mjs: the recorded movements and everybody's measures. Metres per two steps, centimetres per second, seconds.
#pragma once
#include "CoreMinimal.h"

namespace JadeMoves
{
	inline const TCHAR* const Names[] = { TEXT("idle"), TEXT("walk"), TEXT("sprint"), TEXT("crouch"), TEXT("crouchwalk"), TEXT("jump"), TEXT("leap"), TEXT("rifle_idle"), TEXT("rifle_walk"), TEXT("rifle_sprint"), TEXT("rifle_aim"), TEXT("rifle_back"), TEXT("rifle_left"), TEXT("rifle_right"), TEXT("rifle_crouch"), TEXT("rifle_crouchwalk"), TEXT("eyes_idle"), TEXT("eyes_walk"), TEXT("eyes_sprint"), TEXT("eyes_aim"), TEXT("jog_back"), TEXT("jog_left"), TEXT("jog_right"), TEXT("sit"), TEXT("car_mate"), TEXT("bike_ride"), TEXT("bike_still"), TEXT("bike_back"), TEXT("quad_ride"), TEXT("quad_back"), TEXT("pod_sit"), TEXT("pod_mate"), TEXT("copter_fly"), TEXT("copter_mate"), TEXT("rifle_load"), TEXT("pistol_idle"), TEXT("pistol_sprint"), TEXT("pistol_aim"), TEXT("pistol_load"), TEXT("sniper_idle"), TEXT("sniper_sprint"), TEXT("sniper_aim"), TEXT("sniper_bolt"), TEXT("sniper_load"), TEXT("knife_idle"), TEXT("knife_sprint"), TEXT("knife_away"), TEXT("knife_stab"), TEXT("plant"), TEXT("fist_idle"), TEXT("fist_left"), TEXT("fist_right"), TEXT("fist_big"), TEXT("eyes_rifle_load"), TEXT("eyes_pistol_idle"), TEXT("eyes_pistol_sprint"), TEXT("eyes_pistol_aim"), TEXT("eyes_pistol_load"), TEXT("eyes_sniper_idle"), TEXT("eyes_sniper_sprint"), TEXT("eyes_sniper_aim"), TEXT("eyes_sniper_bolt"), TEXT("eyes_sniper_load"), TEXT("eyes_knife_idle"), TEXT("eyes_knife_sprint"), TEXT("eyes_knife_away"), TEXT("eyes_knife_stab"), TEXT("eyes_plant"), TEXT("eyes_fist_idle"), TEXT("eyes_fist_left"), TEXT("eyes_fist_right"), TEXT("eyes_fist_big"), TEXT("low_sink"), TEXT("low_idle"), TEXT("low_walk"), TEXT("low_sprint"), TEXT("low_rise"), TEXT("low_dive"), TEXT("low_rifle_aim"), TEXT("low_pistol_aim"), TEXT("low_sniper_aim"), TEXT("low_drop"), TEXT("low_tuck"), TEXT("low_back"), TEXT("air_fall"), TEXT("air_dive"), TEXT("air_hang"), TEXT("air_hangleft"), TEXT("air_hangright"), TEXT("air_brake"), TEXT("air_fast"), TEXT("air_land"), TEXT("ten_ready"), TEXT("ten_run"), TEXT("ten_fore0"), TEXT("ten_fore1"), TEXT("ten_fore2"), TEXT("ten_back0"), TEXT("ten_back1"), TEXT("ten_back2"), TEXT("ten_fslice"), TEXT("ten_bslice"), TEXT("ten_over"), TEXT("ten_toss") };
	struct FBody { const TCHAR* Name; float Eyes, WalkMetres, SprintMetres, LowMetres, JogBackMetres, JogSideMetres, WalkSpeed, SprintSpeed, JumpUp, JumpDown, LeapUp, LeapDown, SteerFrom, SteerTo; };
	inline constexpr FBody Bodies[] =
	{
		{ TEXT("Jade"), 160.0000f, 1.1500f, 3.0531f, 0.9200f, 1.2904f, 1.1204f, 108.9000f, 540.8000f, 0.1210f, 0.7130f, 0.0280f, 0.5800f, -0.5600f, 0.4800f },
		{ TEXT("D"), 175.4000f, 1.1961f, 3.1399f, 0.9569f, 1.3422f, 1.1572f, 111.9000f, 546.8000f, 0.1500f, 0.7500f, 0.1500f, 0.7330f, -0.5600f, 0.4650f },
		{ TEXT("Pixels"), 160.0000f, 0.9834f, 2.5814f, 0.7867f, 1.1035f, 0.9514f, 92.0000f, 449.5000f, 0.1500f, 0.7500f, 0.1500f, 0.7330f, -0.5600f, 0.4010f },
		{ TEXT("Robin"), 159.6000f, 1.1123f, 2.9199f, 0.8898f, 1.2482f, 1.0761f, 104.0000f, 508.5000f, 0.1500f, 0.7500f, 0.1500f, 0.7330f, -0.5600f, 0.4340f },
	};
	inline constexpr float SprintSpeed = 540.8000f;   // everybody is equally fast
}
