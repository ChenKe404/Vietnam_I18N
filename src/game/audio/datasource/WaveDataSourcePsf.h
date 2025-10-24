#ifndef GAME_SOUND_DATASOURCE_PSF_H
#define GAME_SOUND_DATASOURCE_PSF_H

#include "WaveDataSource.h"

struct CWaveDataSourcePsf : public CWaveDataSource
{
	int nSampleRate;
	int nDataSize;
	char* pData;
	char nFlagChannel;
	char field_1D;
	__int16 field_1E;

	virtual ~CWaveDataSourcePsf() = 0;
};

#endif //!GAME_SOUND_DATASOURCE_PSF_H