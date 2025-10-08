#include <game/audio/sound/SoundPlayer.h>
#include <game/audio/listener/AudioListener.h>
#include <game/audio/SoundManager.h>
#include <game/audio/datasource/WaveDataSourcePsfStream.h>
#include <hack/patch.h>
#include <hack/hook.h>
#include <fstream>
#include "types.h"
#include <game/audio/datasource/WaveDataSourcePsf.h>
#include <game/audio/datasource/WaveDataSourceIMus.h>

std::mutex g_mtx_audio;
std::map<uint32_t, AudioFrame> g_audio_frames;

struct test : public CWaveDataSource
{
	BOOL ReadFromSoundCachePsf(CFileSCH* hf)
	{
		auto ret = H_ReadFromSoundCachePsf(this, hf);
		if (nID == 82807648)
			int a = 0;
		return ret;
	}
	DEF_HOOKMEM(0x0052337B, &test::ReadFromSoundCachePsf, false, H_ReadFromSoundCachePsf)

	BOOL ReadFromSoundCachePsfStream(CFileSCH* hf)
	{
		auto ret = H_ReadFromSoundCachePsfStream(this, hf);
		if (nID == 82807648)
		{
			auto it = (CWaveDataSourcePsfStream*)this;
			auto name = it->lpName;
		}
		return ret;
	}
	DEF_HOOKMEM(0x0052A4C5, &test::ReadFromSoundCachePsfStream, false, H_ReadFromSoundCachePsfStream)
};

struct Re_CSoundPlayer : public CSoundPlayer
{
	int Bind(int a1, CAudioListener* a2, int a4)
	{
		const auto pDS = this->sub2.pDS;
		auto ret = H_Bind(this, a1, a2, a4);
		if (!ret || nState != 2)
			return ret;

		AudioFrame frm;
		g_mtx_audio.lock();
		frm.id = pDS->nID;
		frm.bLooping = sub2.nFlag & 1;

		if (nEndCur > 0)	// PSF小文件
			frm.nEndCur = nEndCur;
		else  // PSF流文件: 获取估算的PSF流解码后的字节数
			frm.nEndCur = pDS->GetOriginRemain(&ctx);

		DSBCAPS caps;
		memset(&caps, 9, sizeof(caps));
		caps.dwSize = sizeof(DSBCAPS);
		pDSB->GetCaps(&caps);
		frm.nBufferBytes = caps.dwBufferBytes;

		g_audio_frames.insert(std::make_pair(pDS->nID, frm));
		g_mtx_audio.unlock();

		return ret;
	}
	DEF_HOOKMEM(0x00522DF6, &Re_CSoundPlayer::Bind, false, H_Bind)

	BOOL Frame(int a2, int a3)
	{
		auto pDS = sub2.pDS;
		const auto iBlockOld = iBlock;
		const auto nLastCurOld = nLastCur;
		const auto ret = H_Frame(this, a2, a3);
		if (!pDS) return ret;
		
		g_mtx_audio.lock();
		auto it = g_audio_frames.find(pDS->nID);
		if (it != g_audio_frames.end())
		{
			auto& frm = it->second;
			if (nEndCur > 0)	// 单文件可以直接全部放入缓冲区
				frm.nCur += nLastCur - nLastCurOld;
			else
			{
				DWORD playCur = 0;
				pDSB->GetCurrentPosition(&playCur, 0);
				if (playCur < frm.nLstCur)	// 光标从尾部回到开头 - 说明循环了一次
					frm.nCur += frm.nBufferBytes - frm.nLstCur + playCur;
				else
					frm.nCur += playCur - frm.nLstCur;
				frm.nLstCur = playCur;
			}
			if (frm.bLooping && frm.nCur > frm.nEndCur)
				frm.nCur = 0;
			frm.fProgress = (float)frm.nCur / frm.nEndCur * 100.f;
			frm.fProgress = std::min(frm.fProgress, 100.f);
		}
		g_mtx_audio.unlock();

		return ret;
	}
	DEF_HOOKMEM(0x0052333C, &Re_CSoundPlayer::Frame, false, H_Frame)

	int Stop(int* a2)
	{
		const auto pDS = this->sub2.pDS;
		g_mtx_audio.lock();
		auto it = g_audio_frames.find(pDS->nID);
		if (it != g_audio_frames.end())
			g_audio_frames.erase(it);
		g_mtx_audio.unlock();
		return H_Stop(this, a2);
	}
	DEF_HOOKMEM(0x00521AC5, &Re_CSoundPlayer::Stop, false, H_Stop)
};

void patch_audio()
{
	test::H_ReadFromSoundCachePsf.hook();
	test::H_ReadFromSoundCachePsfStream.hook();
	Re_CSoundPlayer::H_Bind.hook();
	Re_CSoundPlayer::H_Frame.hook();
	Re_CSoundPlayer::H_Stop.hook();
}