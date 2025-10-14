#include <string>
#include <fstream>
#include <vector>
#include <hack/patch.h>
#include <hack/hook.h>
#include "game/render/TextRender.h"

struct Fetch
{
	const wchar_t* patch_Fetch_Message(int a2)
	{
		//auto str = H_patch_Fetch_Message(this,a2);
		//OutputDebugStringW(str);
		//OutputDebugStringA("\n");
		//return str;
		return L"我Hello你";
	}
	DEF_HOOKMEM(0x0056BD30, &Fetch::patch_Fetch_Message, false, H_patch_Fetch_Message)
};

const wchar_t* sub_448C89(int a1, ...);
DEF_HOOK(0x00448C89, sub_448C89, false, H_sub_448C89);
const wchar_t* sub_448C89(int a1, ...)
{
	va_list va;
	va_start(va, a1);
	return H_sub_448C89(a1, va);
}

void _stdcall write_file(const char* fileName, const char** pBuffer, int remain)
{
	if (!strstr(fileName, "font"))
		return;
	std::string path("./output/");
	path.append(fileName);
	std::ofstream fo(path, std::ios::binary);
	if (!fo.is_open())
		return;
	auto buf = *pBuffer;
	int offset = 0;
	while (remain > 0)
	{
		auto size = remain >= 1024 ? 1024 : remain;
		fo.write(buf + offset, size);
		remain -= size;
		offset += size;
	}
	fo.close();
}

__declspec(noinline) __declspec(naked)
void patch_load_file()
{
	static const char* lpFileName;
	static char** pBuffer;
	static int len;
	_asm {
		push esi
		push[ebp + 0x0C]
		push dword ptr[ebp + 8]
		call write_file


		mov eax, [edi]
			and byte ptr[esi + eax], 0
				mov ecx, 0x005313E1
				jmp ecx
	}
}

struct Re_CSpriteRender
{

};

struct CFile
{
	int field_0;
	int field_4;
	char* pData;
	int field_C;
	int field_10;
	int field_14;
	int field_18;
	int field_1C;
	int nByteOffset;
	int field_24;
	int nByteStart;
	int nByteEnd;
	int field_30;
	int buffer;
	int field_38;
	int field_3C;
	int field_40;

	int Read(char* lpBuffer, unsigned int nBytes, int nCount)
	{
		auto count = H_Read(this, lpBuffer, nBytes, nCount);

		if (nBytes == 2)
		{
			uint16_t t = 0;
			for (int i = 0;i < count;++i)
			{
				memcpy(&t, lpBuffer + 2 * i, 2);
				int a = 0;
			}
		}
		else if (nBytes == 4)
		{
			uint32_t t = 0;
			for (int i = 0;i < count;++i)
			{
				memcpy(&t, lpBuffer + 4 * i, 4);
				int a = 0;
			}
		}
		else
		{
			//std::string tmp;
			//tmp.resize(nBytes);
			//memcpy(tmp.data(), lpBuffer, nBytes * count);
			//int a = 0;
		}

		return count;
	}
	DEF_HOOKMEM(0x00530293, &CFile::Read, false, H_Read);
};

int _ReadData(char* lpBuffer, unsigned int nByte, int nCount, CFile* hFile);
DEF_HOOK(0x00530382, _ReadData, false, H_ReadData)
int _ReadData(char* lpBuffer, unsigned int nByte, int nCount, CFile* hFile)
{
	auto ret = H_ReadData(lpBuffer, nByte, nCount, hFile);
	return ret;
}

CFile* _OpenFile(LPCSTR lpFileName, UINT flag);
DEF_HOOK(0x00531301, _OpenFile, false, H_OpenFile)
CFile* _OpenFile(LPCSTR lpFileName, UINT flag)
{
	auto ret = H_OpenFile(lpFileName, flag);
	auto size = ret->nByteEnd - ret->nByteStart;

	if (strstr(lpFileName, ".img"))
	{
		auto tmp = new char[512] {0};
		auto sz = H_ReadData(tmp, 284, 1, ret);
		sz = H_ReadData(tmp, 2, 1, ret);
		sz = H_ReadData(tmp, 1, 256, ret);
		write_file(lpFileName, (const char**) & tmp, size);
	}

	return ret;
}



void _stdcall load_font(CTextRender* that, const char* lpFileName, char* a4)
{
	OutputDebugStringA(lpFileName);
	OutputDebugStringA("\n");
	OutputDebugStringA("a4");

	auto cur = a4;
	for (int c = *cur; *cur; c = *cur)
	{
		++cur;
	}
}

__declspec(noinline) __declspec(naked)
void patch_load_font()
{
	static int addr = 0x004C9A57;
	_asm {
		test edi, edi
		mov[esi + 0x40], cx

		push[ebp + 0x0C]
		push dword ptr[ebp + 8]
		push ecx
		call load_font

		jmp addr
	}
}

unsigned int __cdecl sub_52D32F(const char* a1, int a2);
DEF_HOOK(0x0052D32F, sub_52D32F, false, H_sub_52D32F);
unsigned int __cdecl sub_52D32F(const char* a1, int a2)
{
	char tmp[512]{ 0 };
	memcpy(tmp, a1, a2);
	auto ret = H_sub_52D32F(a1, a2);
	sprintf(tmp, "ResID: %d, %s\n", ret, a1);
	OutputDebugStringA(tmp);

	return ret;
}

void patch_test()
{
	using namespace ck;
	//write_op(0x0042A9F9, patch_0, OP_JMP);
	//write_op(0x0042AA20, patch_1, OP_JMP);

	//Fetch::H_patch_Fetch_Message.rehook();

	//write_cmd(0x005313DB, patch_load_file, OP_JMP);
	//write_cmd(0x004C9A51, patch_load_font, OP_JMP);
	//H_sub_52D32F.hook();
}