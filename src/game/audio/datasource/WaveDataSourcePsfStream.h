#ifndef GAME_SOUND_DATASOURCE_PSFSTREAM_H
#define GAME_SOUND_DATASOURCE_PSFSTREAM_H

#include "WaveDataSource.h"

struct CWaveDataSourcePsfStream : public CWaveDataSource
{
	int field_10;
	int nDataSize;
	char* lpName;
	int field_1C;
	char nFlagChannel;
	char field_21;
	__int16 field_22;
	BOOL bFlag;

	virtual ~CWaveDataSourcePsfStream() = 0;
};

#endif //!GAME_SOUND_DATASOURCE_PSFSTREAM_H