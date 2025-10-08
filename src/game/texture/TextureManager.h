#ifndef GAME_TEXTURE_MANAGER_H
#define GAME_TEXTURE_MANAGER_H

#include "TexturePage.h"
#include "../ListNode.h"

struct CTextureManager
{
	int field_0;
	int field_4;
	int nCount;
	ListNode<CTexturePage>* pPageList;
	int field_10;
	int field_14;
	BOOL bNotEmpty;

	CTexturePage* AddTexture(
		const char* lpName, int nFlag
	);
	CTexturePage* AddTexture(
		IDirect3DTexture9* pTex,
		const char* lpName,
		int nFlag
	);
};


#endif //!GAME_TEXTURE_MANAGER_H