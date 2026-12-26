// Written by Tools/from-game/outfits.mjs: what hangs in everybody's wardrobe.
#pragma once
#include "CoreMinimal.h"

namespace JadeOutfits
{
	/** Dye: the clothes they came in, in another color. Hide: the surfaces of the body that an outfit brings along itself. Bag: what is put down when sitting. */
	struct FOutfit { const TCHAR* Id; const TCHAR* Name; int32 Dye; bool bSkirt; const TCHAR* Hide; const TCHAR* Bag; };
	inline const FOutfit Jade[] =
	{
		{ TEXT("own"), TEXT("Own clothes"), 0, false, TEXT(""), TEXT("") },
		{ TEXT("desert"), TEXT("Desert Ops"), 1, false, TEXT(""), TEXT("") },
		{ TEXT("arctic"), TEXT("Arctic Ops"), 2, false, TEXT(""), TEXT("") },
		{ TEXT("street"), TEXT("Moonlight"), 0, false, TEXT("jade_body jade_Jade_finger_skin jade_Jade_sleeve_cloth jade_Jade_cloth_inside"), TEXT("") },
		{ TEXT("racer"), TEXT("Flame Racer"), 0, false, TEXT("jade_body jade_Jade_finger_skin jade_Jade_sleeve_cloth jade_Jade_cloth_inside"), TEXT("") },
		{ TEXT("weekend"), TEXT("Seaside"), 0, false, TEXT("jade_body jade_Jade_finger_skin jade_Jade_sleeve_cloth jade_Jade_cloth_inside"), TEXT("") },
		{ TEXT("trail"), TEXT("Trailhead"), 0, false, TEXT("jade_body jade_Jade_finger_skin jade_Jade_sleeve_cloth jade_Jade_cloth_inside"), TEXT("") },
		{ TEXT("starry"), TEXT("Night Sky"), 0, false, TEXT("jade_body jade_Jade_finger_skin jade_Jade_sleeve_cloth jade_Jade_cloth_inside"), TEXT("") },
		{ TEXT("plaid"), TEXT("Plaid Pleats"), 0, true, TEXT("jade_body jade_Jade_finger_skin jade_Jade_sleeve_cloth jade_Jade_cloth_inside"), TEXT("") },
		{ TEXT("rose"), TEXT("Midnight Rose"), 0, true, TEXT("jade_body jade_Jade_finger_skin jade_Jade_sleeve_cloth jade_Jade_cloth_inside"), TEXT("") },
		{ TEXT("denim"), TEXT("Denim Days"), 0, true, TEXT("jade_body jade_Jade_finger_skin jade_Jade_sleeve_cloth jade_Jade_cloth_inside"), TEXT("") },
		{ TEXT("wine"), TEXT("Evening Wine"), 0, true, TEXT("jade_body jade_Jade_finger_skin jade_Jade_sleeve_cloth jade_Jade_cloth_inside"), TEXT("") },
		{ TEXT("office"), TEXT("City Lights"), 0, true, TEXT("jade_body jade_Jade_finger_skin jade_Jade_sleeve_cloth jade_Jade_cloth_inside"), TEXT("") },
		{ TEXT("snow"), TEXT("Snow Day"), 0, true, TEXT("jade_body jade_Jade_finger_skin jade_Jade_sleeve_cloth jade_Jade_cloth_inside"), TEXT("") },
		{ TEXT("court"), TEXT("Match Point"), 0, true, TEXT("jade_body jade_Jade_finger_skin jade_Jade_sleeve_cloth jade_Jade_cloth_inside"), TEXT("") },
		{ TEXT("sailor"), TEXT("Sailor Uniform"), 0, true, TEXT("jade_body jade_Jade_finger_skin jade_Jade_sleeve_cloth jade_Jade_cloth_inside"), TEXT("") },
		{ TEXT("bell"), TEXT("After Class"), 0, true, TEXT("jade_body jade_Jade_finger_skin jade_Jade_sleeve_cloth jade_Jade_cloth_inside"), TEXT("o_jade_bell_11_bag") },
		{ TEXT("mini"), TEXT("After Dark"), 0, true, TEXT("jade_body jade_Jade_finger_skin jade_Jade_sleeve_cloth jade_Jade_cloth_inside"), TEXT("") },
		{ TEXT("check"), TEXT("Check Mini"), 0, true, TEXT("jade_body jade_Jade_finger_skin jade_Jade_sleeve_cloth jade_Jade_cloth_inside"), TEXT("") },
	};
	inline const FOutfit D[] =
	{
		{ TEXT("own"), TEXT("Own clothes"), 0, false, TEXT(""), TEXT("") },
		{ TEXT("classic"), TEXT("Classic"), 0, false, TEXT("d_D_body d_D_skin"), TEXT("") },
		{ TEXT("varsity"), TEXT("Varsity"), 0, false, TEXT("d_D_body d_D_skin d_D_skin_under_the_chin"), TEXT("") },
		{ TEXT("lumber"), TEXT("Lumberjack"), 0, false, TEXT("d_D_body d_D_skin"), TEXT("") },
		{ TEXT("aloha"), TEXT("Aloha"), 0, false, TEXT("d_D_body d_D_skin"), TEXT("") },
		{ TEXT("bolt"), TEXT("Bolt Racer"), 0, false, TEXT("d_D_body d_D_skin d_D_skin_under_the_chin"), TEXT("") },
		{ TEXT("woodland"), TEXT("Woodland"), 0, false, TEXT("d_D_body d_D_skin d_D_skin_under_the_chin"), TEXT("") },
		{ TEXT("gym"), TEXT("Gym Day"), 0, false, TEXT("d_D_body d_D_skin"), TEXT("") },
		{ TEXT("kilt"), TEXT("Highland"), 0, true, TEXT("d_D_body d_D_skin"), TEXT("") },
		{ TEXT("hoops"), TEXT("Court King"), 0, false, TEXT("d_D_body d_D_skin"), TEXT("") },
		{ TEXT("beach"), TEXT("Beach Day"), 0, false, TEXT("d_D_body d_D_skin"), TEXT("") },
		{ TEXT("biker"), TEXT("Road Captain"), 0, false, TEXT("d_D_body d_D_skin"), TEXT("") },
		{ TEXT("fjord"), TEXT("Fisherman"), 0, false, TEXT("d_D_body d_D_skin d_D_skin_under_the_chin"), TEXT("") },
	};
	inline const FOutfit Pixels[] =
	{
		{ TEXT("own"), TEXT("Own clothes"), 0, false, TEXT(""), TEXT("") },
		{ TEXT("monster"), TEXT("High Score"), 0, false, TEXT("pixels_Pixels_body pixels_Pixels_skin pixels_Pixels_face pixels_Pixels_body_under_the_chin pixels_Pixels_skin_under_the_chin"), TEXT("") },
		{ TEXT("camo"), TEXT("Pixel Camo"), 0, false, TEXT("pixels_Pixels_body pixels_Pixels_skin pixels_Pixels_face pixels_Pixels_body_under_the_chin pixels_Pixels_skin_under_the_chin"), TEXT("") },
		{ TEXT("heart"), TEXT("Extra Life"), 0, false, TEXT("pixels_Pixels_body pixels_Pixels_skin pixels_Pixels_face pixels_Pixels_body_under_the_chin pixels_Pixels_skin_under_the_chin"), TEXT("") },
		{ TEXT("moss"), TEXT("Moss Flannel"), 0, false, TEXT("pixels_Pixels_body pixels_Pixels_skin pixels_Pixels_face pixels_Pixels_body_under_the_chin pixels_Pixels_skin_under_the_chin"), TEXT("") },
		{ TEXT("seventies"), TEXT("Seventies"), 0, false, TEXT("pixels_Pixels_body pixels_Pixels_skin pixels_Pixels_face pixels_Pixels_body_under_the_chin pixels_Pixels_skin_under_the_chin"), TEXT("") },
		{ TEXT("glitch"), TEXT("Night Shift"), 0, false, TEXT("pixels_Pixels_body pixels_Pixels_skin pixels_Pixels_face pixels_Pixels_body_under_the_chin pixels_Pixels_skin_under_the_chin"), TEXT("") },
		{ TEXT("denim"), TEXT("Double Denim"), 0, false, TEXT("pixels_Pixels_body pixels_Pixels_skin pixels_Pixels_face pixels_Pixels_body_under_the_chin pixels_Pixels_skin_under_the_chin"), TEXT("") },
		{ TEXT("summer"), TEXT("Summer LAN"), 0, false, TEXT("pixels_Pixels_body pixels_Pixels_skin pixels_Pixels_face pixels_Pixels_body_under_the_chin pixels_Pixels_skin_under_the_chin"), TEXT("") },
		{ TEXT("kilt"), TEXT("Night Kilt"), 0, true, TEXT("pixels_Pixels_body pixels_Pixels_skin pixels_Pixels_face pixels_Pixels_body_under_the_chin pixels_Pixels_skin_under_the_chin"), TEXT("") },
		{ TEXT("wizard"), TEXT("Pixel Wizard"), 0, true, TEXT("pixels_Pixels_body pixels_Pixels_skin pixels_Pixels_face pixels_Pixels_body_under_the_chin pixels_Pixels_skin_under_the_chin"), TEXT("") },
		{ TEXT("arcade"), TEXT("Arcade Jacket"), 0, false, TEXT("pixels_Pixels_body pixels_Pixels_skin pixels_Pixels_face pixels_Pixels_body_under_the_chin pixels_Pixels_skin_under_the_chin"), TEXT("") },
		{ TEXT("retro"), TEXT("Retro Stripe"), 0, false, TEXT("pixels_Pixels_body pixels_Pixels_skin pixels_Pixels_face pixels_Pixels_body_under_the_chin pixels_Pixels_skin_under_the_chin"), TEXT("") },
	};
	inline const FOutfit Robin[] =
	{
		{ TEXT("own"), TEXT("Own clothes"), 0, false, TEXT(""), TEXT("") },
		{ TEXT("cherry"), TEXT("Cherry Zip"), 3, false, TEXT(""), TEXT("") },
		{ TEXT("varsity"), TEXT("Team Robin"), 0, false, TEXT("robin_Robin_body robin_Robin_skin robin_Robin_nails robin_Robin_below_the_hair"), TEXT("") },
		{ TEXT("meadow"), TEXT("Meadow"), 0, false, TEXT("robin_Robin_body robin_Robin_skin robin_Robin_nails robin_Robin_below_the_hair"), TEXT("") },
		{ TEXT("breton"), TEXT("Harbor"), 0, false, TEXT("robin_Robin_body robin_Robin_skin robin_Robin_nails robin_Robin_below_the_hair"), TEXT("") },
		{ TEXT("autumn"), TEXT("Autumn"), 0, false, TEXT("robin_Robin_body robin_Robin_skin robin_Robin_nails robin_Robin_below_the_hair"), TEXT("") },
		{ TEXT("swirl"), TEXT("Lavender Swirl"), 0, false, TEXT("robin_Robin_body robin_Robin_skin robin_Robin_nails robin_Robin_below_the_hair"), TEXT("") },
		{ TEXT("denim"), TEXT("Blue Note"), 0, false, TEXT("robin_Robin_body robin_Robin_skin robin_Robin_nails robin_Robin_below_the_hair"), TEXT("") },
		{ TEXT("sunny"), TEXT("Sunflower"), 0, true, TEXT("robin_Robin_body robin_Robin_skin robin_Robin_nails robin_Robin_below_the_hair"), TEXT("") },
		{ TEXT("polka"), TEXT("Polka Swing"), 0, true, TEXT("robin_Robin_body robin_Robin_skin robin_Robin_nails robin_Robin_below_the_hair"), TEXT("") },
		{ TEXT("lilac"), TEXT("Lavender Pleats"), 0, true, TEXT("robin_Robin_body robin_Robin_skin robin_Robin_nails robin_Robin_below_the_hair"), TEXT("") },
		{ TEXT("boho"), TEXT("Wildflower"), 0, true, TEXT("robin_Robin_body robin_Robin_skin robin_Robin_nails robin_Robin_below_the_hair"), TEXT("") },
		{ TEXT("chestnut"), TEXT("Chestnut"), 0, true, TEXT("robin_Robin_body robin_Robin_skin robin_Robin_nails robin_Robin_below_the_hair"), TEXT("") },
		{ TEXT("picnic"), TEXT("Picnic"), 0, true, TEXT("robin_Robin_body robin_Robin_skin robin_Robin_nails robin_Robin_below_the_hair"), TEXT("") },
		{ TEXT("garden"), TEXT("Garden Party"), 0, true, TEXT("robin_Robin_body robin_Robin_skin robin_Robin_nails robin_Robin_below_the_hair"), TEXT("") },
		{ TEXT("boardwalk"), TEXT("Boardwalk"), 0, false, TEXT("robin_Robin_body robin_Robin_skin robin_Robin_nails robin_Robin_below_the_hair"), TEXT("") },
		{ TEXT("academy"), TEXT("Sakura Academy"), 0, true, TEXT("robin_Robin_body robin_Robin_skin robin_Robin_nails robin_Robin_below_the_hair"), TEXT("") },
		{ TEXT("bell"), TEXT("Last Bell"), 0, true, TEXT("robin_Robin_body robin_Robin_skin robin_Robin_nails robin_Robin_below_the_hair"), TEXT("o_robin_bell_11_bag") },
		{ TEXT("milk"), TEXT("Strawberry Milk"), 0, true, TEXT("robin_Robin_body robin_Robin_skin robin_Robin_nails robin_Robin_below_the_hair"), TEXT("") },
		{ TEXT("cola"), TEXT("Denim Mini"), 0, true, TEXT("robin_Robin_body robin_Robin_skin robin_Robin_nails robin_Robin_below_the_hair"), TEXT("") },
	};
	/** In the order of JadeMoves::Bodies. */
	inline TConstArrayView<FOutfit> Of(int32 Who)
	{
		switch (Who) { case 1: return D; case 2: return Pixels; case 3: return Robin; default: return Jade; }
	}
}
