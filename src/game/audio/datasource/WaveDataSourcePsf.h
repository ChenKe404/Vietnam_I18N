#ifndef GAME_SOUND_DATASOURCE_PSF_H
#define GAME_SOUND_DATASOURCE_PSF_H

#include "WaveDataSource.h"

struct CWaveDataSourcePsf : public CWaveDataSource
{
	virtual ~CWaveDataSourcePsf();

	char* pData;
	char field_1C;
	char field_1D;
	__int16 field_1E;
};

#endif //!GAME_SOUND_DATASOURCE_PSF_H