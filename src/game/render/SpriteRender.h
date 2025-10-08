#ifndef GAME_SPRITERENDER_H
#define GAME_SPRITERENDER_H

#include "../types.h"
#include "../texture/TexturePage.h"

struct CSpriteRender
{
	CSpriteInfo* pInfo;
	CSprite* pSprites;
	RectF* pRects;
	CTexturePage** pPages;
	int field_10;
	float fOX;
	float fOY;
	float field_1C;
	BOOL bScaled;
	float fScaleH;
	float fScaleV;
	float flt_2C;
	float flt_30;
	float flt_34;
	float fOpacity;
	ARGB32 nColorOriginal;
	ARGB32 nColor;
	ARGB32 nColorOld;
	int field_48;
	int field_4C;
	int field_50;
	BOOL bLoaded;
	CSpriteRender* pOld;

	BOOL Read(
		LPCSTR lpName,
		int nFalg,
		float a4, 
		void* a5, 
		int a6
	);
};

#endif // !GAME_SPRITERENDER_H

