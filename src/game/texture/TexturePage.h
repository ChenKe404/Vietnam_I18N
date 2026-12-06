#ifndef GAME_TEXTURE_PAGE_H
#define GAME_TEXTURE_PAGE_H

#include <d3d9.h>
#include "../definitions.h"

struct CTexturePage
{
	void* pTexture;
	int nHash;
	char* lpName;
	IDirect3DTexture9* pD3dTexture;
	__int16 field_10;
	__int16 field_12;
	uint32_t nWidth;
	uint32_t nHeight;
	int field_1C;
	int nIndex;
	int field_24;
	TextureFlags nFlag;
	int field_2C;
	int field_30;
	int field_34;

	void ReadTextureSize();
};


#endif //!GAME_TEXTURE_PAGE_H

