/***************************************************************************
* Copyright (C) 2011-2016, Crystice Softworks.
* 
* This file is part of QindieGL source code.
* Please note that QindieGL is not driver, it's emulator.
* 
* QindieGL source code is free software; you can redistribute it and/or 
* modify it under the terms of the GNU General Public License as 
* published by the Free Software Foundation; either version 2 of 
* the License, or (at your option) any later version.
* 
* QindieGL source code is distributed in the hope that it will be 
* useful, but WITHOUT ANY WARRANTY; without even the implied 
* warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  
* See the GNU General Public License for more details.
* 
* You should have received a copy of the GNU General Public License
* along with this program; if not, write to the Free Software 
* Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301 USA
***************************************************************************/
#ifndef QINDIEGL_D3D_GLOBAL_H
#define QINDIEGL_D3D_GLOBAL_H

typedef IDirect3D9* (WINAPI *pfnDirect3DCreate9)( UINT SDKVersion );

enum eInternalTextureTarget
{
	D3D_TEXTARGET_1D = 0,
	D3D_TEXTARGET_2D,
	D3D_TEXTARGET_3D,
	D3D_TEXTARGET_CUBE,
	D3D_TEXTARGET_MAX
};

enum eTexTypeInternal
{
	D3D_TEXTYPE_GENERIC = 0x0000,
	D3D_TEXTYPE_X24A8 = 0x0001,
	D3D_TEXTYPE_X1R5G5B5 = 0x0002,
	D3D_TEXTYPE_A1R5G5B5 = 0x0003,
	D3D_TEXTYPE_A4R4G4B4 = 0x0004,
	D3D_TEXTYPE_INTENSITY = 0x0005,
	D3D_TEXTYPE_D16 = 0x0100,
	D3D_TEXTYPE_D24X8 = 0x0200,
	D3D_TEXTYPE_D32 = 0x0300,
	D3D_TEXTYPE_D24S8 = 0x0400,
	D3D_TEXTYPE_D15S1 = 0x0500,
	D3D_TEXTYPE_D24X4S4 = 0x0600,
};

#define D3D_TEXTYPE_DEPTHSTENCIL_MASK		0xFF00

enum ePixelPackageInternal
{
	PP_TYPE_UNPACKED = 0,
	PP_TYPE_R3_G3_B2,
	PP_TYPE_R4_G4_B4_A4,
	PP_TYPE_R5_G5_B5_A1,
	PP_TYPE_R8_G8_B8_A8,
	PP_TYPE_R10_G10_B10_A2,
};

enum eVertexArrayEnable
{
	VA_ENABLE_VERTEX_BIT = 0x0001,
	VA_ENABLE_NORMAL_BIT = 0x0002,
	VA_ENABLE_COLOR_BIT = 0x0004,
	VA_ENABLE_COLOR2_BIT = 0x0008,
	VA_ENABLE_FOG_BIT = 0x0010,
	VA_ENABLE_WEIGHT_BIT = 0x0020,
	VA_ENABLE_TEXTURE0_BIT = 0x0100,
	VA_ENABLE_TEXTURE1_BIT = 0x0200,
	VA_ENABLE_TEXTURE2_BIT = 0x0400,
	VA_ENABLE_TEXTURE3_BIT = 0x0800,
	VA_ENABLE_TEXTURE4_BIT = 0x1000,
	VA_ENABLE_TEXTURE5_BIT = 0x2000,
	VA_ENABLE_TEXTURE6_BIT = 0x4000,
	VA_ENABLE_TEXTURE7_BIT = 0x8000,
	VA_ENABLE_FORCE_DWORD = 0x7fffffff
};

#define VA_TEXTURE_BIT_SHIFT	8
#define VA_TEXTURE_BIT_MASK		0xff00

typedef struct D3DVAInfo_s
{
	GLint			elementCount;
	GLenum			elementType;
	GLsizei			stride;
	const GLubyte*	data;
	GLuint			vbo;		// ARB VBO the data pointer resolves into (0 = client memory)
	struct {
		GLint		compiledFirst;
		GLsizei		compiledLast;
	} _internal;
} D3DVAInfo;


#define IMPL_MAX_PIXEL_MAP_TABLE	32
#define IMPL_MAX_LIGHTS				8
#define IMPL_MAX_CLIP_PLANES		6

class D3DIMBuffer;
class D3DVABuffer;
class D3DObjectBuffer;
class D3DTextureObject;
class D3DMatrixStack;

