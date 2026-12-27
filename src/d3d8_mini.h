#pragma once

// Minimal self-contained Direct3D 8 COM definitions for 32-bit x86 Windows.
// Avoids requiring the legacy DirectX 8.1 SDK while matching exact d3d8.h vtable layouts.

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <unknwn.h>
#include <cstdint>

namespace flvm_d3d8
{

using D3DCOLOR = DWORD;

struct D3DRECT
{
    LONG x1, y1, x2, y2;
};

struct D3DVIEWPORT8
{
    DWORD X;
    DWORD Y;
    DWORD Width;
    DWORD Height;
    float MinZ;
    float MaxZ;
};

struct D3DLOCKED_RECT
{
    INT   Pitch;
    void* pBits;
};

struct D3DSURFACE_DESC
{
    UINT Format;
    UINT Type;
    DWORD Usage;
    UINT Pool;
    UINT Size;
    UINT MultiSampleType;
    UINT Width;
    UINT Height;
};

struct D3DPRESENT_PARAMETERS
{
    UINT BackBufferWidth;
    UINT BackBufferHeight;
    UINT BackBufferFormat;
    UINT BackBufferCount;
    UINT MultiSampleType;
    UINT SwapEffect;
    HWND hDeviceWindow;
    BOOL Windowed;
    BOOL EnableAutoDepthStencil;
    UINT AutoDepthStencilFormat;
    DWORD Flags;
    UINT FullScreen_RefreshRateInHz;
    UINT FullScreen_PresentationInterval;
};

// Constants matching d3d8types.h
constexpr UINT  D3DFMT_A8R8G8B8          = 21;
constexpr UINT  D3DFMT_X8R8G8B8          = 22;
constexpr UINT  D3DFMT_R5G6B5            = 23;
constexpr UINT  D3DFMT_X1R5G5B5          = 24;
constexpr UINT  D3DFMT_A1R5G5B5          = 25;
constexpr UINT  D3DPOOL_DEFAULT          = 0;
constexpr UINT  D3DPOOL_MANAGED          = 1;
constexpr DWORD D3DUSAGE_DYNAMIC         = 0x00000200L;
constexpr DWORD D3DLOCK_DISCARD          = 0x00002000L;
constexpr DWORD D3DLOCK_READONLY         = 0x00000010L;
constexpr UINT  D3DPT_TRIANGLELIST       = 4;
constexpr UINT  D3DPT_TRIANGLESTRIP      = 5;
constexpr UINT  D3DSBT_ALL               = 1;

constexpr DWORD D3DFVF_XYZRHW            = 0x004;
constexpr DWORD D3DFVF_DIFFUSE           = 0x040;
constexpr DWORD D3DFVF_TEX1              = 0x100;

// Render states
constexpr DWORD D3DRS_ZENABLE            = 7;
constexpr DWORD D3DRS_FILLMODE           = 8;
constexpr DWORD D3DRS_SHADEMODE          = 9;
constexpr DWORD D3DRS_ZWRITEENABLE       = 14;
constexpr DWORD D3DRS_ALPHATESTENABLE    = 15;
constexpr DWORD D3DRS_SRCBLEND           = 19;
constexpr DWORD D3DRS_DESTBLEND          = 20;
constexpr DWORD D3DRS_CULLMODE           = 22;
constexpr DWORD D3DRS_ALPHABLENDENABLE   = 27;
constexpr DWORD D3DRS_FOGENABLE          = 28;
constexpr DWORD D3DRS_SPECULARENABLE     = 29;
constexpr DWORD D3DRS_STENCILENABLE      = 52;
constexpr DWORD D3DRS_COLORWRITEENABLE   = 168;
constexpr DWORD D3DRS_LIGHTING           = 137;
constexpr DWORD D3DRS_CLIPPING           = 136;

constexpr DWORD D3DFILL_SOLID            = 3;
constexpr DWORD D3DSHADE_GOURAUD         = 2;
constexpr DWORD D3DCULL_NONE             = 1;
constexpr DWORD D3DBLEND_SRCALPHA        = 5;
constexpr DWORD D3DBLEND_INVSRCALPHA     = 6;
constexpr DWORD D3DBLEND_ONE             = 2;

// Texture stage states
constexpr DWORD D3DTSS_COLOROP           = 1;
constexpr DWORD D3DTSS_COLORARG1         = 2;
constexpr DWORD D3DTSS_COLORARG2         = 3;
constexpr DWORD D3DTSS_ALPHAOP           = 4;
constexpr DWORD D3DTSS_ALPHAARG1         = 5;
constexpr DWORD D3DTSS_ALPHAARG2         = 6;
constexpr DWORD D3DTSS_TEXCOORDINDEX     = 11;
constexpr DWORD D3DTSS_ADDRESSU          = 13;
constexpr DWORD D3DTSS_ADDRESSV          = 14;
constexpr DWORD D3DTSS_MAGFILTER         = 16;
constexpr DWORD D3DTSS_MINFILTER         = 17;
constexpr DWORD D3DTSS_MIPFILTER         = 18;
constexpr DWORD D3DTSS_TEXTURETRANSFORMFLAGS = 24;

constexpr DWORD D3DTOP_DISABLE           = 1;
constexpr DWORD D3DTOP_SELECTARG1        = 2;
constexpr DWORD D3DTOP_MODULATE          = 4;
constexpr DWORD D3DTA_DIFFUSE            = 0;
constexpr DWORD D3DTA_TEXTURE            = 2;
constexpr DWORD D3DTADDRESS_CLAMP        = 3;
constexpr DWORD D3DTEXF_NONE             = 0;
constexpr DWORD D3DTEXF_POINT            = 1;
constexpr DWORD D3DTEXF_LINEAR           = 2;
constexpr DWORD D3DTTFF_DISABLE          = 0;

struct IDirect3D8;
struct IDirect3DDevice8;
struct IDirect3DTexture8;
struct IDirect3DSurface8;

// Vtable indices matching Direct3D 8.1 SDK
// IDirect3D8:
//   0 QueryInterface, 1 AddRef, 2 Release
//   3 RegisterSoftwareDevice, 4 GetAdapterCount, 5 GetAdapterIdentifier,
//   6 GetAdapterModeCount, 7 EnumAdapterModes, 8 GetAdapterDisplayMode,
//   9 CheckDeviceType, 10 CheckDeviceFormat, 11 CheckDeviceMultiSampleType,
//   12 CheckDepthStencilMatch, 13 GetDeviceCaps, 14 GetAdapterMonitor,
//   15 CreateDevice
constexpr int kD3D8Slot_CreateDevice = 15;

// IDirect3DDevice8:
//   0 QueryInterface, 1 AddRef, 2 Release
//   3 TestCooperativeLevel, 4 GetAvailableTextureMem, 5 ResourceManagerDiscardBytes,
//   6 GetDirect3D, 7 GetDeviceCaps, 8 GetDisplayMode, 9 GetCreationParameters,
//   10 SetCursorProperties, 11 SetCursorPosition, 12 ShowCursor, 13 CreateAdditionalSwapChain,
//   14 Reset, 15 Present, 16 GetBackBuffer, 17 GetRasterStatus, 18 SetGammaRamp,
//   19 GetGammaRamp, 20 CreateTexture, 21 CreateVolumeTexture, 22 CreateCubeTexture,
//   23 CreateVertexBuffer, 24 CreateIndexBuffer, 25 CreateRenderTarget,
//   26 CreateDepthStencilSurface, 27 CreateImageSurface, 28 CopyRects, 29 UpdateTexture,
//   30 GetFrontBuffer, 31 SetRenderTarget, 32 GetRenderTarget, 33 GetDepthStencilSurface,
//   34 BeginScene, 35 EndScene, 36 Clear, 37 SetTransform, 38 GetTransform,
//   39 MultiplyTransform, 40 SetViewport, 41 GetViewport, 42 SetMaterial, 43 GetMaterial,
//   44 SetLight, 45 GetLight, 46 LightEnable, 47 GetLightEnable, 48 SetClipPlane,
//   49 GetClipPlane, 50 SetRenderState, 51 GetRenderState, 52 BeginStateBlock,
//   53 EndStateBlock, 54 ApplyStateBlock, 55 CaptureStateBlock, 56 DeleteStateBlock,
//   57 CreateStateBlock, 58 SetClipStatus, 59 GetClipStatus, 60 GetTexture,
//   61 SetTexture, 62 GetTextureStageState, 63 SetTextureStageState, 64 ValidateDevice,
//   65 GetInfo, 66 SetPaletteEntries, 67 GetPaletteEntries, 68 SetCurrentTexturePalette,
//   69 GetCurrentTexturePalette, 70 DrawPrimitive, 71 DrawIndexedPrimitive,
//   72 DrawPrimitiveUP, 73 DrawIndexedPrimitiveUP, 74 ProcessVertices,
//   75 CreateVertexShader, 76 SetVertexShader, 77 GetVertexShader, 78 DeleteVertexShader,
//   79 SetVertexShaderConstant, 80 GetVertexShaderConstant, 81 GetVertexShaderDeclaration,
//   82 GetVertexShaderFunction, 83 SetStreamSource, 84 GetStreamSource, 85 SetIndices,
//   86 GetIndices, 87 CreatePixelShader, 88 SetPixelShader, 89 GetPixelShader,
//   90 DeletePixelShader, 91 SetPixelShaderConstant, 92 GetPixelShaderConstant,
//   93 GetPixelShaderFunction, 94 DrawRectPatch, 95 DrawTriPatch, 96 DeletePatch
constexpr int kDevSlot_Reset                 = 14;
constexpr int kDevSlot_Present               = 15;
constexpr int kDevSlot_CreateTexture         = 20;
constexpr int kDevSlot_CreateRenderTarget    = 25;
constexpr int kDevSlot_CreateImageSurface    = 27;
constexpr int kDevSlot_CopyRects             = 28;
constexpr int kDevSlot_GetRenderTarget       = 32;
constexpr int kDevSlot_EndScene              = 35;
constexpr int kDevSlot_SetViewport           = 40;
constexpr int kDevSlot_GetViewport           = 41;
constexpr int kDevSlot_SetRenderState        = 50;
constexpr int kDevSlot_ApplyStateBlock       = 54;
constexpr int kDevSlot_CaptureStateBlock     = 55;
constexpr int kDevSlot_DeleteStateBlock      = 56;
constexpr int kDevSlot_CreateStateBlock      = 57;
constexpr int kDevSlot_SetTexture            = 61;
constexpr int kDevSlot_SetTextureStageState  = 63;
constexpr int kDevSlot_DrawPrimitiveUP       = 72;
constexpr int kDevSlot_SetVertexShader       = 76;
constexpr int kDevSlot_SetPixelShader        = 88;

// IDirect3DTexture8 (inherits IDirect3DBaseTexture8 -> IDirect3DResource8 -> IUnknown):
//   0 QueryInterface, 1 AddRef, 2 Release
//   3 GetDevice, 4 SetPrivateData, 5 GetPrivateData, 6 FreePrivateData,
//   7 SetPriority, 8 GetPriority, 9 PreLoad, 10 GetType
//   11 SetLOD, 12 GetLOD, 13 GetLevelCount
//   14 GetLevelDesc, 15 GetSurfaceLevel, 16 LockRect, 17 UnlockRect, 18 AddDirtyRect
constexpr int kTexSlot_Release               = 2;
constexpr int kTexSlot_LockRect              = 16;
constexpr int kTexSlot_UnlockRect            = 17;

// IDirect3DSurface8 (inherits IUnknown):
//   3 GetDevice, 4 SetPrivateData, 5 GetPrivateData, 6 FreePrivateData, 7 GetContainer,
//   8 GetDesc, 9 LockRect, 10 UnlockRect
constexpr int kSurfSlot_Release              = 2;
constexpr int kSurfSlot_GetDesc              = 8;
constexpr int kSurfSlot_LockRect             = 9;
constexpr int kSurfSlot_UnlockRect           = 10;

template <typename Fn>
inline Fn VTableFn(void* obj, int slot)
{
    void** vt = *reinterpret_cast<void***>(obj);
    return reinterpret_cast<Fn>(vt[slot]);
}

inline HRESULT Dev_CreateTexture(IDirect3DDevice8* dev, UINT w, UINT h, UINT levels,
                                 DWORD usage, UINT fmt, UINT pool, IDirect3DTexture8** out)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DDevice8*, UINT, UINT, UINT, DWORD, UINT, UINT, IDirect3DTexture8**);
    return VTableFn<Fn>(dev, kDevSlot_CreateTexture)(dev, w, h, levels, usage, fmt, pool, out);
}

