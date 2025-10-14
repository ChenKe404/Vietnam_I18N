#include <hack/patch.h>
#include <hack/hook.h>

std::map<std::string, std::string> g_subs_audio;	// 用于语音字幕存在判断
std::map<std::string, std::string> g_subs_bink;	// 用于过场电影字幕存在判断

BOOL __cdecl patch_available_resolution(int width, int height)
{
	return true;	// 原始游戏只支持640,800,1280宽度分辨率, 就是用这个函数过滤的, 现在让它直接返回true, 即不过滤
}
DEF_HOOK(0x0041972D, patch_available_resolution, false, H_available_resolution);

extern void patch_file();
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
	std::vector<std::string> ls;
	g_zip_loc.enumerate("subs_audio", ls);
	for (auto& it : ls)
	{
		auto name = it.substr(0, it.rfind('.'));
		g_subs_audio[name] = "subs_audio/" + it;
	}

	g_zip_loc.enumerate("subs_bink", ls);
	for (auto& it : ls)
	{
		auto name = it.substr(0, it.rfind('.'));
		std::transform(name.begin(), name.end(), name.begin(), ::tolower);
		g_subs_bink[name] = "subs_bink/" + it;
	}

	H_available_resolution.hook();

	patch_file();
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
