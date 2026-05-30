#include <game/global.h>
#include <game/render/TextRender.h>
#include <hack/patch.h>
#include "font.h"
#include "sprite_render.h"

extern Re_CSpriteRender* g_srdr_font_s;
extern Re_CSpriteRender* g_srdr_font_m;
extern Re_CSpriteRender* g_srdr_font_l;

struct Re_TextRender : public CTextRender
{
	CFont* _fnt;

	void* constructor(
		uint16_t** CharIdTable,
		int nBlockSize,
		int nBlcoks
	)
	{
		auto ret = H_constructor(this, CharIdTable, nBlockSize, nBlcoks);
		_fnt = nullptr;
		return ret;
	}
	DEF_HOOKMEM(0x004C9ACC, &Re_TextRender::constructor, false, H_constructor);

	int GetIDW(wchar_t c)
	{
		if(_fnt)
			return _fnt->id(c);
		return H_GetIDW(this, c);
	}
	DEF_HOOKMEM(0x004C9417, &Re_TextRender::GetIDW, false, H_GetIDW);

	bool Load(
		const char* lpFileName,
		const char* aSymbolChars
	)
	{
		// 禁用load, 否则游戏会使用从.krn读取到的原始字体字符水平偏移(kerning)
		// 导致字符布局不正确
		return false;
	}
	DEF_HOOKMEM(0x004C9A1C, &Re_TextRender::Load, false, H_Load);

	int Bind(
		CSpriteRender* render,
		int CharStart,
		int CharEnd,
		int nCharWidth,
		int nSpacing,
		BOOL bIsHiFont,
		int a8
	)
	{
		_fnt = nullptr;
		if (render == g_srdr_font_s)
			_fnt = g_srdr_font_s->_fnt;

		else if (render == g_srdr_font_m)
		{
			_fnt = g_srdr_font_m->_fnt;
			g_font_dwr.initialize(g_d3d9_dev);
			g_font_dwr.setFont(_fnt);
		}

		else if (render == g_srdr_font_l)
			_fnt = g_srdr_font_l->_fnt;

		if (_fnt)
			nSpacing = _fnt->header().spacingX;

		return H_Bind(this, render, CharStart, CharEnd, nCharWidth, nSpacing, bIsHiFont, a8);
	}
	DEF_HOOKMEM(0x004C96CC, &Re_TextRender::Bind, false, H_Bind);

	int GetCharWidthA(char c)
	{
		if (!_fnt)
			return H_GetCharWidthA(this, c);
		auto& ch = _fnt->c(c);
		return snap_to_pixel_edge(ch.xadvance * pRender->fScaleH);
	}
	DEF_HOOKMEM(0x004C994D, &Re_TextRender::GetCharWidthA, false, H_GetCharWidthA);

	double GetCharWidthW(wchar_t c)
	{
		if (!_fnt)
			return H_GetCharWidthW(this, c);
		auto& ch = _fnt->c(c);
		return ch.xadvance * pRender->fScaleH + nSpacing;
	}
	DEF_HOOKMEM(0x004C99D7, &Re_TextRender::GetCharWidthW, false, H_GetCharWidthW);

	double DrawTextW_2(
		wchar_t* lpWstr,
		RECT* rc, int nAlign,
		int a5, int a6,
		int a7, RECT* rcText,
		char* a9, int bDraw, int a11
	)
	{
		auto ret = H_DrawTextW_2(this, lpWstr, rc, nAlign, a5, a6, a7, rcText, a9, bDraw, a11);
		if (rcText)
			rcText->right += 2;	// 有些许宽度误差, 防止最后一个字在不该换行时换行
		return ret;
	}
	DEF_HOOKMEM(0x004CA6E6, &Re_TextRender::DrawTextW_2, false, H_DrawTextW_2);
};

void* __cdecl patch_RequestAllocate01(int size, int a1)
{
	using Fx = void*(*)(int, int);
	return Fx(0x0052BB5A)(sizeof(Re_TextRender), a1);
}

NAKED_FUNC_NOINLINE
void patch_DrawTitleW_0() {
	__asm {
		fnstsw  ax
		test ah, 5
		jnp short LOC_LOOP

		mov eax, 0x004CBBC7	// 跳出循环
		jmp eax
	LOC_LOOP:
		mov eax, 0x004CBB9C	// 继续循环
		jmp eax
	}
}

NAKED_FUNC_NOINLINE
void patch_DrawTitleW_1() {
	__asm {
		jz LOC_CONTINUE		// bx==0时跳转

		fld dword ptr[ebp + 0x8]
		fcomp dword ptr[ebp - 0x24]
		fnstsw ax
		test ah, 5
		jp LOC_CONTINUE		// fTextWidth >= fMaxWidth时跳转

		cmp bx, 10		// bx==\n时跳转
		jz LOC_CONTINUE

		mov eax, 0x004CBBF0
		jmp eax
	LOC_CONTINUE:
		mov eax, 0x004CBBFF
		jmp eax
	}
}

void patch_text_render()
{
	using namespace ck;
	Re_TextRender::H_constructor.hook();
	Re_TextRender::H_GetIDW.hook();
	Re_TextRender::H_Load.hook();
	Re_TextRender::H_Bind.hook();
	Re_TextRender::H_GetCharWidthA.hook();
	Re_TextRender::H_GetCharWidthW.hook();
	Re_TextRender::H_DrawTextW_2.hook();

	// 使DrawTextW_2能按字符换行, 防止中文没有空格分隔单词时换行布局异常
	char cmd[2] = { OP_JZ,0x49 };	// 跳转目标地址0x004CA933
	write_cmd(0x004CA8E8, cmd, 2);

	// 使DrawTitleW能按字符换行, 防止中文没有空格分隔单词时换行布局异常
	write_op(0x004CBBF8, patch_DrawTitleW_0, OP_JMP);
	write_op(0x004CBBE8, patch_DrawTitleW_1, OP_JMP);

	// 使游戏创建Re_TextRender对象
	write_op(0x00429658, patch_RequestAllocate01, OP_CALL);
	write_op(0x004309EB, patch_RequestAllocate01, OP_CALL);
	write_op(0x00430AE3, patch_RequestAllocate01, OP_CALL);
	write_op(0x00430BDC, patch_RequestAllocate01, OP_CALL);
}