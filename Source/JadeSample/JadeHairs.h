// Written by Tools/from-game/hair.mjs: the hairstyles and the hair colors.
#pragma once
#include "CoreMinimal.h"

namespace JadeHairs
{
	/** Scalp: how much the color of the hair shows on the skin below it. Shine: how rough a strand is. */
	struct FStyle { const TCHAR* Id; const TCHAR* Name; float Scalp; float Rough; };
	inline const FStyle Styles[] =
	{
		{ TEXT(""), TEXT("Own hair"), 0.f, 0.f },
		{ TEXT("waves"), TEXT("Long waves"), 0.55f, 0.46f },
		{ TEXT("ponytail"), TEXT("High ponytail"), 0.62f, 0.46f },
		{ TEXT("pigtails"), TEXT("Big pigtails"), 0.6f, 0.46f },
		{ TEXT("moon"), TEXT("Moon buns"), 0.62f, 0.46f },
		{ TEXT("bob"), TEXT("Bob with bangs"), 0.6f, 0.46f },
		{ TEXT("pixie"), TEXT("Pixie"), 0.66f, 0.46f },
		{ TEXT("braids"), TEXT("Two braids"), 0.6f, 0.46f },
		{ TEXT("buzz"), TEXT("Buzz cut"), 0.92f, 0.46f },
		{ TEXT("crop"), TEXT("Crop fade"), 0.93f, 0.46f },
		{ TEXT("slick"), TEXT("Slicked back"), 0.68f, 0.3f },
		{ TEXT("curls"), TEXT("Curls"), 0.62f, 0.46f },
		{ TEXT("bun"), TEXT("Top bun"), 0.62f, 0.46f },
	};
	struct FShade { const TCHAR* Name; FLinearColor Color; };
	inline const FShade Shades[] =
	{
		{ TEXT("Own color"), FLinearColor(0.f, 0.f, 0.f, 0.f) },
		{ TEXT("Black"), FLinearColor(0.004f, 0.0033f, 0.0037f, 1.f) },
		{ TEXT("Dark brown"), FLinearColor(0.0232f, 0.0103f, 0.006f, 1.f) },
		{ TEXT("Brown"), FLinearColor(0.0685f, 0.0262f, 0.0116f, 1.f) },
		{ TEXT("Chestnut"), FLinearColor(0.1119f, 0.0284f, 0.0103f, 1.f) },
		{ TEXT("Auburn"), FLinearColor(0.1946f, 0.0232f, 0.0086f, 1.f) },
		{ TEXT("Copper"), FLinearColor(0.3916f, 0.0648f, 0.0123f, 1.f) },
		{ TEXT("Honey"), FLinearColor(0.3916f, 0.1946f, 0.0561f, 1.f) },
		{ TEXT("Blonde"), FLinearColor(0.6308f, 0.4072f, 0.15f, 1.f) },
		{ TEXT("Platinum"), FLinearColor(0.7913f, 0.7157f, 0.5647f, 1.f) },
		{ TEXT("Silver"), FLinearColor(0.3968f, 0.4179f, 0.4508f, 1.f) },
		{ TEXT("Pink"), FLinearColor(0.7454f, 0.1221f, 0.3231f, 1.f) },
		{ TEXT("Red"), FLinearColor(0.4508f, 0.006f, 0.0123f, 1.f) },
		{ TEXT("Purple"), FLinearColor(0.1441f, 0.0356f, 0.3916f, 1.f) },
		{ TEXT("Blue"), FLinearColor(0.0137f, 0.0931f, 0.552f, 1.f) },
		{ TEXT("Teal"), FLinearColor(0.0048f, 0.2542f, 0.2384f, 1.f) },
		{ TEXT("Green"), FLinearColor(0.0437f, 0.2747f, 0.0423f, 1.f) },
	};
	/** Own: what color their own hair has. Hide: its surfaces. Cut: the surfaces of the body that end below the new skin; each has a twin with _cut at the end. */
	struct FHead { FLinearColor Own; const TCHAR* Hide; const TCHAR* Cut; };
	/** In the order of JadeMoves::Bodies. */
	inline const FHead Heads[] =
	{
		{ FLinearColor(0.5f, 0.13f, 0.21f), TEXT("jade_Jade_hair_strands jade_Jade_hair_under_layer"), TEXT("jade_body jade_Jade_eyelid_skin_from_original_albedo") },
		{ FLinearColor(0.0172f, 0.0145f, 0.0132f), TEXT("d_D_hair_strands d_D_hair_under_layer"), TEXT("d_D_body d_D_skin d_D_face_hair d_D_face d_D_skin_under_the_chin") },
		{ FLinearColor(0.0263f, 0.0188f, 0.0149f), TEXT("pixels_Pixels_hair_strands pixels_Pixels_hair_under_layer"), TEXT("pixels_Pixels_body pixels_Pixels_skin pixels_Pixels_face pixels_Pixels_face_hair") },
		{ FLinearColor(0.0511f, 0.0278f, 0.0176f), TEXT("robin_Robin_hair_strands robin_Robin_hair_under_layer"), TEXT("robin_Robin_skin robin_Robin_face robin_Robin_face_hair robin_Robin_body robin_Robin_below_the_hair robin_Robin_skin_under_the_chin") },
	};
}
