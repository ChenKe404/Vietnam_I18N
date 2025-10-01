#include <game/global.h>
#include <game/TextRender.h>
#include <game/SpriteRender.h>
#include <hack/patch.h>
#include <hack/hook.h>
#include "font.h"

struct Re_TextRender : public CTextRender
{
	CFont* _fnt;
	bool _loaded;

	void* constructor(
		uint16_t** CharIdTable,
		int nBlockSize,
		int nBlcoks
	)
	{
		auto ret = H_constructor(this, CharIdTable, nBlockSize, nBlcoks);
		_fnt = new CFont;
		_loaded = false;
		return ret;
	}
	DEF_HOOKMEM(0x004C9ACC, &Re_TextRender::constructor, false, H_constructor);

	void destructor()
	{
		H_destructor(this);
		delete _fnt;
	}
	DEF_HOOKMEM(0x004C96AC, &Re_TextRender::destructor, false, H_destructor);

	int GetIDW(wchar_t c)
	{
		return _fnt->id(c);
		//return H_GetIDW(this, c);
		//return ret;
	}
	DEF_HOOKMEM(0x004C9417, &Re_TextRender::GetIDW, false, H_GetIDW);

	bool Load(
		const char* lpFileName,
		const char* aSymbolChars
	)
	{
		//auto ret = H_Load(this, lpFileName, aSymbolChars);
		bool ret = false;

		auto load = [this](const char* name) {
			auto path = g_loc_dir + name;
			return _fnt->load(path.c_str(), g_d3d9_dev);
		};

		if (equal(lpFileName, "font_m.krn"))
			ret = load("font_m.ckf");
		else if (equal(lpFileName, "font_m_hi.krn"))
			ret = load("font_m_hi.ckf");

		else if (equal(lpFileName, "font_s.krn"))
			ret = load("font_s.ckf");
		else if (equal(lpFileName, "font_s_hi.krn"))
			ret = load("font_s_hi.ckf");

		else if (equal(lpFileName, "font_l.krn"))
			ret = load("font_l.ckf");
		else if (equal(lpFileName, "font_l_hi.krn"))
			ret = load("font_l_hi.ckf");
		else
			return  H_Load(this, lpFileName, aSymbolChars);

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

void* __cdecl patch_RequestAllocate01(int size, int a1)
{
	using Fx = void*(*)(int, int);
	return Fx(0x0052BB5A)(sizeof(Re_TextRender), a1);
}

void patch_text_render()
{
	using namespace ck;
	Re_TextRender::H_constructor.hook();
	Re_TextRender::H_destructor.hook();
	Re_TextRender::H_GetIDW.hook();
	Re_TextRender::H_Load.hook();
	Re_TextRender::H_Bind.hook();

	write_op(0x00429658, patch_RequestAllocate01, OP_CALL);

	write_op(0x004309EB, patch_RequestAllocate01, OP_CALL);
	write_op(0x00430AE3, patch_RequestAllocate01, OP_CALL);
	write_op(0x00430BDC, patch_RequestAllocate01, OP_CALL);
}