#include "TextureManager.h"
#include <common/patch.h>

DEF_IMP(CTexturePage* CTextureManager::AddTexture(
	const char*, int
), 0x004DD2D3);

DEF_IMP(CTexturePage* CTextureManager::AddTexture(
	IDirect3DTexture9*,
	const char*,
	int
), 0x004DD1BA);