typedef struct D3DGlobal_s
{
	bool					initialized;
	bool					deviceLost;
	bool					sceneBegan;
	int						skipCopyImage;
	HWND					hWnd;
	HDC						hDC;
	HGLRC					hGLRC;
	HMODULE					hD3DDll;
	D3DCAPS9				hD3DCaps;
	D3DDISPLAYMODE			hDesktopMode;
	D3DDISPLAYMODE			hCurrentMode;
	D3DPRESENT_PARAMETERS	hPresentParams;
	LPDIRECT3D9				pD3D;
	LPDIRECT3DDEVICE9		pDevice;
	LPDIRECT3DSWAPCHAIN9	pSwapChain;
	LPDIRECT3DSURFACE9		pSystemMemRT;
	LPDIRECT3DSURFACE9		pSystemMemFB;
	int						iBPP;
	bool					vSync;
	bool					hasDepthStencil;
	GLbitfield				ignoreClearMask;
	HRESULT					lastError;
	char					*szRendererName;
	char					*szExtensions;
	char					*szWExtensions;
	D3DMatrixStack			*modelviewMatrixStack;
	D3DMatrixStack			*projectionMatrixStack;
	D3DMatrixStack			*textureMatrixStack[MAX_D3D_TMU];
	int						maxActiveTMU;
	int						maxActiveLights;
	D3DIMBuffer				*pIMBuffer;
	D3DVABuffer				*pVABuffer;
	D3DObjectBuffer			*pObjectBuffer;
	D3DTextureObject*		defaultTexture[D3D_TEXTARGET_MAX];
	int						rgbaBits[4];
	int						depthBits;
	int						stencilBits;
	int						multiSamples;
	int						supportsS3TC;
	int						gpuSkinMaxIndex;	// highest D3DTS_WORLDMATRIX index usable for skinning, 0 = skin on the CPU
	bool					probeContext;		// context of the game's capability probe window: no device
	struct {
		GLfloat*			buffer;		// RGBA float buffer [width * height * 4]
		GLfloat				clearColor[4];
		int					width;
		int					height;
	} accumBuffer;
	struct {
		DWORD				multisample;
		DWORD				projectionFix;
		DWORD				texcoordFix;
		DWORD				useSSE;
		DWORD				borderlessFullscreen;
		DWORD				remixProfile;
		DWORD				drawCache;		// [Performance] DrawCache: reuse converted static-VBO geometry across frames
		DWORD				stateFilter;	// [Performance] StateFilter: drop redundant D3D state calls
		DWORD				contentCache;	// [Performance] ContentCache: cache client-memory / rewritten-VBO draws by content hash (F7 toggles)
		DWORD				titleStats;		// [Performance] TitleStats: per-frame stats in the window title
		DWORD				gpuSkinning;	// [Performance] GpuSkinning: 0 = CPU, 1 = indexed vertex blending on the Remix runtime, 2 = also on native D3D9
		DWORD				guiClampEdges;	// [Display] GuiClampEdges: clamp addressing for 2D draws with texcoords in [0,1]
		DWORD				halfPixelFix;	// [Display] HalfPixelFix: half-pixel geometry offset for 2D instead of TexCoordFix
		int					borderlessOldWidth;	// game's configured resolution (before borderless override)
		int					borderlessOldHeight;
	} settings;
	struct {
		GLfloat*			compiledVertexData;
		GLfloat*			compiledNormalData;
		GLfloat*			compiledTexCoordData[MAX_D3D_TMU];
		DWORD*				compiledColorData;
		GLsizei				compiledVertexDataSize;
		GLsizei				compiledNormalDataSize;
		GLsizei				compiledTexCoordDataSize[MAX_D3D_TMU];
		GLsizei				compiledColorDataSize;
	} compiledVertexArray;
} D3DGlobal_t;

extern D3DGlobal_t D3DGlobal;

extern void D3DGlobal_Init( bool clearGlobals );
extern void D3DGlobal_Cleanup( bool cleanupAll );
extern const char* D3DGlobal_FormatToString( D3DFORMAT format );
extern DWORD D3DGlobal_GetRegistryValue( const char *key, const char *section, DWORD defaultValue );
extern void D3DGlobal_CPU_Detect();

//==================================================================================
// Redundant state filter
//----------------------------------------------------------------------------------
// Every D3D9 call goes through the Remix bridge (IPC) when Remix is loaded, so
// dropping calls that would not change device state is a real win. The shadow
// copy is invalidated whenever the device state becomes unknown (creation, Reset).
//==================================================================================
#define D3DCACHE_MAX_RS			256
#define D3DCACHE_MAX_TSS_STAGE	8
#define D3DCACHE_MAX_TSS		33
#define D3DCACHE_MAX_SAMPLER	16
#define D3DCACHE_MAX_SS			14
#define D3DCACHE_MAX_BONES		64	// WORLDMATRIX(1..64), GPU skinning bones
#define D3DCACHE_MAX_XFORM		(11 + D3DCACHE_MAX_BONES)	// VIEW, PROJECTION, WORLD, TEXTURE0..7, bones

