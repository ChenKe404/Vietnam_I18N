#ifndef GAME_SOUND_DATASOURCE_IMUS_H
#define GAME_SOUND_DATASOURCE_IMUS_H

#include "WaveDataSource.h"

struct CWaveDataSourceIMus	: public CWaveDataSource
{
	int field_18;
	__int16 field_1C;
	__int16 field_1E;
	int field_20;
	int field_24;

	virtual ~CWaveDataSourceIMus();
};

#endif //!GAME_SOUND_DATASOURCE_IMUS_H