inline HRESULT Dev_SetRenderState(IDirect3DDevice8* dev, DWORD state, DWORD val)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DDevice8*, DWORD, DWORD);
    return VTableFn<Fn>(dev, kDevSlot_SetRenderState)(dev, state, val);
}

inline HRESULT Dev_SetTexture(IDirect3DDevice8* dev, DWORD stage, IDirect3DTexture8* tex)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DDevice8*, DWORD, IDirect3DTexture8*);
    return VTableFn<Fn>(dev, kDevSlot_SetTexture)(dev, stage, tex);
}

inline HRESULT Dev_SetTextureStageState(IDirect3DDevice8* dev, DWORD stage, DWORD type, DWORD val)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DDevice8*, DWORD, DWORD, DWORD);
    return VTableFn<Fn>(dev, kDevSlot_SetTextureStageState)(dev, stage, type, val);
}

inline HRESULT Dev_SetVertexShader(IDirect3DDevice8* dev, DWORD handle)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DDevice8*, DWORD);
    return VTableFn<Fn>(dev, kDevSlot_SetVertexShader)(dev, handle);
}

inline HRESULT Dev_SetPixelShader(IDirect3DDevice8* dev, DWORD handle)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DDevice8*, DWORD);
    return VTableFn<Fn>(dev, kDevSlot_SetPixelShader)(dev, handle);
}

