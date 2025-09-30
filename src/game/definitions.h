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

#endif //!GAME_DEFINITION_H