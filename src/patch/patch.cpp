#include "common/patch.h"
#include "hook/hook.h"

BOOL __cdecl patch_available_resolution(int width, int height)
{
	return true;	// 原始游戏只支持640,800,1280宽度分辨率, 就是用这个函数过滤的, 现在让它直接返回true, 即不过滤
}
DEF_HOOK(0x0041972D, patch_available_resolution, false, H_available_resolution);

extern void patch_resolution();
extern void patch_dialog();
extern void patch_test();
extern void patch_text_render();
extern void sprite_text_render();
extern void patch_text();

void patch()
{
	H_available_resolution.rehook();

	patch_resolution();
	patch_dialog();
	patch_test();
	patch_text_render();
	sprite_text_render();
	patch_text();
}
