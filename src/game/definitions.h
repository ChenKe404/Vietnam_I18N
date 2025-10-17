#ifndef GAME_DEFINITION_H
#define GAME_DEFINITION_H

enum TextureFlag
{
	FL_TEXTURE_SQUARE = 0x20
};
using TextureFlags = int;

inline int snap_to_pixel_edge(double v)
{
	static int retv;
	__asm {
		fld v
		mov eax, 0x005A0708
		call eax
		mov retv, eax
	}
	return retv;
}

char* __cdecl DoRequestAllocate(int size, int a1);
double __cdecl XtoU(int x);
double __cdecl YtoV(int x);
int __cdecl StrHash(const char* str);
FILE* __cdecl fopen_h(const char* lpFileName, const char* mode);

template<class T>
T* RequestAllocate(int count, int a1) {
	return (T*)DoRequestAllocate(sizeof(T) * count, a1);
}

static inline bool FileExistsW(const wchar_t* filename) {
	_WIN32_FIND_DATAW data;
	auto hf = FindFirstFileW(filename, &data);
	if (hf == (HANDLE)-1)
		return false;
	FindClose(hf);
	return true;
}

#endif //!GAME_DEFINITION_H