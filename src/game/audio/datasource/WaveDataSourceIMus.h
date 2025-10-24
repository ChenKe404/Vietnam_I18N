#ifndef GAME_SOUND_DATASOURCE_IMUS_H
#define GAME_SOUND_DATASOURCE_IMUS_H

#include "WaveDataSource.h"

struct CWaveDataSourceIMus	: public CWaveDataSource
{
	int nSampleRate;
	char* lpName;
	int pData;
	__int16 nBytePer;
	__int16 field_1E;
	int field_20;
	int field_24;

	virtual ~CWaveDataSourceIMus() = 0;
};

#endif //!GAME_SOUND_DATASOURCE_IMUS_H