typedef struct D3DStateCache_s
{
	DWORD					rs[D3DCACHE_MAX_RS];
	bool					rsValid[D3DCACHE_MAX_RS];
	DWORD					tss[D3DCACHE_MAX_TSS_STAGE][D3DCACHE_MAX_TSS];
	bool					tssValid[D3DCACHE_MAX_TSS_STAGE][D3DCACHE_MAX_TSS];
	DWORD					ss[D3DCACHE_MAX_SAMPLER][D3DCACHE_MAX_SS];
	bool					ssValid[D3DCACHE_MAX_SAMPLER][D3DCACHE_MAX_SS];
	IDirect3DBaseTexture9*	tex[D3DCACHE_MAX_SAMPLER];
	bool					texValid[D3DCACHE_MAX_SAMPLER];
	D3DMATRIX				xform[D3DCACHE_MAX_XFORM];
	bool					xformValid[D3DCACHE_MAX_XFORM];
	DWORD					fvf;
	bool					fvfValid;
	IDirect3DVertexBuffer9*	stream0;
	UINT					stream0Offset;
	UINT					stream0Stride;
	bool					stream0Valid;
	IDirect3DIndexBuffer9*	indices;
	bool					indicesValid;
	// GL texture unit (+1) whose state was last applied to each sampler, 0 = unknown.
	// Units are compacted onto samplers (and Remix mode skips lightmap units), so the
	// per-unit 'changed' flags can't tell when a sampler holds another unit's state.
	int						samplerSourceTMU[D3DCACHE_MAX_SAMPLER];
	// per-frame counters for the title-bar stats
	int						issued;
	int						filtered;
} D3DStateCache_t;

extern D3DStateCache_t D3DStateCache;

// D3D calls that reach the device (through the Remix bridge: one IPC command each), per frame
enum { D3DCALL_RS = 0, D3DCALL_TSS, D3DCALL_SS, D3DCALL_TEX, D3DCALL_XFORM, D3DCALL_FVF, D3DCALL_STREAM, D3DCALL_INDICES, D3DCALL_LOCK, D3DCALL_DRAW, D3DCALL_MAX };
extern int g_d3dCalls[D3DCALL_MAX];

inline void D3DCache_Invalidate()
{
	int issued = D3DStateCache.issued, filtered = D3DStateCache.filtered;
	memset( &D3DStateCache, 0, sizeof(D3DStateCache) );
	D3DStateCache.issued = issued;
	D3DStateCache.filtered = filtered;
}

// Texture objects can be freed and reallocated at the same address, so any
// texture release drops the cached bindings instead of trusting pointer equality.
inline void D3DCache_InvalidateTextures()
{
	memset( D3DStateCache.texValid, 0, sizeof(D3DStateCache.texValid) );
}

// DrawPrimitiveUP / DrawIndexedPrimitiveUP reset stream 0 and the index buffer.
inline void D3DCache_InvalidateStreams()
{
	D3DStateCache.stream0Valid = false;
	D3DStateCache.indicesValid = false;
}

inline HRESULT D3DCache_SetRenderState( D3DRENDERSTATETYPE state, DWORD value )
{
	if (D3DGlobal.settings.stateFilter && (unsigned)state < D3DCACHE_MAX_RS) {
		if (D3DStateCache.rsValid[state] && D3DStateCache.rs[state] == value) {
			++D3DStateCache.filtered;
			return D3D_OK;
		}
		D3DStateCache.rs[state] = value;
		D3DStateCache.rsValid[state] = true;
	}
	++D3DStateCache.issued;
	++g_d3dCalls[D3DCALL_RS];
	return D3DGlobal.pDevice->SetRenderState( state, value );
}

inline HRESULT D3DCache_SetTextureStageState( DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value )
{
	if (D3DGlobal.settings.stateFilter && stage < D3DCACHE_MAX_TSS_STAGE && (unsigned)type < D3DCACHE_MAX_TSS) {
		if (D3DStateCache.tssValid[stage][type] && D3DStateCache.tss[stage][type] == value) {
			++D3DStateCache.filtered;
			return D3D_OK;
		}
		D3DStateCache.tss[stage][type] = value;
		D3DStateCache.tssValid[stage][type] = true;
	}
	++D3DStateCache.issued;
	++g_d3dCalls[D3DCALL_TSS];
	return D3DGlobal.pDevice->SetTextureStageState( stage, type, value );
}

