#include <hack/patch.h>
#include <hack/hook.h>
#include "game/definitions.h"
#include "game/FileCache2.h"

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
			auto hash = (uint32_t)std::strtol(k.c_str(), &end, 16);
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

inline FILE* load_file(const std::string& filename) {
	auto path = g_loc_dir + filename;
	// 优先从本地化目录打开
	// 因为编译器版本差异, 必须使用游戏内标准库实现
	auto hf = fopen_h(path.c_str(), "rb");
	if (!hf)
	{
		path = g_res_dir + filename;
		hf = fopen_h(path.c_str(), "rb");
	}
	return hf;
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

void patch_file()
{
	using namespace ck;
	write_op(0x0052F95C, patch_StrHash, OP_JMP);
	Re_CFileCache2::H_Open.hook();
}