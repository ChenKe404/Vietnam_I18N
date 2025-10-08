#ifndef GAME_VIDEO_H
#define GAME_VIDEO_H

#include <bink.h>

struct CVideo
{
	int* vft;
	int nState;
	BOOL b_8;
	void(__cdecl* cb1)(int, int);
	int field_10;
	float flt_14;
	float flt_18;
	float flt_1C;
	float flt_20;
	int field_24;
	int field_28;
	int field_2C;
	int field_30;
	BOOL b_34;
	int field_38;
	BOOL b_3C;
	BINK* pBink;
	IDirect3DSurface9* pSurface;
	IDirect3DTexture9* pTexture;
	int nWidth;
	int nHeight;
	D3DSURFACE_DESC desc;
	int field_74;
	float fVolume;
};

#endif // GAME_VIDEO_H
