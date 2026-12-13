#include <hack/patch.h>
#include <hack/hook.h>
#include "game/definitions.h"
#include "game/FileCache2.h"

/*
struct HashMap : std::map<uint32_t,std::string>
{
	HashMap()
	{
		std::ifstream fi;
		fi.open(g_module_dir + "hash.map");
		std::string line;
		char* end;
		while (std::getline(fi, line))
		{
			auto pos = line.find('|');
			if (pos == line.npos)
				continue;
			auto k = line.substr(0, pos);
			auto v = line.substr(pos + 1);
			trim(k);
			trim(v);
			auto hash = std::strtoul(k.c_str(), &end, 16);
			(*this)[hash] = v;
		}
	}

	~HashMap()
	{
		char tmp[64];
		std::ofstream fo;
		fo.open(g_module_dir + "hash.map");
		for (auto& it: *this)
		{
			snprintf(tmp, 64, "%x | ", it.first);
			fo.write(tmp, strlen(tmp));
			fo.write(it.second.c_str(), it.second.size());
			fo.write("\n", 1);
		}
		fo.close();
	}
};

static HashMap g_hash_map;
*/

inline wchar_t* __cdecl Re_CopyAnsiToWide(wchar_t* dst, const char* src) {
	std::wstring wstr;
	multi_to_wide(src, wstr, CP_ACP);
	auto len = std::min(wstr.size(), 255u);
	wcsncpy(dst, wstr.c_str(), len);
	if (len == 255)
		dst[254] = '\0';
	else
		dst[len] = '\0';
	return dst;
}
//DEF_HOOK(0x0052DB6C, Re_CopyAnsiToWide, true, H_CopyAnsiToWide)

inline char* __cdecl Re_CopyWideToAnsi(char* dst, const wchar_t* src) {
	std::string str;
	wide_to_multi(src, str, CP_ACP);
	auto len = std::min(str.size(), 255u);
	strncpy(dst, str.c_str(), len);
	if (len == 255)
		dst[254] = '\0';
	else
		dst[len] = '\0';
	return dst;
}
//DEF_HOOK(0x0052DBA2, Re_CopyWideToAnsi, true, H_CopyWideToAnsi)

/*
// 获取文件名和其对应的hash值
uint32_t __stdcall handle_hash(uint32_t hash,const char* filename)
{
	g_hash_map[hash] = filename;
	return hash;
}

NAKED_FUNC_NOINLINE
int patch_StrHash()
{
	static const char* filename;
	__asm {
		mov eax, [ebp + 8]
		mov filename, eax

		mov [ebp + 8], ebx
		mov eax, 0x0052F6D1
		call eax

		push eax
		mov eax, 0x00455D18
		call eax
		pop ecx
		pop ecx

		push filename
		push eax
		call handle_hash

		mov ecx, 0x0052F96C
		jmp ecx
	}
}
*/

inline FILE* load_file(const std::string& filename) {
	std::string path;
	if (!query_file(path, filename.c_str()))
		return fopen_h(filename.c_str(), "rb");
	// 优先从本地化目录打开
	// 因为编译器版本差异, 必须使用游戏内标准库实现
	auto hf = fopen_h(path.c_str(), "rb");
	if (hf) return hf;
	return fopen_h(filename.c_str(), "rb");
}

struct Re_CFileCache2 : public CFileCache2
{
	BOOL Open(char* lpName) {
		std::string name = lpName;
		std::replace(name.begin(), name.end(), '\\', '/');
		auto pos = name.rfind('/');
		if (pos != name.npos)
			name = name.substr(pos + 1);
		FILE* hf = nullptr;
		if (is_wide_screen())	// 加载适用宽屏的文件
			hf = load_file("wide_" + name);
		if (!hf)	// 加载通用的文件
			hf = load_file(name);
		if (hf)
		{
			this->nFlag = 0;
			this->file = hf;
			this->field_20 = 0;
			this->field_1C = 0;
			this->field_10 = 0;
			this->field_2C = 0x7FFFFFFF;
			this->field_28 = 0;
			this->field_24 = 0;
			this->field_14 = 0;
			return TRUE;
		}

		return H_Open(this,lpName);
	}
	DEF_HOOKMEM(0x0052F8BB, &Re_CFileCache2::Open, false, H_Open)
};

// 存档时计算存档名称
const wchar_t path_illegal[] = L"\\/|*\"<>|";
wchar_t* __stdcall new_save_name_0(wchar_t* buffer) {
	const auto len = wcslen(buffer);
	for (int i = 0;i < len;++i)
	{
		auto& c = buffer[i];
		for (auto& ci : path_illegal)
		{
			if (c == ci)
			{
				c = '_';
				break;
			}
		}
	}
	if (FileExistsW((std::wstring(buffer) + L".sav").c_str()))
	{
		wchar_t tmp[260];
		int n = 0;
		do
		{
			swprintf(tmp, L"%s %d.sav", buffer, ++n);
		} while (n < 55 && FileExistsW(tmp));
		std::wstring_view sv(tmp);
		auto len = std::min(sv.size(), 260u);
		auto pos = sv.rfind('.');
		if (pos != sv.npos && pos < len)
			len = pos;
		wcsncpy(buffer, sv.substr(0, pos).data(), len);	// 存档名称不需要后缀
	}

	return buffer;
}

// 保存游戏时创建文件句柄
FILE* __stdcall new_save_name_1(wchar_t* filename) {
	std::string ansi;
	wide_to_multi(filename, ansi, CP_ACP);
	ansi.append(".sav");
	return fopen_h(ansi.c_str(), "wb");
}

NAKED_FUNC_NOINLINE
void patch_save_name_0() {
	__asm {
		push ebx
		call new_save_name_0
		mov ecx, 0x00433FEF
		jmp ecx
	}
}

NAKED_FUNC_NOINLINE
void patch_save_name_1() {
	__asm {
		call new_save_name_1
		mov esi, eax
		test esi, esi
		mov ecx, 0x0041311E
		jmp ecx
	}
}

void patch_file()
{
	using namespace ck;
	//write_op(0x0052F95C, patch_StrHash, OP_JMP);
	write_op(0x00433F1A, patch_save_name_0, OP_JMP);
	write_op(0x004130E3, patch_save_name_1, OP_JMP);
	// 读取存档文件列表排序时需要
	write_op(0x0046C9B3, Re_CopyWideToAnsi, OP_CALL);
	// 读取存档文件名时转换为宽字符串
	write_op(0x0046CA30, Re_CopyAnsiToWide, OP_CALL);
	write_op(0x0046CA58, Re_CopyAnsiToWide, OP_CALL);
	// 读取存档文件名时检查文件是否存在需要转换为多字节
	write_op(0x00463E6D, Re_CopyWideToAnsi, OP_CALL);
	// 点击存档进行加载
	write_op(0x004131A8, Re_CopyWideToAnsi, OP_CALL);
	Re_CFileCache2::H_Open.hook();
}