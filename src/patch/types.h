#ifndef PATCH_TYPES_H
#define PATCH_TYPES_H

#include <game/audio/sound/SoundPlayerSub1.h>
#include "subtitle.h"

struct AudioState
{
	uint32_t id = 0;
	uint32_t cur = 0;			// 当前播放游标
	uint32_t cur_end = 0;		// 结束游标(音频解码估计大小)
	uint32_t cur_last = 0;		// 上一次的播放游标
	uint32_t buffer_bytes = 1;	// 缓冲区字节数

	float progress = 0;
	bool primary = true;		// 是否是主要声音, 主要声音用大字幕, 次要声音用小字幕
	bool looping = 0;
	bool stop = false;
	uint16_t volume = 100;		// 音量 0~100

	CSubtitle sub;

	inline bool operator <(const AudioState& o) {
		return id < o.id;
	}
	inline bool operator ==(const AudioState& o) {
		return id == o.id;
	}
};

struct BinkState
{
	std::string name;
	float progress = 0;
	bool stop = false;

	CSubtitle sub;
};

#endif // !PATCH_TYPES_H
