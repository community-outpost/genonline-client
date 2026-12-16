/**
 * Copyright (C) 2015 Patrick Mours. All rights reserved.
 * License: https://github.com/crosire/d3d8to9#license
 */

#include "d3d8to9.hpp"
#include "include/GenOnlineD3D8To9.h"

static bool BackendEnabled = true;
static bool BackendBorderless = true;
static bool BackendComposed = false;

extern "C" void GenOnlineD3D8To9SetOptions(bool enabled, bool borderless)
{
	BackendEnabled = enabled;
	BackendBorderless = borderless;
}

extern "C" bool GenOnlineD3D8To9IsEnabled()
{
	return BackendEnabled;
}

extern "C" bool GenOnlineD3D8To9IsBorderless()
{
	return BackendEnabled && BackendBorderless;
}

extern "C" bool GenOnlineD3D8To9SetComposed(bool composed)
{
	const bool previous = BackendComposed;
	BackendComposed = composed;
	return previous;
}

extern "C" bool GenOnlineD3D8To9IsComposed()
{
	return BackendComposed;
}

static bool BackendFlipModel = false;

extern "C" bool GenOnlineD3D8To9IsFlipModel()
{
	return BackendFlipModel;
}

void NoteSwapChain(const D3DPRESENT_PARAMETERS &Created)
{
	BackendFlipModel = Created.SwapEffect == D3DSWAPEFFECT_FLIPEX;
}

void BuildPresentParameters(D3DPRESENT_PARAMETERS8 &Input, D3DPRESENT_PARAMETERS &Output, bool FlipEx, D3DDISPLAYMODEEX &FullscreenMode)
{
	ConvertPresentParameters(Input, Output);

	// A flip model swap chain that qualifies for independent flip keeps the driver in its fullscreen refresh mode, so a window nobody plays in presents composed.
	if (BackendComposed)
		FlipEx = false;

	// A windowed game also presents through the flip model when the device is D3D9Ex.
	if ((!Input.Windowed && GenOnlineD3D8To9IsBorderless()) || (Input.Windowed && (FlipEx || BackendComposed)))
	{
		Output.Windowed = TRUE;
		Output.FullScreen_RefreshRateInHz = 0;
		// Keep the borderless flip model swapchain at the full window size so pillarboxed or letterboxed frames present centered with black bars instead of stretching.
		if (!Input.Windowed && GenOnlineD3D8To9IsBorderless() && Input.hDeviceWindow != nullptr)
		{
			RECT Client = {};
			if (::GetClientRect(Input.hDeviceWindow, &Client) && Client.right > 0 && Client.bottom > 0)
			{
				Output.BackBufferWidth = static_cast<UINT>(Client.right);
				Output.BackBufferHeight = static_cast<UINT>(Client.bottom);
			}
		}
		// The flip model has no multisampling and needs a second back buffer to queue frames.
		Output.MultiSampleType = D3DMULTISAMPLE_NONE;
		Output.MultiSampleQuality = 0;
		if (FlipEx)
		{
			Output.SwapEffect = D3DSWAPEFFECT_FLIPEX;
			Output.Flags &= ~D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
		}
		else
		{
			Output.SwapEffect = D3DSWAPEFFECT_DISCARD;
		}
		if (Output.BackBufferCount < 2)
			Output.BackBufferCount = 2;
		// A windowed swap chain accepts only the immediate and the one vertical blank intervals.
		if (Output.PresentationInterval == D3DPRESENT_INTERVAL_TWO || Output.PresentationInterval == D3DPRESENT_INTERVAL_THREE || Output.PresentationInterval == D3DPRESENT_INTERVAL_FOUR)
			Output.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
	}

	FullscreenMode = {};
	FullscreenMode.Size = sizeof(D3DDISPLAYMODEEX);
	FullscreenMode.Width = Output.BackBufferWidth;
	FullscreenMode.Height = Output.BackBufferHeight;
	FullscreenMode.RefreshRate = Output.FullScreen_RefreshRateInHz;
	FullscreenMode.Format = Output.BackBufferFormat;
	FullscreenMode.ScanLineOrdering = D3DSCANLINEORDERING_PROGRESSIVE;
}

static GenOnlineD3D8To9LogFunction BackendLog = nullptr;

extern "C" void GenOnlineD3D8To9SetLog(GenOnlineD3D8To9LogFunction log)
{
	BackendLog = log;
}

extern "C" bool GenOnlineD3D8To9ShouldLogFailure(unsigned int count)
{
	return count <= 32 || count % 256 == 0;
}

extern "C" unsigned int GenOnlineD3D8To9ClampLod(unsigned int width, unsigned int height, unsigned int levels, unsigned int lod, unsigned int blockSize)
{
	if (levels == 0)
		return 0;
	if (lod > levels - 1)
		lod = levels - 1;
	if (blockSize > 1)
	{
		while (lod > 0 && (((width >> lod) % blockSize) != 0 || ((height >> lod) % blockSize) != 0))
			--lod;
	}
	return lod;
}

