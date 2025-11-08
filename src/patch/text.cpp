#include <hack/patch.h>
#include <hack/hook.h>
#include <game/definitions.h>
#include <game/render/TextRender.h>

ck::Text g_text;
static std::map<std::wstring, std::wstring> g_cache;
static std::mutex g_mtx;

struct Fetch
{
	const wchar_t* patch_Fetch_Message(int rid)
	{
		// WARNING: 相同rid在每一块对应的字符串可能不同
		auto str = H_patch_Fetch_Message(this, rid);
		auto grp = g_text.get();
		if (!grp) return str;

		std::lock_guard<std::mutex> lck(g_mtx);
		auto it = g_cache.find(str);
		if (it != g_cache.end())
			return it->second.c_str();

		std::string u8;
		wide_to_u8(str, u8);
		auto trs = grp->u8(u8.c_str());
		if (!trs) return str;
		auto& loc = g_cache[str];
		u8_to_wide(trs, loc);

		return loc.c_str();
	}
	DEF_HOOKMEM(0x0056BD30, &Fetch::patch_Fetch_Message, false, H_patch_Fetch_Message)

	const char* GetRoleNameA(BOOL lower);

	const wchar_t* GetRoleNameW(BOOL lower) {
		const auto ret = GetRoleNameA(lower);
		std::string name(ret);
		std::transform(name.begin(), name.end(), name.begin(), ::toupper);
		static std::map<std::string, std::wstring> map;
		auto iter = map.find(name);
		if (iter != map.end())
			return iter->second.c_str();
		auto str = g_text.u8(name.c_str());
		if (!str) return (wchar_t*)ret;
		std::wstring& wstr = map[name];
		u8_to_wide(str, wstr);
		return wstr.c_str();
	}
};
DEF_IMP(const char* Fetch::GetRoleNameA(
	BOOL
), 0x0048AA89);

int patch_wsprintf(wchar_t* buffer, const wchar_t* fmt, const wchar_t* a, const wchar_t* b) {
	return swprintf(buffer, L"%s %s", a, b);
}

int patch_wsprintf_1(wchar_t* buffer, const wchar_t* fmt, const char* a, const wchar_t* b) {
	auto name = g_text.u8(a, a);
	std::wstring wstr;
	u8_to_wide(name, wstr);
	return swprintf(buffer, L"%s : %s", wstr.c_str(), b);
}

int patch_wsprintf_2(wchar_t* buffer, const wchar_t* fmt, const char* a) {
	auto name = g_text.u8(a);
	if(!name) return swprintf(buffer, fmt, a);

	std::wstring _fmt(fmt),wstr;
	u8_to_wide(name, wstr);
	const auto len = _fmt.size();
	for (auto i = 0u;i < len;++i)
	{
		if (i > 0 && _fmt[i] == 'S' && _fmt[i - 1] == '%')	// %S -> %s
			_fmt[i] = 's';
	}
	return swprintf(buffer, _fmt.c_str(), wstr.c_str());
}

wchar_t* patch_CopyAnsiToWide(wchar_t* dst, const char* src) {
	auto name = g_text.u8(src, src);
	std::wstring wstr;
	u8_to_wide(name, wstr);
	wcscpy(dst, wstr.c_str());
	return dst;
}

void patch_text()
{
	using namespace ck;
	Fetch::H_patch_Fetch_Message.hook();
	auto fp = whatever_cast<void*>(&Fetch::GetRoleNameW);
	/* GetRoleName相关 */
	// 1
	write_op(0x00415B75, fp, OP_CALL);
	write_op(0x00415B8A, patch_wsprintf, OP_CALL);
	// 2
	write_op(0x00416190, fp, OP_CALL);
	write_op(0x0041619C, 0x004CB9D9, OP_CALL);
	// 3
	write_op(0x00420CCD, fp, OP_CALL);
	write_op(0x00420CEC, patch_wsprintf, OP_CALL);
	// 5
	write_op(0x0045F326, fp, OP_CALL);
	write_op(0x0045F332, wcscpy, OP_CALL);
	// 6
	write_op(0x00467B87, fp, OP_CALL);
	write_op(0x00467B93, wcscpy, OP_CALL);
	// 7
	write_op(0x0046D5C4, fp, OP_CALL);
	write_op(0x0046D5CB, wcscpy, OP_CALL);
	// 8
	write_op(0x0048AE64, patch_wsprintf_1, OP_CALL);	// 暗杀奖励角色名
	// 9
	write_op(0x00465DA0, patch_CopyAnsiToWide, OP_CALL);
	// 10
	write_op(0x0044E32C, patch_wsprintf_2, OP_CALL);
	// 11
	write_op(0x0043CEFC, patch_wsprintf_2, OP_CALL);
}

int multi2wide(const char* multi, std::wstring& wide, UINT CP)
{
	int sz = MultiByteToWideChar(CP, 0, multi, -1, nullptr, 0);
	if (sz < 1) return 0;
	wide.resize(sz);
	auto ret = MultiByteToWideChar(CP, 0, multi, -1, wide.data(), sz);
	if (ret > 0) wide.resize(sz - 1);   // 输出不包括nul结尾
	return ret;
}

int wide2multi(const wchar_t* wide, std::string& multi, UINT CP)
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