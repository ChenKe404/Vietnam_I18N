#ifndef PATCH_SPRITE_RENDER_H
#define PATCH_SPRITE_RENDER_H

#include <game/render/SpriteRender.h>
#include <hack/hook.h>
#include "../font.h"

struct Re_CSpriteRender : public CSpriteRender
{
	CFont* _fnt;
	bool _loaded;

	BOOL Read(
		LPCSTR lpName,
		int nFalg,
		float a4,
		void* a5,
		int a6
	);
	DEF_HOOKMEM(0x004D6A36, &Re_CSpriteRender::Read, false, H_Read)
};

#endif // !PATCH_SPRITE_RENDER_H
 