#ifndef PATCH_SPRITE_RENDER_H
#define PATCH_SPRITE_RENDER_H

#include <game/render/SpriteRender.h>
#include <hack/hook.h>
#include "../font.h"

struct Re_CSpriteRender : public CSpriteRender
{
	CFont* _fnt;
	bool _loaded;
	uint32_t _origin_size;	// 0:未知; 1:忽略; >1:高2位宽,低2位高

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

	//void UpdateUV();
	//DEF_HOOKMEM(0x004D7315, &Re_CSpriteRender::UpdateUV, false, H_UpdateUV)

	void UpdateUV_Begin();
	void UpdateUV_End();
};

#endif // !PATCH_SPRITE_RENDER_H
 