extern "C" void GenOnlineD3D8To9ComputeViewportRect(unsigned int windowWidth, unsigned int windowHeight, unsigned int gameWidth, unsigned int gameHeight, long *outLeft, long *outTop, long *outRight, long *outBottom)
{
	long left = 0;
	long top = 0;
	long right = static_cast<long>(windowWidth);
	long bottom = static_cast<long>(windowHeight);

	if (windowWidth > 0 && windowHeight > 0 && gameWidth > 0 && gameHeight > 0)
	{
		const unsigned long long winCross = static_cast<unsigned long long>(windowWidth) * gameHeight;
		const unsigned long long gameCross = static_cast<unsigned long long>(windowHeight) * gameWidth;
		if (winCross > gameCross)
		{
			unsigned int destWidth = static_cast<unsigned int>((gameCross + gameHeight / 2) / gameHeight);
			if (destWidth < 1)
				destWidth = 1;
			if (destWidth > windowWidth)
				destWidth = windowWidth;
			left = static_cast<long>((windowWidth - destWidth) / 2);
			top = 0;
			right = left + static_cast<long>(destWidth);
			bottom = static_cast<long>(windowHeight);
		}
		else if (winCross < gameCross)
		{
			unsigned int destHeight = static_cast<unsigned int>((winCross + gameWidth / 2) / gameWidth);
			if (destHeight < 1)
				destHeight = 1;
			if (destHeight > windowHeight)
				destHeight = windowHeight;
			left = 0;
			top = static_cast<long>((windowHeight - destHeight) / 2);
			right = static_cast<long>(windowWidth);
			bottom = top + static_cast<long>(destHeight);
		}
	}

	if (outLeft != nullptr)
		*outLeft = left;
	if (outTop != nullptr)
		*outTop = top;
	if (outRight != nullptr)
		*outRight = right;
	if (outBottom != nullptr)
		*outBottom = bottom;
}

void GenOnlineD3D8To9Log(const char *Format, ...)
{
	if (BackendLog == nullptr)
		return;

	char Line[512];
	va_list Args;
	va_start(Args, Format);
	vsnprintf(Line, sizeof(Line), Format, Args);
	va_end(Args);
	BackendLog(Line);
}

void GenOnlineD3D8To9LogFailure(GenOnlineD3D8To9FailureCount &Count, const char *Format, ...)
{
	const unsigned int Seen = ++Count.Value;
	if (BackendLog == nullptr || !GenOnlineD3D8To9ShouldLogFailure(Seen))
		return;

	char Line[512];
	va_list Args;
	va_start(Args, Format);
	vsnprintf(Line, sizeof(Line), Format, Args);
	va_end(Args);

	char Counted[600];
	snprintf(Counted, sizeof(Counted), "%s (failure %u)", Line, Seen);
	BackendLog(Counted);
}

void *GenOnlineD3D8To9LockScratch(size_t Bytes)
{
	static std::vector<unsigned char> Scratch;
	if (Scratch.size() < Bytes)
		Scratch.resize(Bytes);
	return Scratch.data();
}

void GenOnlineD3D8To9ScratchLockedRect(const D3DSURFACE_DESC &Desc, D3DLOCKED_RECT *pLockedRect)
{
	if (pLockedRect == nullptr)
		return;

	UINT BlockDimension = 1;
	UINT BlockBytes = GetFormatBlockBytes(Desc.Format, BlockDimension);
	if (BlockBytes == 0)
		BlockBytes = 16;
	if (BlockDimension == 0)
		BlockDimension = 1;
	const size_t Pitch = static_cast<size_t>((Desc.Width + BlockDimension - 1) / BlockDimension) * BlockBytes;
	const size_t Rows = (Desc.Height + BlockDimension - 1) / BlockDimension;
	pLockedRect->pBits = GenOnlineD3D8To9LockScratch(Pitch * (Rows > 0 ? Rows : 1));
	pLockedRect->Pitch = static_cast<INT>(Pitch);
}

extern "C" IDirect3D8 *__stdcall GenOnlineD3D8To9Create(unsigned int SDKVersion)
{
	UNREFERENCED_PARAMETER(SDKVersion);

	IDirect3D9Ex *d3dex = nullptr;
	const HRESULT hr = Direct3DCreate9Ex(D3D_SDK_VERSION, &d3dex);
	if (SUCCEEDED(hr) && d3dex != nullptr)
	{
		GenOnlineD3D8To9Log("[RENDER] d3d9ex: runtime D3D9Ex");
		return new Direct3D8(d3dex, d3dex);
	}

	// Without D3D9Ex the backend runs on plain D3D9, which still has the managed pool.
	GenOnlineD3D8To9Log("[RENDER] d3d9ex: Direct3DCreate9Ex failed hr=0x%08lX, runtime plain D3D9", static_cast<unsigned long>(hr));
	IDirect3D9 *const d3d = Direct3DCreate9(D3D_SDK_VERSION);
	if (d3d == nullptr)
	{
		GenOnlineD3D8To9Log("[RENDER] d3d9ex: Direct3DCreate9 failed");
		return nullptr;
	}

	return new Direct3D8(d3d, nullptr);
}
