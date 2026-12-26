// Written by Tools/from-game/jade.mjs: the recorded movements and their measures. Metres per two steps, centimetres per second, seconds.
#pragma once
#include "CoreMinimal.h"

namespace JadeMoves
{
	inline const TCHAR* const Names[] = { TEXT("idle"), TEXT("walk"), TEXT("sprint"), TEXT("crouch"), TEXT("crouchwalk"), TEXT("jump"), TEXT("leap"), TEXT("rifle_idle"), TEXT("rifle_walk"), TEXT("rifle_sprint"), TEXT("rifle_aim"), TEXT("rifle_back"), TEXT("rifle_left"), TEXT("rifle_right"), TEXT("rifle_crouch"), TEXT("rifle_crouchwalk"), TEXT("eyes_idle"), TEXT("eyes_walk"), TEXT("eyes_sprint"), TEXT("eyes_aim"), TEXT("jog_back"), TEXT("jog_left"), TEXT("jog_right"), TEXT("sit") };
	inline constexpr float WalkMetres = 1.1500f, SprintMetres = 3.0531f, LowMetres = 0.9200f, JogBackMetres = 1.2904f, JogSideMetres = 1.1204f;
	inline constexpr float WalkSpeed = 108.9000f, SprintSpeed = 540.8000f;
	inline constexpr float JumpUp = 0.1210f, JumpDown = 0.7130f, LeapUp = 0.0280f, LeapDown = 0.5800f;
	inline constexpr float SteerFrom = -0.5600f, SteerTo = 0.4800f;
}
