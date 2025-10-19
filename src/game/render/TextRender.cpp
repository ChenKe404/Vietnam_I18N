#include "TextRender.h"
#include <hack/patch.h>

DEF_IMP(CTextRender::CTextRender(
	uint16_t**,
	int,
	int
), 0x004C9ACC)

DEF_IMP(CTextRender::~CTextRender(
), 0x004C96AC)

DEF_IMP(int CTextRender::GetID(
	char
), 0x004C96BD)

DEF_IMP(int CTextRender::GetID(
	wchar_t
), 0x004C9417)

DEF_IMP(int16_t CTextRender::GetX(
), 0x004C95B7)

DEF_IMP(int16_t CTextRender::GetY(
), 0x004C95AD)

DEF_IMP(int CTextRender::GetScaleCharWidth(
	char
), 0x004C994D)

DEF_IMP(int CTextRender::GetScaleCharWidth(
	wchar_t
), 0x004C99D7)

DEF_IMP(int CTextRender::SetColor(
	ARGB32
), 0x004C9433)

DEF_IMP(int CTextRender::SetOpacity(
	int
), 0x004C9443)

DEF_IMP(bool CTextRender::Load(
	const char*,
	const char*
), 0x004C9A1C)

DEF_IMP(int CTextRender::Bind(
	CSpriteRender*,
	int,
	int,
	int,
	int,
	BOOL,
	int
), 0x004C96CC)

DEF_IMP(int16_t CTextRender::sub_4C95B2(
), 0x004C95B2)


DEF_IMP(double CTextRender::DrawTitleA(
	char* a2, RECT* rc, 
	int a4, int a5, BOOL a5a
), 0x004CBD88 );

DEF_IMP(double CTextRender::DrawTitleW(
	const wchar_t* a2, RECT* rc,
	int a4, int a5, BOOL a5a
), 0x004CB9D9);

DEF_IMP(double CTextRender::DrawTextW(
	wchar_t* lpWstr,
	RECT* rc, int nAlign,
	int a5, int a6,
	int a7, RECT* rcText,
	char* a9, int bDraw, int a11
), 0x004CA6E6);