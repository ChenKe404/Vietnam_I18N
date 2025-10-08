#ifndef GAME_SOUND_DATASOURCE_H
#define GAME_SOUND_DATASOURCE_H

#include <hack/hook.h>

struct CFileSCH;
struct CWaveDecodeContext;
struct CWaveDataSource
{
	CWaveDataSource* pLeft;
	CWaveDataSource* pRight;
	uint32_t nID;
	int nSampleRate;
	int nDataSize;

	inline uint32_t GetOriginRemain(CWaveDecodeContext* ctx)
	DEF_VFUNC(2, &CWaveDataSource::GetOriginRemain, ctx)

	virtual ~CWaveDataSource();
};

#endif //!GAME_SOUND_DATASOURCE_H