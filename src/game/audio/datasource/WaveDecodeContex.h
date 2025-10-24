#ifndef GAME_DATASOURCE_WAVE_DECODE_CONTEXT_H
#define GAME_DATASOURCE_WAVE_DECODE_CONTEXT_H

#include <stdio.h>

struct CWaveDecodeContext
{
	int nOriginSingleRemain;
	FILE* file;
	char* pOriginData;
	float field_C;
	float field_10;
	int field_14;
	float field_18;
	int bSingleChannel;
};

#endif //!GAME_DATASOURCE_WAVE_DECODE_CONTEXT_H
