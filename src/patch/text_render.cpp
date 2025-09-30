#include <hook/hook.h>
#include <game/SpriteRender.h>

struct Re_TextRender
{
	int GetIDW(wchar_t c)
	{
		auto ret = H_GetIDW(this, c);
		return ret;
	}
	DEF_HOOKMEM(0x004C9417, &Re_TextRender::GetIDW, false, H_GetIDW);

	bool Load(
		const char* lpFileName,
		const char* aSymbolChars
	)
	{
		auto ret = H_Load(this, lpFileName, aSymbolChars);
		return ret;
	}
	DEF_HOOKMEM(0x004C9A1C, &Re_TextRender::Load, false, H_Load);

	int Bind(
		CSpriteRender* render,
		int CharStart,
		int CharEnd,
		int nCharWidth,
		int a6,
		BOOL bIsHiFont,
		int a8
	)
	{
		auto ret = H_Bind(this, render, CharStart, CharEnd, nCharWidth, a6, bIsHiFont, a8);
		return ret;
	}
	DEF_HOOKMEM(0x004C96CC, &Re_TextRender::Bind, false, H_Bind);
};

void patch_text_render()
{
	Re_TextRender::H_GetIDW.rehook();
	Re_TextRender::H_Load.rehook();
	Re_TextRender::H_Bind.rehook();
}