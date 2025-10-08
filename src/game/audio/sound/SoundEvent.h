#ifndef GAME_SOUND_EVENT_H
#define GAME_SOUND_EVENT_H

struct CSoundEventData
{
	int nID;
	int nOffset;
	int nLength;
	int field_C;
	int16_t field_10;
	int16_t field_12;
	int field_14;
	int16_t field_18;
	int16_t field_1A;
	float fNear;
	float fFar;
	int field_24;
	int field_28;
};

struct CSoundEvent
{
	uint16_t nCount;
	int16_t field_2;
	CSoundEventData* pData;
};

#endif //!GAME_SOUND_EVENT_H
