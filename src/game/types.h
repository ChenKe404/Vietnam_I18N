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

struct CSprite
{
	int16_t iPage;
	int16_t field_2;
	int field_4;
	int16_t field_8;
	uint16_t nX;	// 纹理坐标x
	uint16_t nY;	// 纹理坐标y
	int16_t nWidth;
	int16_t nHeight;
	int16_t nXofs;
	int16_t nYofs;
	int16_t field_16;
	int nHash;
};

struct CSpriteInfo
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

#endif //! GAME_TYPES_H