inline HRESULT D3DCache_SetSamplerState( DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD value )
{
	if (D3DGlobal.settings.stateFilter && sampler < D3DCACHE_MAX_SAMPLER && (unsigned)type < D3DCACHE_MAX_SS) {
		if (D3DStateCache.ssValid[sampler][type] && D3DStateCache.ss[sampler][type] == value) {
			++D3DStateCache.filtered;
			return D3D_OK;
		}
		D3DStateCache.ss[sampler][type] = value;
		D3DStateCache.ssValid[sampler][type] = true;
	}
	++D3DStateCache.issued;
	++g_d3dCalls[D3DCALL_SS];
	return D3DGlobal.pDevice->SetSamplerState( sampler, type, value );
}

inline HRESULT D3DCache_SetTexture( DWORD sampler, IDirect3DBaseTexture9 *pTexture )
{
	if (D3DGlobal.settings.stateFilter && sampler < D3DCACHE_MAX_SAMPLER) {
		if (D3DStateCache.texValid[sampler] && D3DStateCache.tex[sampler] == pTexture) {
			++D3DStateCache.filtered;
			return D3D_OK;
		}
		D3DStateCache.tex[sampler] = pTexture;
		D3DStateCache.texValid[sampler] = true;
	}
	++D3DStateCache.issued;
	++g_d3dCalls[D3DCALL_TEX];
	return D3DGlobal.pDevice->SetTexture( sampler, pTexture );
}

inline int D3DCache_TransformSlot( D3DTRANSFORMSTATETYPE state )
{
	if (state == D3DTS_VIEW) return 0;
	if (state == D3DTS_PROJECTION) return 1;
	if (state == D3DTS_WORLD) return 2;
	if (state >= D3DTS_TEXTURE0 && state <= D3DTS_TEXTURE7) return 3 + (state - D3DTS_TEXTURE0);
	if (state > D3DTS_WORLD && state <= D3DTS_WORLDMATRIX(D3DCACHE_MAX_BONES)) return 10 + (state - D3DTS_WORLD);
	return -1;
}

inline HRESULT D3DCache_SetTransform( D3DTRANSFORMSTATETYPE state, const D3DMATRIX *pMatrix )
{
	int slot = D3DGlobal.settings.stateFilter ? D3DCache_TransformSlot( state ) : -1;
	if (slot >= 0) {
		if (D3DStateCache.xformValid[slot] && !memcmp( &D3DStateCache.xform[slot], pMatrix, sizeof(D3DMATRIX) )) {
			++D3DStateCache.filtered;
			return D3D_OK;
		}
		D3DStateCache.xform[slot] = *pMatrix;
		D3DStateCache.xformValid[slot] = true;
	}
	++D3DStateCache.issued;
	++g_d3dCalls[D3DCALL_XFORM];
	return D3DGlobal.pDevice->SetTransform( state, pMatrix );
}

inline HRESULT D3DCache_SetFVF( DWORD fvf )
{
	if (D3DGlobal.settings.stateFilter) {
		if (D3DStateCache.fvfValid && D3DStateCache.fvf == fvf) {
			++D3DStateCache.filtered;
			return D3D_OK;
		}
		D3DStateCache.fvf = fvf;
		D3DStateCache.fvfValid = true;
	}
	++D3DStateCache.issued;
	++g_d3dCalls[D3DCALL_FVF];
	return D3DGlobal.pDevice->SetFVF( fvf );
}

inline HRESULT D3DCache_SetStreamSource0( IDirect3DVertexBuffer9 *pVB, UINT offset, UINT stride )
{
	if (D3DGlobal.settings.stateFilter) {
		if (D3DStateCache.stream0Valid && D3DStateCache.stream0 == pVB &&
			D3DStateCache.stream0Offset == offset && D3DStateCache.stream0Stride == stride) {
			++D3DStateCache.filtered;
			return D3D_OK;
		}
		D3DStateCache.stream0 = pVB;
		D3DStateCache.stream0Offset = offset;
		D3DStateCache.stream0Stride = stride;
		D3DStateCache.stream0Valid = true;
	}
	++D3DStateCache.issued;
	++g_d3dCalls[D3DCALL_STREAM];
	return D3DGlobal.pDevice->SetStreamSource( 0, pVB, offset, stride );
}

inline HRESULT D3DCache_SetIndices( IDirect3DIndexBuffer9 *pIB )
{
	if (D3DGlobal.settings.stateFilter) {
		if (D3DStateCache.indicesValid && D3DStateCache.indices == pIB) {
			++D3DStateCache.filtered;
			return D3D_OK;
		}
		D3DStateCache.indices = pIB;
		D3DStateCache.indicesValid = true;
	}
	++D3DStateCache.issued;
	++g_d3dCalls[D3DCALL_INDICES];
	return D3DGlobal.pDevice->SetIndices( pIB );
}

#endif //QINDIEGL_D3D_GLOBAL_H