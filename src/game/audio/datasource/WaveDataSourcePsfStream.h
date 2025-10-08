#ifndef GAME_SOUND_DATASOURCE_PSFSTREAM_H
#define GAME_SOUND_DATASOURCE_PSFSTREAM_H

#include "WaveDataSource.h"

struct CWaveDataSourcePsfStream : public CWaveDataSource
{
	char* lpName;
	int field_1C;
	uint8_t field_20;
	uint8_t field_21;
	uint16_t field_22;
	int field_24;

	virtual ~CWaveDataSourcePsfStream();
};

#endif //!GAME_SOUND_DATASOURCE_PSFSTREAM_H