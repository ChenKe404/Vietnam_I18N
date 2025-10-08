#ifndef GAME_GLOBAL_H
#define GAME_GLOBAL_H

#include "types.h"
#include "texture/TextureManager.h"
#include "audio/datasource/WaveDataDecoder.h"

extern CVertex*& g_pVertexStreamZeroData;
extern uint16_t*& g_IndexData;
extern IDirect3D9*& g_d3d9;
extern IDirect3DDevice9*& g_d3d9_dev;
extern CTextureManager*& g_mgr_texture;
extern CWaveDataDecoder& g_wave_decoder;

#endif // !GAME_GLOBAL_H