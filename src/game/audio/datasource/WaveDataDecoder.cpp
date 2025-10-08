#include "WaveDataDecoder.h"
#include <hack/patch.h>

DEF_IMP(uint32_t CWaveDataDecoder::GetOriginRemain(
	CWaveDecodeContext* sub3
), 0x00528752 )


DEF_IMP(int CWaveDataDecoder::ComputeOriginSize(
	CWaveDecodeContext* a1, int dataBytes
), 0x00528777)

DEF_IMP(CWaveDataDecoder* CWaveDataDecoder::DecodeFrame(
	int16_t* a2,
	char* a3,
	int a4,
	bool a5
), 0x0052879E)

DEF_IMP(int CWaveDataDecoder::Decode(
	CWaveDecodeContext* ctx,
	int,
	char*,
	bool
), 0x0052889A)