#include "definitions.h"
#include <hack/patch.h>
#include "global.h"
#include "game/render/TextRender.h"

using namespace ck;

CVertex*& g_pVertexStreamZeroData = make_global<CVertex*>(0x007254E8);
uint16_t*& g_IndexData = make_global<uint16_t*>(0x007254EC);
IDirect3D9*& g_d3d9 = make_global<IDirect3D9*>(0x007229E4);
IDirect3DDevice9*& g_d3d9_dev = make_global<IDirect3DDevice9*>(0x007229E8);
CTextureManager*& g_mgr_texture = make_global<CTextureManager*>(0x0072550C);
CWaveDataDecoder& g_wave_decoder = make_global<CWaveDataDecoder>(0x006F6338);
CTextRender*& g_trdr_s = make_global<CTextRender*>(0x0070C630);
CTextRender*& g_trdr_m = make_global<CTextRender*>(0x0070C634);
CTextRender*& g_trdr_l = make_global<CTextRender*>(0x0070C638);
float& g_fTexWidth = make_global<float>(0x006F14F4);
float& g_fTexHeight = make_global<float>(0x006F14F8);


DEF_IMP(char* __cdecl DoRequestAllocate(
	int, int
), 0x0052BB92)

DEF_IMP(double __cdecl XtoU(
	int
), 0x004D6459)

DEF_IMP(double __cdecl YtoV(
	int
), 0x004D647A)

DEF_IMP(int __cdecl StrHash(
	const char*
), 0x0052D1F7)

DEF_IMP(FILE* __cdecl fopen_h(
	const char*, const char* mode
), 0x005A08B9)