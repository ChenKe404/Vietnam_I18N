#include <hack/patch.h>
#include <hack/hook.h>

std::map<std::string, std::string> g_files_sub;

BOOL __cdecl patch_available_resolution(int width, int height)
{
	return true;	// 原始游戏只支持640,800,1280宽度分辨率, 就是用这个函数过滤的, 现在让它直接返回true, 即不过滤
}
DEF_HOOK(0x0041972D, patch_available_resolution, false, H_available_resolution);

extern void patch_resolution();
extern void patch_dialog();
extern void patch_test();
extern void patch_text_render();
extern void patch_sprite_render();
extern void patch_text();
extern void patch_bink();
extern void patch_audio();
extern void patch_render();

void patch()
{
	//205630945  205630947  121689425
	g_files_sub["121689425"] = "I:/Vietnam_I18N/out/debug/i18n/zh-cn/121689425.cksub";

	H_available_resolution.hook();

	patch_resolution();
	patch_dialog();
	patch_test();
	patch_text_render();
	patch_sprite_render();
	patch_text();
	patch_bink();
	patch_audio();
	patch_render();
}