inline HRESULT Dev_SetViewport(IDirect3DDevice8* dev, const D3DVIEWPORT8* vp)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DDevice8*, const D3DVIEWPORT8*);
    return VTableFn<Fn>(dev, kDevSlot_SetViewport)(dev, vp);
}

inline HRESULT Dev_GetViewport(IDirect3DDevice8* dev, D3DVIEWPORT8* vp)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DDevice8*, D3DVIEWPORT8*);
    return VTableFn<Fn>(dev, kDevSlot_GetViewport)(dev, vp);
}

inline HRESULT Dev_DrawPrimitiveUP(IDirect3DDevice8* dev, UINT primType, UINT primCount,
                                   const void* data, UINT stride)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DDevice8*, UINT, UINT, const void*, UINT);
    return VTableFn<Fn>(dev, kDevSlot_DrawPrimitiveUP)(dev, primType, primCount, data, stride);
}

inline HRESULT Dev_CreateStateBlock(IDirect3DDevice8* dev, UINT type, DWORD* token)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DDevice8*, UINT, DWORD*);
    return VTableFn<Fn>(dev, kDevSlot_CreateStateBlock)(dev, type, token);
}

inline HRESULT Dev_CaptureStateBlock(IDirect3DDevice8* dev, DWORD token)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DDevice8*, DWORD);
    return VTableFn<Fn>(dev, kDevSlot_CaptureStateBlock)(dev, token);
}

