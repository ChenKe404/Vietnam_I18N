#ifndef GAME_FILE_CACHE2_H
#define GAME_FILE_CACHE2_H

#include <stdio.h>

struct CFileCache2
{
	void(__cdecl* cb)(int);
	char* pBuf;
	char* pBuf1;
	int field_C;
	int field_10;
	int field_14;
	int nSize;
	int field_1C;
	int field_20;
	int field_24;
	int field_28;
	int field_2C;
	FILE* file1;
	FILE* file;
	int field_38;
	int field_3C;
	int nFlag;
};

#endif // GAME_FILE_CACHE2_H