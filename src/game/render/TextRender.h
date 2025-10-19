#ifndef GAME_TEXTRENDER_H
#define GAME_TEXTRENDER_H

#include "SpriteRender.h"

struct CTextRender
{
	CSpriteRender* pRender;
	int field_4;
	int nCount;
	int nDefaultWidth;
	int field_10;
	int field_14;
	int nX;
	int nY;
	int field_20;
	int nSpacing;
	int bHiFont;
	uint16_t** CharIdTable;
	wchar_t nRow;
	int16_t field_32;
	int16_t field_34;
	int16_t field_36;
	int field_38;
	int field_3C;
	int16_t nCharCount;
	int16_t field_42;
	char* pKrnData;	// 字符水平偏移量数据, kerning
	BOOL bValid;	// 决定字符水平偏移是否有效
	int* pBitset;
	ARGB32 nColorOld;
	BOOL bColorFlag;
	int16_t field_58;
	int16_t field_5A;
	int bPaged;

	CTextRender(
		uint16_t** CharIdTable,
		int nBlockSize,
		int nBlcoks
	);
	~CTextRender();

	int GetID(char);
	int GetID(wchar_t);
	int16_t GetX();
	int16_t GetY();
	int GetScaleCharWidth(char c);
	int GetScaleCharWidth(wchar_t c);
	int SetColor(ARGB32 color);
	int SetOpacity(int opacity);

	bool Load(
		const char* lpFileName,
		const char* aSymbolChars
	);
	int Bind(
		CSpriteRender* render,
		int CharStart,
		int CharEnd,
		int nCharWidth,
		int a6,
		BOOL bIsHiFont,
		int a8
	);

	int16_t sub_4C95B2();

	double DrawTitleA(char* a2, RECT* rc, int a4, int a5, BOOL a5a);
	double DrawTitleW(const wchar_t* a2, RECT* rc, int a4, int a5, BOOL a5a);

	double DrawTextW(
		wchar_t* lpWstr,
		RECT* rc, int nAlign,
		int a5, int a6,
		int a7, RECT* rcText,
		char* a9, int bDraw, int a11
	);
};

#endif // !GAME_TEXTRENDER_H
