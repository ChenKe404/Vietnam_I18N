#ifndef GAME_TYPES_H
#define GAME_TYPES_H

#include <d3d9.h>
#include "definitions.h"

using ARGB32 = int;

struct RectF
{
	double left;
	double top;
	double right;
	double bottom;
};

struct CVertex
{
	float x;
	float y;
	float z;
	float rhw;
	ARGB32 diffuse;
	float u;
	float v;
};

struct CSpriteInfo
{
	int16_t iPage;
	int16_t field_2;
	int field_4;
	int16_t field_8;
	uint16_t nX;
	uint16_t nY;
	int16_t nWidth;
	int16_t nHeight;
	int16_t nOX;
	int16_t nOY;
	int16_t field_16;
	int nHash;
};

struct CSpriteArray
{
	int16_t field_0;
	int16_t field_2;
	int16_t field_4;
	uint16_t nCountSprite;
	int16_t nColorDepth;
	int16_t nCountPage;
	char lpName[256];
	int field_10C;
	int field_110;
	int field_114;
	int field_118;
};

struct CTexturePage
{
	void* pTexture;
	int nHash;
	char* lpName;
	IDirect3DTexture9* pD3dTexture;
	int16_t field_10;
	int16_t field_12;
	uint32_t nWidth;
	uint32_t nHeight;
	int field_1C;
	int nIndex;
	int field_24;
	TextureFlags nFlag;
	int field_2C;
	int field_30;
	int field_34;
};



#endif //! GAME_TYPES_H