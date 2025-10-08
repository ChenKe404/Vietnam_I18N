#ifndef GAME_SOUND_BANK_H
#define GAME_SOUND_BANK_H

#include "SoundEvent.h"

struct CSoundBank
{
	int field_0;
	uint16_t eIDmin;
	uint16_t eIDmax;
	uint16_t nCount;
	__int16 field_A;
	CSoundBank* pBankOld;
	uint16_t* field_10;
	CSoundEvent* pEvents;
};

#endif //!GAME_SOUND_BANK_H
