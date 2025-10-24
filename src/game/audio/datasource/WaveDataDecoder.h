#ifndef GAME_DATASOURCE_WAVE_DATA_DECODER_H
#define GAME_DATASOURCE_WAVE_DATA_DECODER_H

struct CWaveDecodeContext;
struct CWaveDataDecoder
{
	int* vft;
	float field_4;
	float field_8;
	float field_C;
	float field_10;
	int field_14;
	int field_18;

	uint32_t GetOriginRemain(
		CWaveDecodeContext* sub3
	);

	int ComputeOriginSize(
		CWaveDecodeContext* a1, int dataBytes
	);

	CWaveDataDecoder* DecodeFrame(
		int16_t* a2,
		char* a3,
		int a4,
		bool a5
	);

	int Decode(
		CWaveDecodeContext* ctx,
		int a3,
		char* memDst,
		bool a5
	);
};

#endif //!GAME_DATASOURCE_WAVE_DATA_DECODER_H