inline HRESULT Dev_ApplyStateBlock(IDirect3DDevice8* dev, DWORD token)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DDevice8*, DWORD);
    return VTableFn<Fn>(dev, kDevSlot_ApplyStateBlock)(dev, token);
}

inline HRESULT Dev_DeleteStateBlock(IDirect3DDevice8* dev, DWORD token)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DDevice8*, DWORD);
    return VTableFn<Fn>(dev, kDevSlot_DeleteStateBlock)(dev, token);
}

inline HRESULT Dev_CreateRenderTarget(IDirect3DDevice8* dev, UINT w, UINT h, UINT fmt, UINT multiSample,
                                      BOOL lockable, IDirect3DSurface8** out)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DDevice8*, UINT, UINT, UINT, UINT, BOOL, IDirect3DSurface8**);
    return VTableFn<Fn>(dev, kDevSlot_CreateRenderTarget)(dev, w, h, fmt, multiSample, lockable, out);
}

inline HRESULT Dev_CreateImageSurface(IDirect3DDevice8* dev, UINT w, UINT h, UINT fmt, IDirect3DSurface8** out)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DDevice8*, UINT, UINT, UINT, IDirect3DSurface8**);
    return VTableFn<Fn>(dev, kDevSlot_CreateImageSurface)(dev, w, h, fmt, out);
}

