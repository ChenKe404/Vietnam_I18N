#include <hack/patch.h>
#include <hack/hook.h>

ck::Text g_text;
static std::map<int, std::wstring> g_cache;
static std::mutex g_mtx;

struct Fetch
{
	const wchar_t* patch_Fetch_Message(int rid)
	{
		std::lock_guard<std::mutex> lck(g_mtx);

		auto it = g_cache.find(rid);
		if (it != g_cache.end())
			return it->second.c_str();

		auto str = H_patch_Fetch_Message(this, rid);
		auto grp = g_text.get();
		if (!grp) return str;
		std::string u8;
		wide_to_u8(str, u8);
		auto trs = grp->u8(u8.c_str());
		if (!trs) return str;
		auto& cached = g_cache[rid];
		u8_to_wide(trs, cached);

		return cached.c_str();
	}
	DEF_HOOKMEM(0x0056BD30, &Fetch::patch_Fetch_Message, false, H_patch_Fetch_Message)
};

void patch_text()
{
	Fetch::H_patch_Fetch_Message.hook();
}

inline int multi2wide(const char* multi, std::wstring& wide, UINT CP)
{
	int sz = MultiByteToWideChar(CP, 0, multi, -1, nullptr, 0);
	if (sz < 1) return 0;
	wide.resize(sz);
	auto ret = MultiByteToWideChar(CP, 0, multi, -1, wide.data(), sz);
	if (ret > 0) wide.resize(sz - 1);   // 输出不包括nul结尾
	return ret;
}

inline int wide2multi(const wchar_t* wide, std::string& multi, UINT CP)
{
	auto sz = WideCharToMultiByte(CP, 0, wide, -1, nullptr, 0, 0, 0);
	if (sz < 1) return 0;
	multi.resize(sz);
	auto ret = WideCharToMultiByte(CP, 0, wide, -1, multi.data(), sz, 0, 0);
	if (ret > 0) multi.resize(sz - 1);   // 输出不包括nul结尾
	return ret;
}

int u8_to_wide(const char* u8str, std::wstring& out)
{
	return multi2wide(u8str, out, CP_UTF8);
}

int wide_to_u8(const wchar_t* wide, std::string& out)
{
	return wide2multi(wide, out, CP_UTF8);
}