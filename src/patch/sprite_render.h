#ifndef PATCH_SPRITE_RENDER_H
#define PATCH_SPRITE_RENDER_H

#include <game/render/SpriteRender.h>
#include <hack/hook.h>
#include "../font.h"


struct Re_CSpriteRender : public CSpriteRender
{
	CFont* _fnt;

	Re_CSpriteRender* constructor(
		void* a2,
		void* a3,
		void* a4
	);
	DEF_HOOKMEM(0x004D66A3, &Re_CSpriteRender::constructor, false, H_constructor)

	BOOL Read(
		LPCSTR lpName,
		int nFalg,
		float a4,
		void* a5,
		int a6
	);
	DEF_HOOKMEM(0x004D6A36, &Re_CSpriteRender::Read, false, H_Read)

	BOOL Read1(
		LPCSTR lpName,
		int nFalg,
		float a4,
		void* a5,
		int a6
	);

	void UpdateUV_Begin();
	void UpdateUV_End();
};

#endif // !PATCH_SPRITE_RENDER_H
 