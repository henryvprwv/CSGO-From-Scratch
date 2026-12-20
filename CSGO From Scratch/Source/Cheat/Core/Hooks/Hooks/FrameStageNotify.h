#pragma once

// IBaseClientDLL::FrameStageNotify (37): called at each stage of a frame
enum ClientFrameStage
{
	FRAME_UNDEFINED = -1,
	FRAME_START,
	FRAME_NET_UPDATE_START,
	FRAME_NET_UPDATE_POSTDATAUPDATE_START,
	FRAME_NET_UPDATE_POSTDATAUPDATE_END,
	FRAME_NET_UPDATE_END,
	FRAME_RENDER_START,
	FRAME_RENDER_END,
};

using FrameStageNotifyFn = void(__thiscall*)(void*, int);
inline FrameStageNotifyFn FrameStageNotifyOriginal = nullptr;
void __fastcall FrameStageNotifyHook(void* This, void* Edx, int Stage);
