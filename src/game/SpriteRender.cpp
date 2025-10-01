#include "SpriteRender.h"
#include <hack/patch.h>

DEF_IMP(BOOL CSpriteRender::Read(
	LPCSTR,
	int,
	float,
	void*,
	int
), 0x004D6A36)