// Copies the whole surface.
inline HRESULT Dev_CopyRects(IDirect3DDevice8* dev, IDirect3DSurface8* src, IDirect3DSurface8* dst)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DDevice8*, IDirect3DSurface8*, const RECT*, UINT,
                                   IDirect3DSurface8*, const POINT*);
    return VTableFn<Fn>(dev, kDevSlot_CopyRects)(dev, src, nullptr, 0, dst, nullptr);
}

inline HRESULT Dev_GetRenderTarget(IDirect3DDevice8* dev, IDirect3DSurface8** out)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DDevice8*, IDirect3DSurface8**);
    return VTableFn<Fn>(dev, kDevSlot_GetRenderTarget)(dev, out);
}

inline ULONG Surf_Release(IDirect3DSurface8* surf)
{
    using Fn = ULONG(__stdcall*)(IDirect3DSurface8*);
    return VTableFn<Fn>(surf, kSurfSlot_Release)(surf);
}

inline HRESULT Surf_GetDesc(IDirect3DSurface8* surf, D3DSURFACE_DESC* desc)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DSurface8*, D3DSURFACE_DESC*);
    return VTableFn<Fn>(surf, kSurfSlot_GetDesc)(surf, desc);
}

inline HRESULT Surf_LockRect(IDirect3DSurface8* surf, D3DLOCKED_RECT* locked, const RECT* rect, DWORD flags)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DSurface8*, D3DLOCKED_RECT*, const RECT*, DWORD);
    return VTableFn<Fn>(surf, kSurfSlot_LockRect)(surf, locked, rect, flags);
}

inline HRESULT Surf_UnlockRect(IDirect3DSurface8* surf)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DSurface8*);
    return VTableFn<Fn>(surf, kSurfSlot_UnlockRect)(surf);
}

inline ULONG Tex_Release(IDirect3DTexture8* tex)
{
    using Fn = ULONG(__stdcall*)(IDirect3DTexture8*);
    return VTableFn<Fn>(tex, kTexSlot_Release)(tex);
}

inline HRESULT Tex_LockRect(IDirect3DTexture8* tex, UINT level, D3DLOCKED_RECT* locked,
                            const RECT* rect, DWORD flags)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DTexture8*, UINT, D3DLOCKED_RECT*, const RECT*, DWORD);
    return VTableFn<Fn>(tex, kTexSlot_LockRect)(tex, level, locked, rect, flags);
}

inline HRESULT Tex_UnlockRect(IDirect3DTexture8* tex, UINT level)
{
    using Fn = HRESULT(__stdcall*)(IDirect3DTexture8*, UINT);
    return VTableFn<Fn>(tex, kTexSlot_UnlockRect)(tex, level);
}

} // namespace flvm_d3d8
