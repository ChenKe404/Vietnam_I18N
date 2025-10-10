#ifndef PATCH_TYPES_H
#define PATCH_TYPES_H

#include <game/audio/sound/SoundPlayerSub1.h>
#include "subtitle.h"

struct AudioState
{
	uint32_t id = 0;
	float fProgress = 0;
	uint32_t nCur = 0;			// 当前播放游标
	uint32_t nEndCur = 0;		// 结束游标(音频解码估计大小)
	uint32_t nLstCur = 0;		// 上一次的播放游标
	uint32_t nBufferBytes = 1;	// 缓冲区字节数
	bool bLooping = 0;

	CSubtitle sub;

	inline bool operator <(const AudioState& o) {
		return id < o.id;
	}
	inline bool operator ==(const AudioState& o) {
		return id == o.id;
	}
};

#endif // !PATCH_TYPES_H
