#include <game/audio/sound/SoundPlayer.h>
#include <game/audio/listener/AudioListener.h>
#include <game/audio/SoundManager.h>
#include <game/audio/datasource/WaveDataSourcePsfStream.h>
#include <hack/patch.h>
#include <hack/hook.h>
#include <game/audio/datasource/WaveDataSourcePsf.h>
#include <game/audio/datasource/WaveDataSourceIMus.h>
#include <game/global.h>
#include "types.h"
#include "global.h"

std::mutex g_mtx_audio;
std::map<uint32_t, AudioState> g_audio_states;

struct Re_CSoundPlayer : public CSoundPlayer
{
	int Bind(int a1, CAudioListener* a2, int a4) {
		const auto pDS = this->sub2.pDS;

		auto ret = H_Bind(this, a1, a2, a4);
		if (!ret || nState != 2)
			return ret;

		std::lock_guard<std::mutex> lck(g_mtx_audio);
		static char name[64];
		snprintf(name, 64, "%d", pDS->nID);
		auto it = g_subs_audio.find(name);
		if (it == g_subs_audio.end())
			return ret;
		auto dat = g_zip_loc.read(it->second.c_str());
		if (!dat) return ret;

		AudioState st;
		st.id = pDS->nID;
		st.looping = sub2.nFlag & 1;
		st.sub.load(dat.get(), dat.size());
		if (equalnc(st.sub.prop("secondary").c_str(), "true"))
			st.primary = false;

		if (nEndCur > 0)	// PSF小文件
			st.cur_end = nEndCur;
		else  // PSF流文件: 获取估算的PSF流解码后的字节数
		{
			CWaveDecodeContext ctx = this->ctx;
			ctx.nOriginSingleRemain = pDS->GetSize();
			st.cur_end = pDS->GetPcmRemain(&ctx);	// 获取psf大文件或psf流的PCM数据大小
		}

		DSBCAPS caps;
		memset(&caps, 9, sizeof(caps));
		caps.dwSize = sizeof(DSBCAPS);
		pDSB->GetCaps(&caps);
		st.buffer_bytes = caps.dwBufferBytes;

		g_audio_states[pDS->nID] = st;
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
		auto it = g_audio_states.find(pDS->nID);
		if (it != g_audio_states.end())
		{
			auto& st = it->second;
			// 音频数据可以直接全部放入缓冲区的;
			// 音频数据最后一段可以全部放入缓冲区的;
			if (nEndCur > 0)
			{
				if (nLastCur < nLastCurOld)	// 最后一块
					st.cur += st.buffer_bytes - nLastCurOld + nLastCur;
				else
					st.cur += nLastCur - nLastCurOld;
			}
			// 流式播放, 缓冲区放不下所有数据
			else
			{
				DWORD playCur = 0;
				pDSB->GetCurrentPosition(&playCur, 0);
				if (playCur < st.cur_last)	// 光标从尾部回到开头 - 说明循环了一次
					st.cur += st.buffer_bytes - st.cur_last + playCur;
				else
					st.cur += playCur - st.cur_last;
				st.cur_last = playCur;
			}
			if (st.looping && st.cur > st.cur_end)
				st.cur = 0;
			st.progress = (float)st.cur / st.cur_end * 100.f;
			st.progress = std::min(st.progress, 100.f);
		}
		g_mtx_audio.unlock();

		return ret;
	}
	DEF_HOOKMEM(0x0052333C, &Re_CSoundPlayer::Frame, false, H_Frame)

	BOOL ToggleState(BOOL* pMute)
	{
		auto mute = *pMute;
		g_mtx_audio.lock();
		auto it = g_audio_states.find(sub2.pDS->nID);
		if (it != g_audio_states.end())
		{
			if (!mute || nState == 4)	// 播放
				it->second.stop = false;
			else
				it->second.stop = true;
		}
		g_mtx_audio.unlock();
		return H_ToggleState(this, pMute);
	}
	DEF_HOOKMEM(0x00522FEA, &Re_CSoundPlayer::ToggleState, false, H_ToggleState)

	// 停止声音播放, 不是暂停
	int Sotp(int* a2)
	{
		g_mtx_audio.lock();
		auto it = g_audio_states.find(sub2.pDS->nID);
		if (it != g_audio_states.end())
			g_audio_states.erase(it);
		g_mtx_audio.unlock();
		return H_Sotp(this, a2);
	}
	DEF_HOOKMEM(0x00521AC5, &Re_CSoundPlayer::Sotp, false, H_Sotp)
};

void SetVolume(CSoundPlayer*that, double vol,double max_vol) {
	g_mtx_audio.lock();
	auto it = g_audio_states.find(that->sub2.pDS->nID);
	if (it != g_audio_states.end())
	{
		auto attenuation = that->sub4.fVolume;	// 音量衰减
		attenuation = attenuation * 1.9 - 0.9;	// 声音可识别距离缩短为原来的10%
		if (attenuation < 0)
			attenuation = 0;
		
		/*
		float attenuation = 1;
		auto b3d = that->pDSB3D;
		auto lis = that->pListener;
		auto l3d = lis ? lis->pDS3DL : nullptr;
		if (b3d && l3d)
		{
			D3DVECTOR sp, lp;
			if (SUCCEEDED(b3d->GetPosition(&sp)) && SUCCEEDED(l3d->GetPosition(&lp)))
			{
				float dx = sp.x - lp.x, dy = sp.y - lp.y, dz = sp.z - lp.z;
				const auto dis = sqrt(dx * dx + dy * dy + dz * dz);
				DS3DBUFFER ds3d;
				ds3d.dwSize = sizeof(DS3DBUFFER);
				b3d->GetAllParameters(&ds3d);
				const auto minDis = ds3d.flMinDistance, maxDis = ds3d.flMaxDistance;

				if (dis >= maxDis)
					attenuation = 0;
				else if (dis > minDis)
					attenuation = 1.0f - ((dis - minDis) / (maxDis - minDis));	// 线性衰减
			}
		}
		*/

		it->second.volume = 1 / max_vol * vol * attenuation;
	}
	g_mtx_audio.unlock();
}

static double max_volume = 1;
NAKED_FUNC_NOINLINE
void patch_SetVolume_0() {
	__asm {
		// 原代码
		mov eax, [esi + 0x18]
		fmulp st(1), st
		//
		fst qword ptr[max_volume]
		mov ecx, 0x0052208A
		jmp ecx
	}
}

NAKED_FUNC_NOINLINE
void patch_SetVolume_1()
{
	__asm {
		fld max_volume		// 将 max_volume 压入fpu栈
		sub esp, 8			// 为 max_volume 参数分配栈空间
		fstp qword ptr[esp]	// 弹出 max_volume 到esp栈顶
		sub esp, 8			// 为 st0 参数分配栈空间
		fst qword ptr[esp]	// 将 st0 的值存入栈顶(不弹出), 保持原始fpu栈
		push esi			// CSoundPlayer的指针
		call SetVolume
		add esp, 20			// 栈平衡

		// 原代码
		mov edi, 0x0FFFFD8F0
		mov ecx, edi
		//
		mov eax, 0x0052211A
		jmp eax
	}
}

void patch_audio()
{
	using namespace ck;

	write_op(0x00522085, patch_SetVolume_0, OP_JMP);
	write_op(0x00522115, patch_SetVolume_1, OP_JMP);
	Re_CSoundPlayer::H_Bind.hook();
	Re_CSoundPlayer::H_Frame.hook();
	Re_CSoundPlayer::H_ToggleState.hook();
	Re_CSoundPlayer::H_Sotp.hook();
}