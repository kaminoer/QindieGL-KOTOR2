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
#include "d3d_wrapper.hpp"
#include "d3d_global.hpp"
#include "d3d_state.hpp"
#include "d3d_utils.hpp"
#include "d3d_immediate.hpp"
#include "d3d_array.hpp"
#include "d3d_extension.hpp"
#include "d3d_matrix_stack.hpp"
#include <emmintrin.h>

//!DO NOT UNCOMMENT THIS UNLESS YOU MAKE PERFORMANCE TESTS!
//#define VA_USE_IMMEDIATE_MODE

// Frame-level draw diagnostics
extern int g_qglFrameCount;
int s_drawApiCalls = 0;    // glDrawArrays/glDrawElements calls
int s_lockCalls = 0;       // Lock() entries
int s_lockFails = 0;       // Lock() early returns
int s_dipCalls = 0;        // DrawPrimitive() that actually issued DIP
int s_dipSkips = 0;        // DrawPrimitive() early returns
static int s_drawFirstVertex = 0; // GL index of the first vertex of the current draw

// adds the time spent in a GL draw call to g_qglDrawTicks
struct D3DDrawTimer {
	LARGE_INTEGER t0;
	D3DDrawTimer() { QueryPerformanceCounter(&t0); }
	~D3DDrawTimer() { extern long long g_qglDrawTicks; LARGE_INTEGER t1; QueryPerformanceCounter(&t1); g_qglDrawTicks += t1.QuadPart - t0.QuadPart; }
};

//==================================================================================
// Vertex arrays
//==================================================================================

template<typename T> 
static void D3DVA_CopyArrayToFloatsInternal( const D3DVAInfo *pVAInfo, int index, GLfloat *out )
{
	GLsizei stride = pVAInfo->stride;
	if (!stride) stride = sizeof(T) * pVAInfo->elementCount;
	const T *data = reinterpret_cast<const T*>(pVAInfo->data + index * stride);
	for (int i = 0; i < pVAInfo->elementCount; ++i)
		out[i] = (GLfloat)data[i] / std::numeric_limits<T>::max();
}
static void D3DVA_CopyArrayToFloatsInternalFloat( const D3DVAInfo *pVAInfo, int index, GLfloat *out )
{
	GLsizei stride = pVAInfo->stride;
	if (!stride) stride = sizeof(GLfloat) * pVAInfo->elementCount;
	const GLfloat *data = reinterpret_cast<const GLfloat*>(pVAInfo->data + index * stride);
	memcpy( out, data, pVAInfo->elementCount * sizeof(GLfloat) );
}
static void D3DVA_CopyArrayToFloatsInternalDouble( const D3DVAInfo *pVAInfo, int index, GLfloat *out )
{
	GLsizei stride = pVAInfo->stride;
	if (!stride) stride = sizeof(GLdouble) * pVAInfo->elementCount;
	const GLdouble *data = reinterpret_cast<const GLdouble*>(pVAInfo->data + index * stride);
	for (int i = 0; i < pVAInfo->elementCount; ++i)
		out[i] = static_cast<GLfloat>( data[i] );
}

static void D3DVA_CopyArrayToFloats( const D3DVAInfo *pVAInfo, int index, GLfloat *out )
{
	switch (pVAInfo->elementType)
	{
	case GL_BYTE:
		D3DVA_CopyArrayToFloatsInternal<GLbyte>(pVAInfo, index, out);
		break;
	case GL_UNSIGNED_BYTE:
		D3DVA_CopyArrayToFloatsInternal<GLubyte>(pVAInfo, index, out);
		break;
	case GL_SHORT:
		D3DVA_CopyArrayToFloatsInternal<GLshort>(pVAInfo, index, out);
		break;
	case GL_UNSIGNED_SHORT:
		D3DVA_CopyArrayToFloatsInternal<GLushort>(pVAInfo, index, out);
		break;
	case GL_INT:
		D3DVA_CopyArrayToFloatsInternal<GLint>(pVAInfo, index, out);
		break;
	case GL_UNSIGNED_INT:
		D3DVA_CopyArrayToFloatsInternal<GLuint>(pVAInfo, index, out);
		break;
	case GL_DOUBLE:
		D3DVA_CopyArrayToFloatsInternalDouble(pVAInfo, index, out);
		break;
	case GL_FLOAT:
	default:
		D3DVA_CopyArrayToFloatsInternalFloat(pVAInfo, index, out);
		break;
	}
}

template<typename T> 
static void D3DVA_CopyArrayToUBytesInternal( const D3DVAInfo *pVAInfo, int index, GLubyte *out )
{
	GLsizei stride = pVAInfo->stride;
	if (!stride) stride = sizeof(T) * pVAInfo->elementCount;
	const T *data = reinterpret_cast<const T*>(pVAInfo->data + index * stride);
	for (int i = 0; i < pVAInfo->elementCount; ++i)
		out[i] = static_cast<GLubyte>(QINDIEGL_CLAMP((GLfloat)data[i] * 255 / std::numeric_limits<T>::max()));
}
template<typename T> 
static void D3DVA_CopyArrayToUBytesInternalFloat( const D3DVAInfo *pVAInfo, int index, GLubyte *out )
{
	GLsizei stride = pVAInfo->stride;
	if (!stride) stride = sizeof(T) * pVAInfo->elementCount;
	const T *data = reinterpret_cast<const T*>(pVAInfo->data + index * stride);
	for (int i = 0; i < pVAInfo->elementCount; ++i)
		out[i] = static_cast<GLubyte>(QINDIEGL_CLAMP((GLfloat)data[i] * 255));
}
static void D3DVA_CopyArrayToUBytesInternalUByte( const D3DVAInfo *pVAInfo, int index, GLubyte *out )
{
	GLsizei stride = pVAInfo->stride;
	if (!stride) stride = pVAInfo->elementCount;
	const GLubyte *data = reinterpret_cast<const GLubyte*>(pVAInfo->data + index * stride);
	memcpy( out, data, pVAInfo->elementCount * sizeof(GLubyte) );
}

static void D3DVA_CopyArrayToUBytes( const D3DVAInfo *pVAInfo, int index, GLubyte *out )
{
	switch (pVAInfo->elementType)
	{
	case GL_BYTE:
		D3DVA_CopyArrayToUBytesInternal<GLbyte>(pVAInfo, index, out);
		break;
	case GL_SHORT:
		D3DVA_CopyArrayToUBytesInternal<GLshort>(pVAInfo, index, out);
		break;
	case GL_UNSIGNED_SHORT:
		D3DVA_CopyArrayToUBytesInternal<GLushort>(pVAInfo, index, out);
		break;
	case GL_INT:
		D3DVA_CopyArrayToUBytesInternal<GLint>(pVAInfo, index, out);
		break;
	case GL_UNSIGNED_INT:
		D3DVA_CopyArrayToUBytesInternal<GLuint>(pVAInfo, index, out);
		break;
	case GL_FLOAT:
		D3DVA_CopyArrayToUBytesInternalFloat<GLfloat>(pVAInfo, index, out);
		break;
	case GL_DOUBLE:
		D3DVA_CopyArrayToUBytesInternalFloat<GLdouble>(pVAInfo, index, out);
		break;
	case GL_UNSIGNED_BYTE:
	default:
		D3DVA_CopyArrayToUBytesInternalUByte(pVAInfo, index, out);
		break;
	}
}

//---------------------------------------------------
// D3DDynBuffer
//---------------------------------------------------
// Each buffer is an append-only ring: a write lands
// after the previous one with D3DLOCK_NOOVERWRITE, so
// the driver never has to rename the buffer, and only
// a wrap issues D3DLOCK_DISCARD. Through the Remix
// bridge this also keeps each Lock's transfer limited
// to the bytes actually written.
//---------------------------------------------------

void D3DDynBuffer :: Init( D3DFORMAT fmt, UINT initialSize, UINT maxBytes )
{
	vb = nullptr;
	ib = nullptr;
	indexFormat = fmt;
	size = initialSize;
	cursor = 0;
	maxSize = maxBytes;
}

void D3DDynBuffer :: Release()
{
	if (vb) {
		vb->Release();
		vb = nullptr;
	}
	if (ib) {
		ib->Release();
		ib = nullptr;
	}
	cursor = 0;
	// a new buffer may come back at the same address
	D3DCache_InvalidateStreams();
}

void D3DDynBuffer :: Grow()
{
	if (size * 2 > maxSize)
		return;
	Release();
	size *= 2;
}

void* D3DDynBuffer :: Lock( UINT bytes, UINT align, UINT *pOffset, bool *pWrapped )
{
	*pWrapped = false;

	DWORD flags = D3DLOCK_NOOVERWRITE;
	UINT offset = (cursor + align - 1) & ~(align - 1);

	if ((!vb && !ib) || bytes > size) {
		if (bytes > size) {
			UINT newSize = size ? size : 65536;
			while (newSize < bytes)
				newSize *= 2;
			size = newSize;
			if (maxSize < size)
				maxSize = size;
		}
		Release();

		// software vertex processing (GPU skinning on a mixed-VP device) can only read
		// buffers created for it; DXVK ignores the flag
		const DWORD usage = D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY | (D3DGlobal.gpuSkinMaxIndex ? D3DUSAGE_SOFTWAREPROCESSING : 0);
		HRESULT hr;
		if (indexFormat == D3DFMT_UNKNOWN)
			hr = D3DGlobal.pDevice->CreateVertexBuffer( size, usage, 0, D3DPOOL_DEFAULT, &vb, nullptr );
		else
			hr = D3DGlobal.pDevice->CreateIndexBuffer( size, usage, indexFormat, D3DPOOL_DEFAULT, &ib, nullptr );
		if (FAILED(hr)) {
			D3DGlobal.lastError = hr;
			vb = nullptr;
			ib = nullptr;
			return nullptr;
		}
		offset = 0;
		flags = D3DLOCK_DISCARD;
		*pWrapped = true;
	} else if (offset + bytes > size) {
		offset = 0;
		flags = D3DLOCK_DISCARD;
		*pWrapped = true;
	}

	void *pData = nullptr;
	HRESULT hr = vb ? vb->Lock( offset, bytes, &pData, flags ) : ib->Lock( offset, bytes, &pData, flags );
	if (FAILED(hr)) {
		D3DGlobal.lastError = hr;
		return nullptr;
	}

	cursor = offset + bytes;
	*pOffset = offset;
	++g_d3dCalls[D3DCALL_LOCK];
	return pData;
}

void D3DDynBuffer :: Unlock()
{
	if (vb)
		vb->Unlock();
	else if (ib)
		ib->Unlock();
}

//---------------------------------------------------
// D3DVABuffer
//---------------------------------------------------
// Draws whose arrays and indices all come from VBOs
// that were not written in the last two frames are
// converted once into a pool buffer and replayed from
// there on later frames. The pool holds exactly the
// bytes the streaming path would have produced, and
// the DrawIndexedPrimitive arguments are unchanged,
// so Remix sees the same geometry and hashes.
// Everything else is streamed through the ring.
//---------------------------------------------------

static const UINT c_StreamVBSize	= 4u << 20;
static const UINT c_StreamIBSize	= 1u << 20;
static const UINT c_PoolVBSize		= 32u << 20;
static const UINT c_PoolVBMax		= 256u << 20;
static const UINT c_PoolIBSize		= 8u << 20;
static const UINT c_PoolIBMax		= 64u << 20;

static bool s_vaGrowPending = false;

D3DVABuffer :: D3DVABuffer()
{
	m_streamVB.Init( D3DFMT_UNKNOWN, c_StreamVBSize, c_StreamVBSize );
	m_streamIB[0].Init( D3DFMT_INDEX16, c_StreamIBSize, c_StreamIBSize );
	m_streamIB[1].Init( D3DFMT_INDEX32, c_StreamIBSize, c_StreamIBSize );
	m_poolVB.Init( D3DFMT_UNKNOWN, c_PoolVBSize, c_PoolVBMax );
	m_poolIB[0].Init( D3DFMT_INDEX16, c_PoolIBSize, c_PoolIBMax );
	m_poolIB[1].Init( D3DFMT_INDEX32, c_PoolIBSize / 4, c_PoolIBMax );
	m_lastEvictFrame = -100;
	memset( &m_format, 0, sizeof(m_format) );
	memset( &m_stats, 0, sizeof(m_stats) );
	memset( &m_lastStats, 0, sizeof(m_lastStats) );
	m_vertexSize = 0;
	m_indexSize = 2;
	m_lockFirst = 0;
	m_lockCount = 0;
	m_primitiveType = 0;
	m_primitiveIndexCount = 0;
	m_startIndex = 0;
	m_skinMaxIndex = 0;
	m_streamReason = VAREJ_NONE;
	s_vaGrowPending = false;
}

D3DVABuffer :: ~D3DVABuffer()
{
	logPrintf("D3DVABuffer: stream %.2f mb vertex / %.2f mb index, pool %.2f mb vertex / %.2f mb index, %u cached draws\n",
		m_streamVB.size / 1048576.0f, (m_streamIB[0].size + m_streamIB[1].size) / 1048576.0f,
		m_poolVB.size / 1048576.0f, (m_poolIB[0].size + m_poolIB[1].size) / 1048576.0f, (unsigned)m_cache.size() );

	m_streamVB.Release();
	m_streamIB[0].Release();
	m_streamIB[1].Release();
	m_poolVB.Release();
	m_poolIB[0].Release();
	m_poolIB[1].Release();
}

void D3DVABuffer :: ResetSwapFrame()
{
	m_lastStats = m_stats;
	memset( &m_stats, 0, sizeof(m_stats) );

	// the pool overflowed on consecutive frames: the static set doesn't fit, so grow it
	if (s_vaGrowPending) {
		s_vaGrowPending = false;
		m_cache.clear();
		m_poolVB.Grow();
		m_poolIB[0].Grow();
		m_poolIB[1].Grow();
		logPrintf("D3DVABuffer: draw cache pool grown to %.2f mb vertex / %.2f mb index\n",
			m_poolVB.size / 1048576.0f, m_poolIB[0].size / 1048576.0f );
	}
}

void D3DVABuffer :: OnPoolWrapped()
{
	// pool contents were discarded, every entry pointing into it is gone
	if (m_cache.empty())
		return;
	m_cache.clear();
	++m_stats.evictions;
	if (m_lastEvictFrame >= g_qglFrameCount - 2)
		s_vaGrowPending = true;
	m_lastEvictFrame = g_qglFrameCount;
}

GLfloat* D3DVABuffer :: LockStreamVertices( UINT bytes, UINT *pOffset )
{
	bool wrapped;
	GLfloat *p = (GLfloat*)m_streamVB.Lock( bytes, 16, pOffset, &wrapped );
	if (p)
		m_stats.streamedBytes += bytes;
	return p;
}

void D3DVABuffer :: SetupTexCoords( const float *texcoords, const float *position, const float *normal, int stage, float *out_texcoords )
{
	if (!D3DState.EnableState.texGenEnabled[stage]) {
		memcpy( out_texcoords, texcoords, sizeof(float)*4 );
		return;
	}

	const float *in_coords = texcoords;
	float *out_coords = out_texcoords;

	GLenum currentGen( ~0u );
	float tr_position[4];
	float tr_normal[3];

	for (int i = 0; i < 4; ++i, ++in_coords, ++out_coords) {
		if (!(D3DState.EnableState.texGenEnabled[stage] & (1 << i))) {
			*out_coords = *in_coords;
		} else {
			if (currentGen != D3DState.TextureState.TexGen[stage][i].mode) {
				if (D3DState.TextureState.TexGen[stage][i].trVertex)
					D3DState.TextureState.TexGen[stage][i].trVertex( position, tr_position );
				if (D3DState.TextureState.TexGen[stage][i].trNormal)
					D3DState.TextureState.TexGen[stage][i].trNormal( normal, tr_normal );
				currentGen = D3DState.TextureState.TexGen[stage][i].mode;
			}
			D3DState.TextureState.TexGen[stage][i].func( stage, i, tr_position, tr_normal, out_coords );
		}
	}
}

void D3DVABuffer :: ComputeFormat( D3DVAFormat &fmt ) const
{
	//Compute vertex size and FVF
	fmt.skinning = D3DState.EnableState.vertexProgramEnabled &&
		(D3DState.ClientVertexArrayState.vertexArrayEnable & VA_ENABLE_WEIGHT_BIT) &&
		(D3DState.ClientVertexArrayState.vertexArrayEnable & VA_ENABLE_COLOR2_BIT);
	fmt.gpuSkin = fmt.skinning && D3DGlobal.gpuSkinMaxIndex > 0 &&
		D3DState.ClientVertexArrayState.vertexInfo.elementType == GL_FLOAT &&
		D3DState.ClientVertexArrayState.weightInfo.elementType == GL_FLOAT;
	DWORD fvf;
	GLsizei vertexSize;
	if (fmt.gpuSkin) {
		// bind-pose position, 3 blend weights (the 4th is implied), 4 UBYTE4 blend indices
		fvf = D3DFVF_DIFFUSE | D3DFVF_XYZB4 | D3DFVF_LASTBETA_UBYTE4;
		fmt.numVertexCoords = 3;
		vertexSize = 3 + 3 + 1 + 1;
	} else {
		fvf = (D3DFVF_DIFFUSE) | ((D3DState.ClientVertexArrayState.vertexInfo.elementCount == 4) ? D3DFVF_XYZW : D3DFVF_XYZ);
		fmt.numVertexCoords = (D3DState.ClientVertexArrayState.vertexInfo.elementCount == 4) ? 4 : 3;
		vertexSize = fmt.numVertexCoords + 1;
	}

	fmt.skinNormalSource = 0;
	if (fmt.gpuSkin) {
		// Remix skins positions and normals together and requires a float normal
		// buffer on every skinned draw. KOTOR's bump-mapped skinning programs read
		// no vertex.normal but a tangent basis from attributes 12..14 (14 = normal).
		const DWORD vaEnable = D3DState.ClientVertexArrayState.vertexArrayEnable;
		const D3DVAInfo &tn = D3DState.ClientVertexArrayState.texCoordInfo[6];
		if ((vaEnable & VA_ENABLE_NORMAL_BIT) && D3DState.ClientVertexArrayState.normalInfo.elementType == GL_FLOAT &&
			D3DState.ClientVertexArrayState.normalInfo.data)
			fmt.skinNormalSource = 1;
		else if ((vaEnable & (1 << (VA_TEXTURE_BIT_SHIFT + 6))) && tn.elementType == GL_FLOAT && tn.elementCount >= 3 && tn.data)
			fmt.skinNormalSource = 2;
		vertexSize += 3;
		fvf |= D3DFVF_NORMAL;
	} else if (D3DState.ClientVertexArrayState.vertexArrayEnable & VA_ENABLE_NORMAL_BIT) {
		vertexSize += D3DState.ClientVertexArrayState.normalInfo.elementCount;
		fvf |= D3DFVF_NORMAL;
	}

	// For skinning draws, secondary color carries bone indices — don't output as specular
	if (!fmt.skinning && (D3DState.ClientVertexArrayState.vertexArrayEnable & (VA_ENABLE_COLOR2_BIT|VA_ENABLE_FOG_BIT))) {
		++vertexSize;
		fvf |= D3DFVF_SPECULAR;
	}

	int numSamplers = 0;
	for ( int j = 0; j < MAX_D3D_TMU; ++j )
		fmt.texCoordSizes[j] = 0;
	for ( int j = 0; j < D3DGlobal.maxActiveTMU; ++j ) {
		if (D3DState.EnableState.textureEnabled[j]) {
			int tcFloats = D3DState.ClientVertexArrayState.texCoordInfo[j].elementCount;
			if (tcFloats < 1 || tcFloats > 4) tcFloats = 2;
			fmt.texCoordSizes[j] = tcFloats;
			vertexSize += tcFloats;
			switch (tcFloats) {
				case 1: fvf |= D3DFVF_TEXCOORDSIZE1(numSamplers); break;
				case 2: fvf |= D3DFVF_TEXCOORDSIZE2(numSamplers); break;
				case 3: fvf |= D3DFVF_TEXCOORDSIZE3(numSamplers); break;
				case 4: fvf |= D3DFVF_TEXCOORDSIZE4(numSamplers); break;
			}
			++numSamplers;
		}
	}
	fvf |= (numSamplers << D3DFVF_TEXCOUNT_SHIFT);

	fmt.fvf = fvf;
	fmt.vertexSize = vertexSize;
}

// c[16].z of the KOTOR2 skinning VPs: scales the bone indices to register offsets
static float D3DVA_BoneScale()
{
	const float boneScale = GetVPEnvParams()[16][2];
	return (boneScale < 1.0f) ? 3.0f : boneScale; // safety fallback
}

// Skinned vertices for indexed vertex blending: the bind pose plus the blend data,
// laid out as D3DFVF_XYZB4 | D3DFVF_LASTBETA_UBYTE4. Palette bone k (VP registers
// c[18+3k..20+3k]) becomes blend index k+1; index 0 is the identity WORLD the draw
// is issued with, so Remix captures palette bone k as joint k+1. Influences without
// weight repeat the vertex's main bone: a mesh bound to one bone then uses a single
// index, which Remix treats as a rigid mesh.
void D3DVABuffer :: FillSkinnedVertices( GLfloat *pLockedVertices, GLint first, GLsizei count, const D3DVAFormat &fmt )
{
	struct SkinTimer {
		LARGE_INTEGER t0;
		SkinTimer() { QueryPerformanceCounter(&t0); }
		~SkinTimer() { extern long long g_qglSkinTicks; LARGE_INTEGER t1; QueryPerformanceCounter(&t1); g_qglSkinTicks += t1.QuadPart - t0.QuadPart; }
	} skinTimer;
	static bool s_warnedBadIndex = false;

	const D3DVAInfo &viPos = D3DState.ClientVertexArrayState.vertexInfo;
	const GLsizei vStride = viPos.stride ? viPos.stride : sizeof(GLfloat) * viPos.elementCount;
	const GLubyte *vBase = viPos.data;

	const bool hasNormal = (fmt.fvf & D3DFVF_NORMAL) != 0;
	const D3DVAInfo *viNorm = (fmt.skinNormalSource == 1) ? &D3DState.ClientVertexArrayState.normalInfo :
							  (fmt.skinNormalSource == 2) ? &D3DState.ClientVertexArrayState.texCoordInfo[6] : nullptr;
	const GLsizei nStride = !viNorm ? 0 : viNorm->stride ? viNorm->stride : (GLsizei)sizeof(GLfloat) * viNorm->elementCount;
	const GLubyte *nBase = viNorm ? viNorm->data : nullptr;

	const D3DVAInfo &viWeight = D3DState.ClientVertexArrayState.weightInfo;
	const GLsizei wStride = viWeight.stride ? viWeight.stride : sizeof(GLfloat) * viWeight.elementCount;
	const GLubyte *wBase = viWeight.data;
	const int numWeights = (viWeight.elementCount < 4) ? viWeight.elementCount : 4;

	const D3DVAInfo &viBoneIdx = D3DState.ClientVertexArrayState.color2Info;
	GLsizei biStride = viBoneIdx.stride;
	if (!biStride)
		biStride = (viBoneIdx.elementType == GL_FLOAT) ? sizeof(GLfloat) * viBoneIdx.elementCount :
				   (viBoneIdx.elementType == GL_SHORT) ? sizeof(GLshort) * viBoneIdx.elementCount : viBoneIdx.elementCount;
	const GLubyte *biBase = viBoneIdx.data;
	const int numBoneIdx = (viBoneIdx.elementCount < 4) ? viBoneIdx.elementCount : 4;

	const float boneScale = D3DVA_BoneScale();

	struct { GLsizei stride; const GLubyte *base; int floats; } skinTC[MAX_D3D_TMU];
	int numSkinTC = 0;
	for (int j = 0; j < D3DGlobal.maxActiveTMU; ++j) {
		if (!D3DState.EnableState.textureEnabled[j])
			continue;
		const DWORD vaTextureBit = 1 << (VA_TEXTURE_BIT_SHIFT + j);
		const D3DVAInfo &ti = D3DState.ClientVertexArrayState.texCoordInfo[j];
		const bool enabled = (D3DState.ClientVertexArrayState.vertexArrayEnable & vaTextureBit) != 0;
		skinTC[numSkinTC].stride = enabled ? (ti.stride ? ti.stride : sizeof(GLfloat) * ti.elementCount) : 0;
		skinTC[numSkinTC].base = enabled ? ti.data : nullptr;
		skinTC[numSkinTC].floats = fmt.texCoordSizes[j];
		++numSkinTC;
	}

	int maxIndex = 1;
	for (GLsizei i = 0; i < count; ++i) {
		const int idx = first + i;

		// GL fills missing attribute components with (0, 0, 0, 1)
		float w[4] = { 0, 0, 0, 1 };
		const float *pw = (const float*)(wBase + idx * wStride);
		for (int b = 0; b < numWeights; ++b)
			w[b] = pw[b];

		float bi[4] = { 0, 0, 0, 1 };
		const GLubyte *pbi = biBase + idx * biStride;
		for (int b = 0; b < numBoneIdx; ++b) {
			if (viBoneIdx.elementType == GL_FLOAT)
				bi[b] = ((const float*)pbi)[b];
			else if (viBoneIdx.elementType == GL_SHORT)
				bi[b] = (float)((const short*)pbi)[b];
			else
				bi[b] = (float)pbi[b];
		}

		// ARL floors the scaled index; bone rows start at c[18 + offset]
		BYTE index[4];
		int mainIndex = 0;
		float mainWeight = 0.0f;
		for (int b = 0; b < 4; ++b) {
			const int offset = (int)floorf( bi[b] * boneScale );
			const bool valid = offset >= 0 && (offset % 3) == 0 && offset + 20 < MAX_VP_ENV_PARAMS;
			index[b] = valid ? (BYTE)(offset / 3 + 1) : 0;
			if (valid && w[b] != 0.0f && (!mainIndex || fabsf( w[b] ) > mainWeight)) {
				mainIndex = index[b];
				mainWeight = fabsf( w[b] );
			}
			if (!valid && w[b] != 0.0f && !s_warnedBadIndex) {
				s_warnedBadIndex = true;
				logPrintf("WARNING: GPU skinning: bone index %g (scale %g) is outside the palette\n", bi[b], boneScale);
			}
		}
		if (!mainIndex)
			mainIndex = index[0] ? index[0] : 1;
		for (int b = 0; b < 4; ++b) {
			if (!index[b] || w[b] == 0.0f)
				index[b] = (BYTE)mainIndex;
			if (index[b] > maxIndex)
				maxIndex = index[b];
		}

		const float *pos = (const float*)(vBase + idx * vStride);
		pLockedVertices[0] = pos[0];
		pLockedVertices[1] = pos[1];
		pLockedVertices[2] = pos[2];
		pLockedVertices[3] = w[0];
		pLockedVertices[4] = w[1];
		pLockedVertices[5] = w[2];
		memcpy( pLockedVertices + 6, index, 4 );
		pLockedVertices += 7;

		if (hasNormal) {
			if (nBase) {
				memcpy( pLockedVertices, nBase + idx * nStride, sizeof(float) * 3 );
			} else {
				pLockedVertices[0] = pLockedVertices[1] = 0.0f;
				pLockedVertices[2] = 1.0f;
			}
			pLockedVertices += 3;
		}

		// Diffuse color: white (VP active)
		*(DWORD*)pLockedVertices = 0xFFFFFFFF;
		++pLockedVertices;

		for (int t = 0; t < numSkinTC; ++t) {
			if (skinTC[t].base)
				memcpy( pLockedVertices, skinTC[t].base + idx * skinTC[t].stride, sizeof(float) * skinTC[t].floats );
			else
				memset( pLockedVertices, 0, sizeof(float) * skinTC[t].floats );
			pLockedVertices += skinTC[t].floats;
		}
	}
	m_skinMaxIndex = maxIndex;
}

// Bones for a GPU-skinned draw. The VP multiplies the bind-pose position by three
// bone rows and then by MODELVIEW; D3D multiplies row vectors from the left, so each
// bone goes in transposed and followed by the WORLD this draw would have used.
// WORLD itself (= WORLDMATRIX(0)) is identity during the draw: Remix combines WORLD
// with the bones when fusedWorldViewMode is World, and identity keeps that right in
// every mode.
static void D3DVA_BeginGpuSkin( int maxIndex )
{
	float (*vpEnv)[4] = GetVPEnvParams();
	const D3DXMATRIX &world = D3DState_GetAppliedWorld();
	for (int k = 1; k <= maxIndex; ++k) {
		const float *r0 = vpEnv[18 + 3 * (k - 1)];
		const float *r1 = vpEnv[19 + 3 * (k - 1)];
		const float *r2 = vpEnv[20 + 3 * (k - 1)];
		const D3DXMATRIX bone( r0[0], r1[0], r2[0], 0.0f,
							   r0[1], r1[1], r2[1], 0.0f,
							   r0[2], r1[2], r2[2], 0.0f,
							   r0[3], r1[3], r2[3], 1.0f );
		D3DXMATRIX m;
		D3DXMatrixMultiply( &m, &bone, &world );
		D3DCache_SetTransform( D3DTS_WORLDMATRIX(k), &m );
	}
	static const D3DXMATRIX identity( 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 );
	D3DCache_SetTransform( D3DTS_WORLD, &identity );
	D3DCache_SetRenderState( D3DRS_VERTEXBLEND, D3DVBF_3WEIGHTS );
	D3DCache_SetRenderState( D3DRS_INDEXEDVERTEXBLENDENABLE, TRUE );
	extern int g_qglGpuSkinDraws;
	++g_qglGpuSkinDraws;
}

static void D3DVA_EndGpuSkin()
{
	D3DCache_SetRenderState( D3DRS_VERTEXBLEND, D3DVBF_DISABLE );
	D3DCache_SetRenderState( D3DRS_INDEXEDVERTEXBLENDENABLE, FALSE );
	D3DCache_SetTransform( D3DTS_WORLD, &D3DState_GetAppliedWorld() );
}

static inline bool D3DVA_FastTexGenMode( GLenum mode )
{
	return mode == GL_OBJECT_LINEAR || mode == GL_EYE_LINEAR || mode == GL_SPHERE_MAP ||
		   mode == GL_REFLECTION_MAP_ARB || mode == GL_NORMAL_MAP_ARB;
}

// Texgen draws (environment maps) with float arrays: the slow path's results, but with
// the matrices fetched once per draw instead of per-coordinate function and D3DX calls.
// Returns false without writing anything when the draw needs the slow path.
bool D3DVABuffer :: FillVerticesTexGen( GLfloat *pLockedVertices, GLint first, GLsizei count, const D3DVAFormat &fmt )
{
	const auto &va = D3DState.ClientVertexArrayState;
	const DWORD fvf = fmt.fvf;
	if (fvf & D3DFVF_SPECULAR)
		return false;
	if (va.vertexInfo.elementType != GL_FLOAT || va.vertexInfo._internal.compiledLast >= 0 || !va.vertexInfo.data)
		return false;
	const bool hasNormal = (fvf & D3DFVF_NORMAL) != 0;
	if (hasNormal && (va.normalInfo.elementType != GL_FLOAT || va.normalInfo._internal.compiledLast >= 0 || !va.normalInfo.data))
		return false;
	const bool hasColor = (va.vertexArrayEnable & VA_ENABLE_COLOR_BIT) != 0;
	if (hasColor && (va.colorInfo.elementType != GL_UNSIGNED_BYTE || (va.colorInfo.elementCount != 3 && va.colorInfo.elementCount != 4) ||
					 va.colorInfo._internal.compiledLast >= 0 || !va.colorInfo.data))
		return false;

	struct Stage {
		const GLubyte	*base;			// texcoord array, nullptr if disabled
		GLsizei			stride;
		int				inFloats;
		int				outFloats;
		DWORD			genMask;		// S, T, R, Q bits
		GLenum			mode[4];
		float			plane[4][4];	// object or eye plane per coordinate
	};
	Stage stages[MAX_D3D_TMU];
	int numStages = 0;
	bool anyGen = false, needEye = false, needDir = false, needEyeNormal = false;
	for (int j = 0; j < D3DGlobal.maxActiveTMU; ++j) {
		if (!D3DState.EnableState.textureEnabled[j])
			continue;
		Stage &st = stages[numStages++];
		st.genMask = D3DState.EnableState.texGenEnabled[j] & 0xF;
		st.outFloats = fmt.texCoordSizes[j];
		st.base = nullptr;
		st.stride = 0;
		st.inFloats = 0;
		if (va.vertexArrayEnable & (1 << (VA_TEXTURE_BIT_SHIFT + j))) {
			const D3DVAInfo &ti = va.texCoordInfo[j];
			if (ti.elementType != GL_FLOAT || ti._internal.compiledLast >= 0 || !ti.data)
				return false;
			st.base = ti.data;
			st.inFloats = (ti.elementCount < 4) ? ti.elementCount : 4;
			st.stride = ti.stride ? ti.stride : sizeof(GLfloat) * ti.elementCount;
		}
		for (int c = 0; c < 4; ++c) {
			if (!(st.genMask & (1 << c)))
				continue;
			const auto &gen = D3DState.TextureState.TexGen[j][c];
			if (!D3DVA_FastTexGenMode( gen.mode ))
				return false;
			st.mode[c] = gen.mode;
			memcpy( st.plane[c], (gen.mode == GL_OBJECT_LINEAR) ? gen.objectPlane : gen.eyePlane, sizeof(float) * 4 );
			anyGen = true;
			if (gen.mode == GL_EYE_LINEAR || gen.mode == GL_SPHERE_MAP || gen.mode == GL_REFLECTION_MAP_ARB)
				needEye = true;
			if (gen.mode == GL_SPHERE_MAP || gen.mode == GL_REFLECTION_MAP_ARB)
				needDir = needEyeNormal = true;
			if (gen.mode == GL_NORMAL_MAP_ARB)
				needEyeNormal = true;
		}
	}
	if (!anyGen)
		return false;

	const D3DXMATRIX *pmv = D3DGlobal.modelviewMatrixStack->top();
	const D3DXMATRIX &mv = *pmv;
	const D3DXMATRIX &it = *D3DGlobal.modelviewMatrixStack->top().invtrans();

	const D3DVAInfo &viPos = va.vertexInfo;
	const GLsizei vStride = viPos.stride ? viPos.stride : sizeof(GLfloat) * viPos.elementCount;
	const int posCount = (viPos.elementCount < 4) ? viPos.elementCount : 4;
	const GLsizei nStride = va.normalInfo.stride ? va.normalInfo.stride : sizeof(GLfloat) * 3;
	const int cCount = va.colorInfo.elementCount;
	const GLsizei cStride = va.colorInfo.stride ? va.colorInfo.stride : cCount;
	const DWORD constColor = D3DState.EnableState.vertexProgramEnabled ? 0xFFFFFFFF : D3DState.CurrentState.currentColor;
	const bool tcFix = D3DState.TransformState.texcoordFixEnabled != 0;
	const float tcFixS = D3DState.TransformState.texcoordFix[0];
	const float tcFixT = D3DState.TransformState.texcoordFix[1];
	const int numVertexCoords = fmt.numVertexCoords;
	// affine modelview: TransformCoord's divide by w is a divide by 1
	const bool affine = mv._14 == 0.0f && mv._24 == 0.0f && mv._34 == 0.0f && mv._44 == 1.0f;
	bool needSphere = false;
	for (int t = 0; t < numStages; ++t)
		for (int c = 0; c < 2; ++c)
			if ((stages[t].genMask & (1 << c)) && stages[t].mode[c] == GL_SPHERE_MAP)
				needSphere = true;

	for (GLsizei i = 0; i < count; ++i) {
		const int idx = first + i;

		// explicit component copies: short variable-length loops compile to rep movs,
		// whose startup cost dominated this loop
		const float *pv = (const float*)(viPos.data + idx * vStride);
		const float pos[4] = { pv[0], (posCount > 1) ? pv[1] : 0.0f, (posCount > 2) ? pv[2] : 0.0f, (posCount > 3) ? pv[3] : 1.0f };
		pLockedVertices[0] = pos[0];
		pLockedVertices[1] = pos[1];
		pLockedVertices[2] = pos[2];
		if (numVertexCoords == 4)
			pLockedVertices[3] = pos[3];
		pLockedVertices += numVertexCoords;

		float nrm[3] = { 0, 0, 1 };
		if (hasNormal) {
			const float *pn = (const float*)(va.normalInfo.data + idx * nStride);
			nrm[0] = pn[0]; nrm[1] = pn[1]; nrm[2] = pn[2];
			pLockedVertices[0] = nrm[0];
			pLockedVertices[1] = nrm[1];
			pLockedVertices[2] = nrm[2];
			pLockedVertices += 3;
		}

		if (hasColor) {
			const GLubyte *c = va.colorInfo.data + idx * cStride;
			*(DWORD*)pLockedVertices = D3DCOLOR_ARGB( (cCount == 4) ? c[3] : 255, c[0], c[1], c[2] );
		} else {
			*(DWORD*)pLockedVertices = constColor;
		}
		++pLockedVertices;

		// eye-space position (D3DXVec3TransformCoord), its direction, eye-space normal
		float eye[4] = { 0, 0, 0, 1 }, dir[3] = { 0, 0, 0 }, en[3] = { 0, 0, 0 };
		if (needEye) {
			const float x = pos[0], y = pos[1], z = pos[2];
			eye[0] = x * mv._11 + y * mv._21 + z * mv._31 + mv._41;
			eye[1] = x * mv._12 + y * mv._22 + z * mv._32 + mv._42;
			eye[2] = x * mv._13 + y * mv._23 + z * mv._33 + mv._43;
			if (!affine) {
				const float rw = 1.0f / (x * mv._14 + y * mv._24 + z * mv._34 + mv._44);
				eye[0] *= rw; eye[1] *= rw; eye[2] *= rw;
			}
			if (needDir) {
				const float len2 = eye[0] * eye[0] + eye[1] * eye[1] + eye[2] * eye[2];
				if (len2 > 0.0f) {
					const float rl = 1.0f / sqrtf( len2 );
					dir[0] = eye[0] * rl; dir[1] = eye[1] * rl; dir[2] = eye[2] * rl;
				}
			}
		}
		if (needEyeNormal) {
			en[0] = nrm[0] * it._11 + nrm[1] * it._21 + nrm[2] * it._31;
			en[1] = nrm[0] * it._12 + nrm[1] * it._22 + nrm[2] * it._32;
			en[2] = nrm[0] * it._13 + nrm[1] * it._23 + nrm[2] * it._33;
		}
		// reflection of the eye direction about the normal (sphere and reflection maps)
		float refl[3] = { 0, 0, 0 };
		if (needDir) {
			const float d = 2.0f * (en[0] * dir[0] + en[1] * dir[1] + en[2] * dir[2]);
			refl[0] = dir[0] - en[0] * d;
			refl[1] = dir[1] - en[1] * d;
			refl[2] = dir[2] - en[2] * d;
		}
		float sphere[2] = { 0, 0 };
		if (needSphere) {
			const float rz = refl[2] + 1.0f;
			const float rm = 0.5f / sqrtf( refl[0] * refl[0] + refl[1] * refl[1] + rz * rz );
			sphere[0] = refl[0] * rm + 0.5f;
			sphere[1] = refl[1] * rm + 0.5f;
		}

		for (int t = 0; t < numStages; ++t) {
			const Stage &st = stages[t];
			float tc[4] = { 0, 0, 0, 1 };
			if (st.base) {
				const float *src = (const float*)(st.base + idx * st.stride);
				if (st.inFloats > 0) tc[0] = src[0];
				if (st.inFloats > 1) tc[1] = src[1];
				if (st.inFloats > 2) tc[2] = src[2];
				if (st.inFloats > 3) tc[3] = src[3];
			}
			if (tcFix && (st.base || st.genMask)) {
				tc[0] += tcFixS;
				tc[1] += tcFixT;
			}
			for (int c = 0; c < 4; ++c) {
				if (!(st.genMask & (1 << c)))
					continue;
				switch (st.mode[c]) {
				case GL_OBJECT_LINEAR:
					tc[c] = pos[0] * st.plane[c][0] + pos[1] * st.plane[c][1] + pos[2] * st.plane[c][2] + pos[3] * st.plane[c][3];
					break;
				case GL_EYE_LINEAR:
					tc[c] = eye[0] * st.plane[c][0] + eye[1] * st.plane[c][1] + eye[2] * st.plane[c][2] + eye[3] * st.plane[c][3];
					break;
				case GL_SPHERE_MAP:
					tc[c] = (c < 2) ? sphere[c] : (c == 3) ? 1.0f : 0.0f;
					break;
				case GL_REFLECTION_MAP_ARB:
					tc[c] = (c == 3) ? 1.0f : refl[c];
					break;
				case GL_NORMAL_MAP_ARB:
					tc[c] = (c == 3) ? 1.0f : en[c];
					break;
				}
			}
			pLockedVertices[0] = tc[0];
			if (st.outFloats > 1) pLockedVertices[1] = tc[1];
			if (st.outFloats > 2) pLockedVertices[2] = tc[2];
			if (st.outFloats > 3) pLockedVertices[3] = tc[3];
			pLockedVertices += st.outFloats;
		}
	}
	return true;
}

void D3DVABuffer :: FillVertices( GLfloat *pLockedVertices, GLint first, GLsizei count, const D3DVAFormat &fmt )
{
	if (fmt.gpuSkin) {
		FillSkinnedVertices( pLockedVertices, first, count, fmt );
		return;
	}

	float defaultNormal[3] = { 0, 0, 1 };
	float vertexData[4];
	float normalData[3];
	const DWORD fvf = fmt.fvf;
	const int numVertexCoords = fmt.numVertexCoords;
	const int *texCoordSizes = fmt.texCoordSizes;
	const bool isSkinningDraw = fmt.skinning;

	// =========================================================================
	// SKINNING PATH: VP active with bone weights — do CPU-side bone blending.
	// KOTOR2 skinning VPs: bone indices in v[COL1] (attrib 4 / color2),
	// bone weights in v[WGHT] (attrib 1), bone matrices in c[18+] (3 rows each),
	// c[16].z = bone index scale (3.0).
	// =========================================================================
	if (isSkinningDraw) {
		struct SkinTimer {
			LARGE_INTEGER t0;
			SkinTimer() { QueryPerformanceCounter(&t0); }
			~SkinTimer() { extern long long g_qglSkinTicks; LARGE_INTEGER t1; QueryPerformanceCounter(&t1); g_qglSkinTicks += t1.QuadPart - t0.QuadPart; }
		} skinTimer;
		const D3DVAInfo &viPos = D3DState.ClientVertexArrayState.vertexInfo;
		GLsizei vStride = viPos.stride ? viPos.stride : sizeof(GLfloat) * viPos.elementCount;
		const GLubyte *vBase = viPos.data;

		bool hasNormalSkin = (fvf & D3DFVF_NORMAL) != 0;
		GLsizei nStride = 0;
		const GLubyte *nBase = nullptr;
		if (hasNormalSkin) {
			const D3DVAInfo &viNorm = D3DState.ClientVertexArrayState.normalInfo;
			nStride = viNorm.stride ? viNorm.stride : sizeof(GLfloat) * 3;
			nBase = viNorm.data;
		}

		// Weight array (attrib 1)
		const D3DVAInfo &viWeight = D3DState.ClientVertexArrayState.weightInfo;
		GLsizei wStride = viWeight.stride ? viWeight.stride : sizeof(GLfloat) * viWeight.elementCount;
		const GLubyte *wBase = viWeight.data;

		// Bone index array (attrib 4 / secondary color)
		const D3DVAInfo &viBoneIdx = D3DState.ClientVertexArrayState.color2Info;
		GLsizei biStride = viBoneIdx.stride ? viBoneIdx.stride : (viBoneIdx.elementType == GL_FLOAT ? sizeof(GLfloat) * viBoneIdx.elementCount : viBoneIdx.elementCount);
		const GLubyte *biBase = viBoneIdx.data;

		// VP env params: bone matrices at c[18+], scale at c[16].z
		float (*vpEnv)[4] = GetVPEnvParams();
		float boneScale = vpEnv[16][2]; // c[16].z = 3.0 typically
		if (boneScale < 1.0f) boneScale = 3.0f; // safety fallback

		// Texcoord setup (same as fast path)
		struct { GLsizei stride; const GLubyte *base; int floats; } skinTC[MAX_D3D_TMU];
		int numSkinTC = 0;
		for (int j = 0; j < D3DGlobal.maxActiveTMU; ++j) {
			if (D3DState.EnableState.textureEnabled[j]) {
				DWORD vaTextureBit = 1 << (VA_TEXTURE_BIT_SHIFT + j);
				if (D3DState.ClientVertexArrayState.vertexArrayEnable & vaTextureBit) {
					const D3DVAInfo &ti = D3DState.ClientVertexArrayState.texCoordInfo[j];
					skinTC[numSkinTC].stride = ti.stride ? ti.stride : sizeof(GLfloat) * ti.elementCount;
					skinTC[numSkinTC].base = ti.data;
					skinTC[numSkinTC].floats = texCoordSizes[j];
				} else {
					skinTC[numSkinTC].stride = 0;
					skinTC[numSkinTC].base = nullptr;
					skinTC[numSkinTC].floats = texCoordSizes[j];
				}
				++numSkinTC;
			}
		}

		for (int i = 0; i < count; ++i) {
			const int idx = first + i;

			// Read bind-pose position
			const float *pos = (const float*)(vBase + idx * vStride);

			// Read bone weights (float4)
			const float *weights = (const float*)(wBase + idx * wStride);

			// Read bone indices from secondary color — may be float or ubyte
			float boneIdx[4] = {0, 0, 0, 0};
			const GLubyte *biPtr = biBase + idx * biStride;
			if (viBoneIdx.elementType == GL_FLOAT) {
				const float *fbi = (const float*)biPtr;
				for (int b = 0; b < 4 && b < viBoneIdx.elementCount; ++b)
					boneIdx[b] = fbi[b];
			} else if (viBoneIdx.elementType == GL_UNSIGNED_BYTE) {
				for (int b = 0; b < 4 && b < viBoneIdx.elementCount; ++b)
					boneIdx[b] = (float)biPtr[b];
			} else if (viBoneIdx.elementType == GL_SHORT) {
				const short *sbi = (const short*)biPtr;
				for (int b = 0; b < 4 && b < viBoneIdx.elementCount; ++b)
					boneIdx[b] = (float)sbi[b];
			}

			// CPU bone blending. sum_b w_b * (M_b * p) == (sum_b w_b * M_b) * p, so blend
			// the bone rows first (SSE, 4 floats per row) and transform once.
			__m128 r0 = _mm_setzero_ps(), r1 = _mm_setzero_ps(), r2 = _mm_setzero_ps();
			for (int b = 0; b < 4; ++b) {
				const float w = weights[b];
				if (w == 0.0f) continue;

				int offset = (int)(boneIdx[b] * boneScale);
				if (offset < 0 || offset + 20 >= MAX_VP_ENV_PARAMS) continue;

				const __m128 wv = _mm_set1_ps( w );
				r0 = _mm_add_ps( r0, _mm_mul_ps( wv, _mm_loadu_ps( vpEnv[offset + 18] ) ) );	// row 0
				r1 = _mm_add_ps( r1, _mm_mul_ps( wv, _mm_loadu_ps( vpEnv[offset + 19] ) ) );	// row 1
				r2 = _mm_add_ps( r2, _mm_mul_ps( wv, _mm_loadu_ps( vpEnv[offset + 20] ) ) );	// row 2
			}
			// rows -> columns: c0..c2 = rotation/scale columns, c3 = translation
			__m128 c0 = r0, c1 = r1, c2 = r2, c3 = _mm_setzero_ps();
			_MM_TRANSPOSE4_PS( c0, c1, c2, c3 );

			// DP4 with the blended rows: position (includes translation)
			__m128 vp = _mm_add_ps( _mm_add_ps( _mm_mul_ps( c0, _mm_set1_ps( pos[0] ) ), _mm_mul_ps( c1, _mm_set1_ps( pos[1] ) ) ),
									_mm_add_ps( _mm_mul_ps( c2, _mm_set1_ps( pos[2] ) ), c3 ) );
			float skinnedPos[4];
			_mm_storeu_ps( skinnedPos, vp );

			// Write skinned position
			memcpy(pLockedVertices, skinnedPos, sizeof(float) * 3);
			pLockedVertices += numVertexCoords;

			// Write skinned normal: DP3 with the blended rows (no translation), normalized
			if (hasNormalSkin) {
				float skinnedNrm[4] = { 0, 0, 0, 0 };
				if (nBase) {
					const float *nrm = (const float*)(nBase + idx * nStride);
					__m128 vn = _mm_add_ps( _mm_add_ps( _mm_mul_ps( c0, _mm_set1_ps( nrm[0] ) ), _mm_mul_ps( c1, _mm_set1_ps( nrm[1] ) ) ),
											_mm_mul_ps( c2, _mm_set1_ps( nrm[2] ) ) );
					_mm_storeu_ps( skinnedNrm, vn );
				}
				float len = skinnedNrm[0]*skinnedNrm[0] + skinnedNrm[1]*skinnedNrm[1] + skinnedNrm[2]*skinnedNrm[2];
				if (len > 1e-12f) {
					float invLen = 1.0f / sqrtf(len);
					skinnedNrm[0] *= invLen; skinnedNrm[1] *= invLen; skinnedNrm[2] *= invLen;
				}
				memcpy(pLockedVertices, skinnedNrm, sizeof(float) * 3);
				pLockedVertices += 3;
			}

			// Diffuse color: white (VP active)
			*(DWORD*)pLockedVertices = 0xFFFFFFFF;
			++pLockedVertices;

			// Texcoords (pass through)
			for (int t = 0; t < numSkinTC; ++t) {
				if (skinTC[t].base) {
					memcpy(pLockedVertices, skinTC[t].base + idx * skinTC[t].stride, sizeof(float) * skinTC[t].floats);
				} else {
					memset(pLockedVertices, 0, sizeof(float) * skinTC[t].floats);
				}
				pLockedVertices += skinTC[t].floats;
			}
		}

		return;
	}
	
	// =========================================================================
	// Fast path: when all arrays are GL_FLOAT, no texgen, no specular/fog,
	// no per-vertex color, skip the per-vertex type-switch overhead.
	// This is the common case for KOTOR2 VBO data.
	// =========================================================================
	bool canFastPath = true;
	bool hasNormal = (fvf & D3DFVF_NORMAL) != 0;
	bool hasSpecular = (fvf & D3DFVF_SPECULAR) != 0;
	bool hasVertexColor = (D3DState.ClientVertexArrayState.vertexArrayEnable & VA_ENABLE_COLOR_BIT) != 0;

	if (D3DState.ClientVertexArrayState.vertexInfo.elementType != GL_FLOAT) canFastPath = false;
	if (hasNormal && D3DState.ClientVertexArrayState.normalInfo.elementType != GL_FLOAT) canFastPath = false;
	if (hasSpecular) canFastPath = false;
	if (hasVertexColor) {
		const D3DVAInfo &ci = D3DState.ClientVertexArrayState.colorInfo;
		if (ci.elementType != GL_UNSIGNED_BYTE || (ci.elementCount != 3 && ci.elementCount != 4)) canFastPath = false;
		if (ci._internal.compiledLast >= 0) canFastPath = false;
	}

	if (!isSkinningDraw && FillVerticesTexGen( pLockedVertices, first, count, fmt ))
		return;

	// Build fast texcoord info
	struct { GLsizei stride; const GLubyte *base; int floats; int tmu; } fastTC[MAX_D3D_TMU];
	int numFastTC = 0;
	for (int j = 0; j < D3DGlobal.maxActiveTMU && canFastPath; ++j) {
		if (D3DState.EnableState.textureEnabled[j]) {
			if (D3DState.EnableState.texGenEnabled[j]) { canFastPath = false; break; }
			DWORD vaTextureBit = 1 << (VA_TEXTURE_BIT_SHIFT + j);
			if (!(D3DState.ClientVertexArrayState.vertexArrayEnable & vaTextureBit)) { canFastPath = false; break; }
			if (D3DState.ClientVertexArrayState.texCoordInfo[j].elementType != GL_FLOAT) { canFastPath = false; break; }
			const D3DVAInfo &ti = D3DState.ClientVertexArrayState.texCoordInfo[j];
			fastTC[numFastTC].stride = ti.stride ? ti.stride : sizeof(GLfloat) * ti.elementCount;
			fastTC[numFastTC].base = ti.data;
			fastTC[numFastTC].floats = texCoordSizes[j];
			fastTC[numFastTC].tmu = j;
			++numFastTC;
		}
	}

	if (canFastPath) {
		const D3DVAInfo &viPos = D3DState.ClientVertexArrayState.vertexInfo;
		GLsizei vStride = viPos.stride ? viPos.stride : sizeof(GLfloat) * viPos.elementCount;
		const GLubyte *vBase = viPos.data;

		GLsizei nStride = 0;
		const GLubyte *nBase = nullptr;
		if (hasNormal) {
			const D3DVAInfo &viNorm = D3DState.ClientVertexArrayState.normalInfo;
			nStride = viNorm.stride ? viNorm.stride : sizeof(GLfloat) * 3;
			nBase = viNorm.data;
		}

		GLsizei cStride = 0;
		GLint cCount = 4;
		const GLubyte *cBase = nullptr;
		if (hasVertexColor) {
			const D3DVAInfo &viCol = D3DState.ClientVertexArrayState.colorInfo;
			cCount = viCol.elementCount;
			cStride = viCol.stride ? viCol.stride : cCount;
			cBase = viCol.data;
		}

		DWORD constColor = D3DState.EnableState.vertexProgramEnabled ? 0xFFFFFFFF : D3DState.CurrentState.currentColor;
		bool tcFix = D3DState.TransformState.texcoordFixEnabled;
		float tcFixS = D3DState.TransformState.texcoordFix[0];
		float tcFixT = D3DState.TransformState.texcoordFix[1];

		for (int i = 0; i < count; ++i) {
			const int idx = first + i;

			// Position (explicit copies: variable-size memcpy compiles to a call or rep movs)
			const float *pv = (const float*)(vBase + idx * vStride);
			pLockedVertices[0] = pv[0];
			pLockedVertices[1] = pv[1];
			pLockedVertices[2] = pv[2];
			if (numVertexCoords == 4)
				pLockedVertices[3] = pv[3];
			pLockedVertices += numVertexCoords;

			// Normal
			if (hasNormal) {
				const float *pn = (const float*)(nBase + idx * nStride);
				pLockedVertices[0] = pn[0];
				pLockedVertices[1] = pn[1];
				pLockedVertices[2] = pn[2];
				pLockedVertices += 3;
			}

			// Diffuse color: per-vertex RGBA bytes, else the constant color
			if (cBase) {
				const GLubyte *c = cBase + idx * cStride;
				*(DWORD*)pLockedVertices = D3DCOLOR_ARGB( (cCount == 4) ? c[3] : 255, c[0], c[1], c[2] );
			} else {
				*(DWORD*)pLockedVertices = constColor;
			}
			++pLockedVertices;

			// Texcoords
			for (int t = 0; t < numFastTC; ++t) {
				const float *src = (const float*)(fastTC[t].base + idx * fastTC[t].stride);
				const int floats = fastTC[t].floats;
				float s0 = src[0];
				float s1 = (floats > 1) ? src[1] : 0.0f;
				if (tcFix && floats >= 2) {
					s0 += tcFixS;
					s1 += tcFixT;
				}
				pLockedVertices[0] = s0;
				if (floats > 1) pLockedVertices[1] = s1;
				if (floats > 2) pLockedVertices[2] = src[2];
				if (floats > 3) pLockedVertices[3] = src[3];
				pLockedVertices += floats;
			}
		}
	} else {

	// =========================================================================
	// Slow path: original per-vertex extraction with type dispatch
	// =========================================================================
	//Fill vertex buffer with data
	for (int i = 0; i < count; ++i) {
		const int elemIndex = first + i;
		vertexData[2] = 0.0f;
		vertexData[3] = 1.0f;
		
		if (elemIndex >= D3DState.ClientVertexArrayState.vertexInfo._internal.compiledFirst &&
			elemIndex <= D3DState.ClientVertexArrayState.vertexInfo._internal.compiledLast) {
			memcpy( vertexData, D3DGlobal.compiledVertexArray.compiledVertexData + elemIndex*numVertexCoords, sizeof(GLfloat)*numVertexCoords );
		} else {
			D3DVA_CopyArrayToFloats( &D3DState.ClientVertexArrayState.vertexInfo, elemIndex, vertexData ); 
		}
		memcpy(pLockedVertices, vertexData, sizeof(GLfloat)*numVertexCoords);
		pLockedVertices += numVertexCoords;
	
		if (fvf & D3DFVF_NORMAL) {
			if (elemIndex >= D3DState.ClientVertexArrayState.normalInfo._internal.compiledFirst &&
				elemIndex <= D3DState.ClientVertexArrayState.normalInfo._internal.compiledLast) {
				memcpy( normalData, D3DGlobal.compiledVertexArray.compiledNormalData + elemIndex*3, sizeof(GLfloat)*3 );
			} else {
				D3DVA_CopyArrayToFloats( &D3DState.ClientVertexArrayState.normalInfo, elemIndex, normalData );
			}
			memcpy(pLockedVertices, normalData, sizeof(normalData));
			pLockedVertices += 3;
		} else {
			memcpy(normalData, defaultNormal, sizeof(defaultNormal));
		}

		if (D3DState.ClientVertexArrayState.vertexArrayEnable & VA_ENABLE_COLOR_BIT) {
			if (elemIndex >= D3DState.ClientVertexArrayState.colorInfo._internal.compiledFirst &&
				elemIndex <= D3DState.ClientVertexArrayState.colorInfo._internal.compiledLast) {
				*(DWORD*)pLockedVertices = D3DGlobal.compiledVertexArray.compiledColorData[elemIndex];
			} else {
				GLubyte color[4] = { 255, 255, 255, 255 };
				D3DVA_CopyArrayToUBytes( &D3DState.ClientVertexArrayState.colorInfo, elemIndex, color );
				*(DWORD*)pLockedVertices = D3DCOLOR_ARGB( color[3], color[0], color[1], color[2] );
			}
		} else if (D3DState.EnableState.vertexProgramEnabled) {
			// VP active: use opaque white so textures pass through unmodified.
			// Remix will handle all relighting via path tracing.
			*(DWORD*)pLockedVertices = 0xFFFFFFFF;
		} else {
			*(DWORD*)pLockedVertices = D3DState.CurrentState.currentColor;
		}
		++pLockedVertices;
		
		if (fvf & D3DFVF_SPECULAR) {
			GLubyte color[4] = { 0, 0, 0, 0 };
			if (D3DState.ClientVertexArrayState.vertexArrayEnable & VA_ENABLE_COLOR2_BIT) {
				D3DVA_CopyArrayToUBytes( &D3DState.ClientVertexArrayState.color2Info, elemIndex, color );
			}
			if (D3DState.ClientVertexArrayState.vertexArrayEnable & VA_ENABLE_FOG_BIT) {
				D3DVA_CopyArrayToUBytes( &D3DState.ClientVertexArrayState.fogInfo, elemIndex, color + 3 );
			}
			*(DWORD*)pLockedVertices = D3DCOLOR_ARGB( color[3], color[0], color[1], color[2] );
			++pLockedVertices;
		}

		for ( int j = 0; j < D3DGlobal.maxActiveTMU; ++j ) {
			if (D3DState.EnableState.textureEnabled[j]) {
				int tcFloats = texCoordSizes[j];
				DWORD vaTextureBit = 1 << (VA_TEXTURE_BIT_SHIFT + j);
				float tcTemp[4] = { 0, 0, 0, 1 };
				float *tcDst = ( tcFloats < 4 ) ? tcTemp : pLockedVertices;
				if (D3DState.ClientVertexArrayState.vertexArrayEnable & vaTextureBit) {
					if (elemIndex >= D3DState.ClientVertexArrayState.texCoordInfo[j]._internal.compiledFirst &&
						elemIndex <= D3DState.ClientVertexArrayState.texCoordInfo[j]._internal.compiledLast) {
						SetupTexCoords( D3DGlobal.compiledVertexArray.compiledTexCoordData[j] + elemIndex*4, vertexData, normalData, j, tcDst );
					} else {
						GLfloat texcoord[4] = { 0, 0, 0, 1 };
						D3DVA_CopyArrayToFloats( &D3DState.ClientVertexArrayState.texCoordInfo[j], elemIndex, texcoord );
						if (D3DState.TransformState.texcoordFixEnabled) {
							texcoord[0] += D3DState.TransformState.texcoordFix[0];
							texcoord[1] += D3DState.TransformState.texcoordFix[1];
						}
						SetupTexCoords( texcoord, vertexData, normalData, j, tcDst );
					}
				} else if (D3DState.EnableState.texGenEnabled[j]) {
					GLfloat texcoord[4] = { 0, 0, 0, 1 };
					if (D3DState.TransformState.texcoordFixEnabled) {
						texcoord[0] += D3DState.TransformState.texcoordFix[0];
						texcoord[1] += D3DState.TransformState.texcoordFix[1];
					}
					SetupTexCoords( texcoord, vertexData, normalData, j, tcDst );
				}
				if ( tcFloats < 4 )
					memcpy( pLockedVertices, tcTemp, sizeof(float) * tcFloats );
				pLockedVertices += tcFloats;
			}
		}
	}
	} // end slow path else
}

void D3DVABuffer :: Lock( GLint first, GLint last )
{
	++s_lockCalls;

	if (first < 0 || last < first) {
		++s_lockFails;
		D3DGlobal.lastError = E_INVALIDARG;
		return;
	}
	if (m_lockCount > 0) {
		++s_lockFails;
		D3DGlobal.lastError = E_FAIL;
		return;
	}

	GLsizei count = last - first + 1;
	m_vertexSize = m_format.vertexSize;

	tracePrintf("  VA Lock: count=%d verts=%d fvf=0x%x vaEnable=0x%x\n", count, m_format.numVertexCoords, m_format.fvf, D3DState.ClientVertexArrayState.vertexArrayEnable);

	UINT bytes = count * m_vertexSize * sizeof(GLfloat);
	UINT offset = 0;
	LARGE_INTEGER f0, f1;
	QueryPerformanceCounter(&f0);
	GLfloat *pLockedVertices = LockStreamVertices( bytes, &offset );
	if (!pLockedVertices)
		return;

	FillVertices( pLockedVertices, first, count, m_format );

	m_streamVB.Unlock();
	QueryPerformanceCounter(&f1);
	{
		extern long long g_qglStreamTicks, g_qglStreamTicksBy[VAREJ_MAX];
		extern int g_qglStreamDrawsBy[VAREJ_MAX], g_qglStreamVertsBy[VAREJ_MAX];
		g_qglStreamTicks += f1.QuadPart - f0.QuadPart;
		g_qglStreamTicksBy[m_streamReason] += f1.QuadPart - f0.QuadPart;
		++g_qglStreamDrawsBy[m_streamReason];
		g_qglStreamVertsBy[m_streamReason] += count;
	}

	//Set stream source
	HRESULT hr = D3DCache_SetStreamSource0( m_streamVB.vb, offset, m_vertexSize * sizeof(GLfloat) );
	if (FAILED(hr)) {
		D3DGlobal.lastError = hr;
		return;
	}

	//Set current FVF
	hr = D3DCache_SetFVF( m_format.fvf );
	if (FAILED(hr)) {
		D3DGlobal.lastError = hr;
		return;
	}

	//And we are done
	m_lockFirst = first;
	m_lockCount = count;
}

void D3DVABuffer :: Unlock()
{
	if (m_lockCount <= 0) {
		D3DGlobal.lastError = E_FAIL;
		return;
	}

	m_lockFirst = 0;
	m_lockCount = 0;
}

// Content hash for client-memory and rewritten-VBO sources: four independent
// 32-bit xor-multiply lanes over DWORDs. Every step is a bijection of the lane
// state, so any single changed word always changes the result.
static unsigned long long D3DVA_HashBytes( const void *data, size_t bytes )
{
	const DWORD *p = (const DWORD*)data;
	const size_t n = bytes / 4;
	DWORD h0 = 0x811C9DC5u, h1 = 0x9E3779B9u, h2 = 0x85EBCA6Bu, h3 = 0xC2B2AE35u;
	size_t i = 0;
	for (; i + 4 <= n; i += 4) {
		h0 = (h0 ^ p[i])     * 0x01000193u;
		h1 = (h1 ^ p[i + 1]) * 0x01000193u;
		h2 = (h2 ^ p[i + 2]) * 0x01000193u;
		h3 = (h3 ^ p[i + 3]) * 0x01000193u;
	}
	for (; i < n; ++i)
		h0 = (h0 ^ p[i]) * 0x01000193u;
	const BYTE *tail = (const BYTE*)(p + n);
	for (size_t k = 0; k < (bytes & 3); ++k)
		h1 = (h1 ^ tail[k]) * 0x01000193u;
	const unsigned long long lo = (DWORD)(h0 ^ (h2 * 0x9E3779B1u) ^ (DWORD)bytes);
	const unsigned long long hi = (DWORD)(h1 ^ (h3 * 0x85EBCA77u));
	return (hi << 32) | lo;
}

static GLsizei D3DVA_TypeSize( GLenum type )
{
	switch (type) {
	case GL_BYTE: case GL_UNSIGNED_BYTE: return 1;
	case GL_SHORT: case GL_UNSIGNED_SHORT: return 2;
	case GL_DOUBLE: return 8;
	default: return 4;
	}
}

// largest source range hashed per component and frame; bigger sources just stream
static const size_t c_MaxHashBytes = 4u << 20;

int D3DVABuffer :: BuildDrawKey( D3DDrawKey &key, GLenum mode, GLuint start, GLuint end, GLsizei count, GLuint indexType, const void *indices, GLuint ibo, const D3DVAFormat &fmt, bool rangeKnown )
{
	// CPU skinning bakes the bones in, which change every frame; GPU skinning keeps
	// the bind pose and caches like any static draw. Secondary color/fog are rare,
	// keep them streamed
	if (fmt.skinning && !fmt.gpuSkin)
		return VAREJ_SKIN;
	if (fmt.fvf & D3DFVF_SPECULAR)
		return VAREJ_SPECULAR;

	const DWORD vaEnable = D3DState.ClientVertexArrayState.vertexArrayEnable;
	if (!(vaEnable & VA_ENABLE_VERTEX_BIT))
		return VAREJ_CLIENT;

	memset( &key, 0, sizeof(key) );
	key.mode = mode;
	key.count = count;
	key.start = start;
	key.end = end;
	key.indexType = indexType;
	key.indexData = indices;
	key.fvf = fmt.fvf;
	key.vaEnable = vaEnable;

	// a buffer written this frame or the last one is treated as dynamic
	const int staleFrame = g_qglFrameCount - 1;
	const bool contentCache = D3DGlobal.settings.contentCache != 0;
	unsigned version;
	int lastWrite;

	// vertex range of the draw, needed to hash vertex data; resolved on first use
	GLint rangeFirst = (GLint)start, rangeLast = (GLint)end;
	bool rangeResolved = rangeKnown;
	auto resolveRange = [&]() -> bool {
		if (!rangeResolved) {
			rangeResolved = true;
			if (!indices || count <= 0)
				return false;
			GLuint mn = UINT_MAX, mx = 0;
			for (GLsizei i = 0; i < count; ++i) {
				GLuint v = (indexType == 1) ? ((const GLubyte*)indices)[i] :
						   (indexType == 2) ? ((const GLushort*)indices)[i] : ((const GLuint*)indices)[i];
				if (v < mn) mn = v;
				if (v > mx) mx = v;
			}
			rangeFirst = (GLint)mn;
			rangeLast = (GLint)mx;
		}
		return rangeFirst >= 0 && rangeLast >= rangeFirst;
	};

	if (indexType) {
		const bool haveVbo = ibo && VBO_GetVersion( ibo, &version, &lastWrite );
		if (haveVbo && lastWrite < staleFrame) {
			key.ibo = ibo;
			key.iboVersion = version;
		} else {
			if (!contentCache || !indices)
				return haveVbo ? VAREJ_DYNAMIC : VAREJ_CLIENT;
			const size_t bytes = (size_t)count * indexType;
			if (bytes > c_MaxHashBytes)
				return haveVbo ? VAREJ_DYNAMIC : VAREJ_CLIENT;
			const unsigned long long h = D3DVA_HashBytes( indices, bytes );
			m_stats.hashedBytes += (unsigned)bytes;
			key.ibo = ibo;
			key.iboVersion = (unsigned)h;
			key.indexHashHi = (unsigned)(h >> 32);
		}
	}

	struct HashRange {
		const GLubyte		*lo;
		const GLubyte		*hi;
		D3DVAKeyComp		*comp;
		int					group;
	};
	HashRange hashRanges[VAKEY_MAX];
	int numHashRanges = 0;

	auto addComp = [&]( D3DVAKeyComp &c, const D3DVAInfo &vi ) -> int {
		if (vi._internal.compiledLast >= 0 || !vi.data)
			return VAREJ_CLIENT;
		unsigned ver;
		int lw;
		const bool haveVbo = vi.vbo && VBO_GetVersion( vi.vbo, &ver, &lw );
		c.data = vi.data;
		c.vbo = vi.vbo;
		c.stride = vi.stride;
		c.type = vi.elementType;
		c.count = vi.elementCount;
		if (haveVbo && lw < staleFrame) {
			c.version = ver;
			return VAREJ_NONE;
		}
		// client memory or a VBO rewritten lately: key on the bytes the draw reads
		const int reason = haveVbo ? VAREJ_DYNAMIC : VAREJ_CLIENT;
		if (!contentCache || !resolveRange())
			return reason;
		const GLsizei elemBytes = vi.elementCount * D3DVA_TypeSize( vi.elementType );
		const GLsizei stride = vi.stride ? vi.stride : elemBytes;
		const size_t bytes = (size_t)(rangeLast - rangeFirst) * stride + elemBytes;
		if (bytes > c_MaxHashBytes || numHashRanges >= VAKEY_MAX)
			return reason;
		// hashed after all components are known, so interleaved arrays are read once
		HashRange &hr = hashRanges[numHashRanges++];
		hr.lo = vi.data + (size_t)rangeFirst * stride;
		hr.hi = hr.lo + bytes;
		hr.comp = &c;
		return VAREJ_NONE;
	};

	int reason = addComp( key.comp[VAKEY_VERTEX], D3DState.ClientVertexArrayState.vertexInfo );
	if (reason)
		return reason;
	if (fmt.fvf & D3DFVF_NORMAL) {
		const D3DVAInfo *normalSrc = &D3DState.ClientVertexArrayState.normalInfo;
		if (fmt.gpuSkin)
			normalSrc = (fmt.skinNormalSource == 1) ? &D3DState.ClientVertexArrayState.normalInfo :
						(fmt.skinNormalSource == 2) ? &D3DState.ClientVertexArrayState.texCoordInfo[6] : nullptr;
		if (normalSrc) {
			reason = addComp( key.comp[VAKEY_NORMAL], *normalSrc );
			if (reason)
				return reason;
		}
	}
	if (fmt.gpuSkin) {
		reason = addComp( key.comp[VAKEY_WEIGHT], D3DState.ClientVertexArrayState.weightInfo );
		if (reason)
			return reason;
		reason = addComp( key.comp[VAKEY_BONEIDX], D3DState.ClientVertexArrayState.color2Info );
		if (reason)
			return reason;
		key.boneScale = D3DVA_BoneScale();
	}
	if (vaEnable & VA_ENABLE_COLOR_BIT) {
		reason = addComp( key.comp[VAKEY_COLOR], D3DState.ClientVertexArrayState.colorInfo );
		if (reason)
			return reason;
	} else {
		// the constant color is baked into every vertex
		key.constColor = D3DState.EnableState.vertexProgramEnabled ? 0xFFFFFFFF : D3DState.CurrentState.currentColor;
	}

	for (int j = 0; j < D3DGlobal.maxActiveTMU; ++j) {
		if (!D3DState.EnableState.textureEnabled[j])
			continue;
		// texgen depends on the matrices, never cache it. Skinned draws run under a
		// vertex program, where GL ignores texgen and the skinned fill never applies it
		if (D3DState.EnableState.texGenEnabled[j] && !fmt.gpuSkin)
			return VAREJ_TEXGEN;
		key.texEnabledMask |= (1 << j);
		if (vaEnable & (1 << (VA_TEXTURE_BIT_SHIFT + j))) {
			reason = addComp( key.comp[VAKEY_TEX0 + j], D3DState.ClientVertexArrayState.texCoordInfo[j] );
			if (reason)
				return reason;
		}
	}

	if (D3DState.TransformState.texcoordFixEnabled) {
		key.tcFixEnabled = 1;
		key.tcFix[0] = D3DState.TransformState.texcoordFix[0];
		key.tcFix[1] = D3DState.TransformState.texcoordFix[1];
	}

	// Content-hashed components: merge overlapping byte ranges (interleaved arrays
	// share one block) and hash every merged block once. Each component keys on
	// the hash of the block it lies in.
	if (numHashRanges) {
		for (int a = 0; a < numHashRanges; ++a)
			hashRanges[a].group = a;
		bool merged = true;
		while (merged) {
			merged = false;
			for (int a = 0; a < numHashRanges; ++a) {
				for (int b = a + 1; b < numHashRanges; ++b) {
					if (hashRanges[a].group == hashRanges[b].group)
						continue;
					// ranges of the two groups overlap: fold group b into group a
					const int ga = hashRanges[a].group, gb = hashRanges[b].group;
					const GLubyte *alo = hashRanges[ga].lo, *ahi = hashRanges[ga].hi;
					const GLubyte *blo = hashRanges[gb].lo, *bhi = hashRanges[gb].hi;
					if (alo < bhi && blo < ahi) {
						hashRanges[ga].lo = (alo < blo) ? alo : blo;
						hashRanges[ga].hi = (ahi > bhi) ? ahi : bhi;
						for (int c = 0; c < numHashRanges; ++c)
							if (hashRanges[c].group == gb) hashRanges[c].group = ga;
						merged = true;
					}
				}
			}
		}
		for (int a = 0; a < numHashRanges; ++a) {
			if (hashRanges[a].group != a)
				continue;
			const size_t bytes = (size_t)(hashRanges[a].hi - hashRanges[a].lo);
			if (bytes > c_MaxHashBytes)
				return VAREJ_CLIENT;
			const unsigned long long h = D3DVA_HashBytes( hashRanges[a].lo, bytes );
			m_stats.hashedBytes += (unsigned)bytes;
			for (int c = 0; c < numHashRanges; ++c) {
				if (hashRanges[c].group != a)
					continue;
				hashRanges[c].comp->version = (unsigned)h;
				hashRanges[c].comp->hashHi = (unsigned)(h >> 32);
			}
		}
	}

	return VAREJ_NONE;
}

static inline unsigned long long D3DVA_HashKey( const D3DDrawKey &key )
{
	// FNV-1a over 32-bit words; the key is memset so padding is stable
	unsigned long long h = 14695981039346656037ull;
	const DWORD *p = reinterpret_cast<const DWORD*>( &key );
	for (size_t i = 0; i < sizeof(key) / sizeof(DWORD); ++i) {
		h ^= p[i];
		h *= 1099511628211ull;
	}
	return h;
}

template<typename T>
void D3DVABuffer :: WriteIndices( void *pLockedIndices, GLenum mode, GLsizei count, const T *indices, bool trackRange, GLuint *pMin, GLuint *pMax ) const
{
	if (!indices) {
		//Generate indices by ourselves
		//Fill index buffer with data
		GLuint dstIndex = 0;
		for (GLsizei i = 0; i < count; ++i) {
			if ((mode == GL_QUADS) && ((i % 4) == 3)) {
				SetIndex(pLockedIndices, dstIndex, i-3);
				SetIndex(pLockedIndices, dstIndex+1, i-1);
				dstIndex+=2;
			}
			//add index i
			SetIndex(pLockedIndices, dstIndex, i);
			++dstIndex;
		}

		if ( mode == GL_LINE_LOOP ) {
			SetIndex(pLockedIndices, dstIndex, 0);
		}
		*pMin = 0;
		*pMax = count-1;
		return;
	}

	//Use provided index data
	GLuint minVertexIndex = UINT_MAX;
	GLuint maxVertexIndex = 0;

	if (mode != GL_QUADS && mode != GL_LINE_LOOP) {
		// plain copy, the common case
		if (m_indexSize == 4) {
			GLuint *pDst = (GLuint*)pLockedIndices;
			for (GLsizei i = 0; i < count; ++i) {
				const GLuint v = (GLuint)indices[i];
				pDst[i] = v;
				if (v < minVertexIndex) minVertexIndex = v;
				if (v > maxVertexIndex) maxVertexIndex = v;
			}
		} else {
			GLushort *pDst = (GLushort*)pLockedIndices;
			for (GLsizei i = 0; i < count; ++i) {
				const GLuint v = (GLuint)indices[i];
				pDst[i] = (GLushort)v;
				if (v < minVertexIndex) minVertexIndex = v;
				if (v > maxVertexIndex) maxVertexIndex = v;
			}
		}
	} else {
		GLuint dstIndex = 0;
		for (GLsizei i = 0; i < count; ++i) {
			if ((mode == GL_QUADS) && ((i % 4) == 3)) {
				SetIndex<T>(pLockedIndices, dstIndex, indices[i-3]);
				SetIndex<T>(pLockedIndices, dstIndex+1, indices[i-1]);
				dstIndex+=2;
			}
			//add index i
			SetIndex<T>(pLockedIndices, dstIndex, indices[i]);
			++dstIndex;

			if (trackRange) {
				if (indices[i] < minVertexIndex)
					minVertexIndex = indices[i];
				if (indices[i] > maxVertexIndex)
					maxVertexIndex = indices[i];
			}
		}

		if ( mode == GL_LINE_LOOP ) {
			SetIndex<T>(pLockedIndices, dstIndex, indices[0]);
		}
	}

	*pMin = minVertexIndex;
	*pMax = maxVertexIndex;
}

template<typename T>
void D3DVABuffer :: SetIndices( GLenum mode, GLuint start, GLuint end, GLsizei count, const T *indices, GLuint ibo )
{
	if ( mode == GL_POINTS ) {
		//We don't support point lists in VA mode!
		return;
	}

	m_primitiveType = mode;
	m_primitiveIndexCount = 0;
	m_startIndex = 0;
	if (count <= 0)
		return;

	const bool bValidRange = (end >= start) && (start != ~0u);

	//For GL_QUADS, we add 2 additional indices per quad
	//For GL_LINE_LOOP, we add 1 additional index
	GLsizei primitiveIndexCount = count;
	if ( mode == GL_QUADS )
		primitiveIndexCount += (count >> 1);
	else if ( mode == GL_LINE_LOOP )
		++primitiveIndexCount;

	//select either 16-bit or 32-bit index buffer
	const int ibType = (primitiveIndexCount > USHRT_MAX) ? 1 : 0;
	m_indexSize = ibType ? 4 : 2;

	ComputeFormat( m_format );
	++m_stats.draws;

	//Replay a cached draw
	D3DDrawKey key;
	unsigned long long hash = 0;
	bool cacheable = false;
	m_streamReason = VAREJ_NONE;
	if (D3DGlobal.settings.drawCache && !m_lockCount) {
		LARGE_INTEGER k0, k1;
		QueryPerformanceCounter(&k0);
		const int reason = BuildDrawKey( key, mode, start, end, count, indices ? (GLuint)sizeof(T) : 0, indices, ibo, m_format, bValidRange );
		QueryPerformanceCounter(&k1);
		extern long long g_qglKeyTicks;
		g_qglKeyTicks += k1.QuadPart - k0.QuadPart;
		cacheable = (reason == VAREJ_NONE);
		m_streamReason = reason;
		++m_stats.rejects[reason];
	}
	if (cacheable) {
		hash = D3DVA_HashKey( key );
		auto it = m_cache.find( hash );
		if (it != m_cache.end() && !memcmp( &it->second.key, &key, sizeof(key) )) {
			const D3DDrawCacheEntry &e = it->second;
			HRESULT hr = D3DCache_SetStreamSource0( m_poolVB.vb, e.vbOffset, e.stride );
			if (SUCCEEDED(hr)) hr = D3DCache_SetFVF( m_format.fvf );
			if (SUCCEEDED(hr)) hr = D3DCache_SetIndices( m_poolIB[e.ibType].ib );
			if (FAILED(hr)) {
				D3DGlobal.lastError = hr;
				return;
			}
			m_vertexSize = m_format.vertexSize;
			m_lockFirst = e.lockFirst;
			m_lockCount = e.lockCount;
			m_startIndex = e.startIndex;
			m_primitiveIndexCount = e.primitiveIndexCount;
			m_skinMaxIndex = e.skinMaxIndex;
			s_drawFirstVertex = bValidRange ? (GLint)start : e.lockFirst;
			++m_stats.cacheHits;
			return;
		}

		// Admit a draw into the pool only when the same key comes back on a
		// later frame; keys that change every frame (fading colors etc.) keep
		// streaming instead of churning the pool.
		auto seen = m_seen.find( hash );
		if (seen == m_seen.end()) {
			if (m_seen.size() > 65536)
				m_seen.clear();
			m_seen.emplace( hash, g_qglFrameCount );
			cacheable = false;
			++m_stats.rejects[VAREJ_NEW];
			m_streamReason = VAREJ_NEW;
		} else if (seen->second == g_qglFrameCount) {
			cacheable = false;
			++m_stats.rejects[VAREJ_NEW];
			m_streamReason = VAREJ_NEW;
		} else {
			m_seen.erase( seen );
		}
	}

	//Lock index buffer
	D3DDynBuffer &indexBuffer = cacheable ? m_poolIB[ibType] : m_streamIB[ibType];
	const UINT indexBytes = primitiveIndexCount * m_indexSize;
	UINT indexOffset = 0;
	bool wrapped = false;
	void *pLockedIndices = indexBuffer.Lock( indexBytes, 16, &indexOffset, &wrapped );
	if (!pLockedIndices)
		return;
	if (cacheable && wrapped)
		OnPoolWrapped();

	GLuint minVertexIndex = 0;
	GLuint maxVertexIndex = 0;
	WriteIndices<T>( pLockedIndices, mode, count, indices, !m_lockCount && !bValidRange, &minVertexIndex, &maxVertexIndex );

	//Unlock index buffer
	indexBuffer.Unlock();

	m_primitiveIndexCount = primitiveIndexCount;
	m_startIndex = indexOffset / m_indexSize;

	UINT vertexOffset = 0;
	if (!m_lockCount) {
		const GLint first = bValidRange ? (GLint)start : (GLint)minVertexIndex;
		const GLint last = bValidRange ? (GLint)end : (GLint)maxVertexIndex;
		s_drawFirstVertex = first;

		if (cacheable) {
			// convert once into the pool; later frames replay it
			if (first < 0 || last < first)
				return;
			const GLsizei vcount = last - first + 1;
			m_vertexSize = m_format.vertexSize;
			const UINT vertexBytes = vcount * m_vertexSize * sizeof(GLfloat);
			GLfloat *pLockedVertices = (GLfloat*)m_poolVB.Lock( vertexBytes, 16, &vertexOffset, &wrapped );
			if (!pLockedVertices)
				return;
			if (wrapped)
				OnPoolWrapped();
			FillVertices( pLockedVertices, first, vcount, m_format );
			m_poolVB.Unlock();

			HRESULT hr = D3DCache_SetStreamSource0( m_poolVB.vb, vertexOffset, m_vertexSize * sizeof(GLfloat) );
			if (SUCCEEDED(hr)) hr = D3DCache_SetFVF( m_format.fvf );
			if (FAILED(hr)) {
				D3DGlobal.lastError = hr;
				return;
			}
			m_lockFirst = first;
			m_lockCount = vcount;
			m_stats.cachedBytes += vertexBytes + indexBytes;
		} else {
			Lock( first, last );
			m_stats.streamedBytes += indexBytes;
		}
	}

	if (!indices)
		m_lockFirst = 0;	//our own indices are already offset

	//Set indices
	HRESULT hr = D3DCache_SetIndices( indexBuffer.ib );
	if (FAILED(hr))
		D3DGlobal.lastError = hr;

	if (cacheable && m_lockCount) {
		D3DDrawCacheEntry &e = m_cache[hash];
		e.key = key;
		e.vbOffset = vertexOffset;
		e.stride = m_vertexSize * sizeof(GLfloat);
		e.startIndex = m_startIndex;
		e.ibType = ibType;
		e.lockFirst = m_lockFirst;
		e.lockCount = m_lockCount;
		e.primitiveIndexCount = m_primitiveIndexCount;
		e.skinMaxIndex = m_skinMaxIndex;
		++m_stats.cacheBuilds;
	}
}

void D3DVABuffer :: DrawPrimitive()
{
	if (!m_primitiveIndexCount || !m_lockCount) {
		++s_dipSkips;
		return;
	}
	++s_dipCalls;

	// One-shot per-draw diagnostic dump — press F9 to arm
	{
		extern int g_qglFrameCount;
		extern int g_qglDumpFrame; // set to current frame by F9 poll in SwapBuffers

		if (g_qglFrameCount == g_qglDumpFrame && g_qglDumpFrame >= 0) {
			static int s_dipSeq = 0;
			DWORD alphaTest = 0, alphaFunc = 0, alphaRef = 0;
			DWORD depthTest = 0, depthFunc = 0, depthWrite = 0;
			DWORD lighting = 0, cullMode = 0;
			DWORD curFvf = 0;
			D3DGlobal.pDevice->GetRenderState(D3DRS_ALPHATESTENABLE, &alphaTest);
			D3DGlobal.pDevice->GetRenderState(D3DRS_ALPHAFUNC, &alphaFunc);
			D3DGlobal.pDevice->GetRenderState(D3DRS_ALPHAREF, &alphaRef);
			D3DGlobal.pDevice->GetRenderState(D3DRS_ZENABLE, &depthTest);
			D3DGlobal.pDevice->GetRenderState(D3DRS_ZFUNC, &depthFunc);
			D3DGlobal.pDevice->GetRenderState(D3DRS_ZWRITEENABLE, &depthWrite);
			D3DGlobal.pDevice->GetRenderState(D3DRS_LIGHTING, &lighting);
			D3DGlobal.pDevice->GetRenderState(D3DRS_CULLMODE, &cullMode);
			D3DGlobal.pDevice->GetFVF(&curFvf);
			IDirect3DBaseTexture9 *tex0 = nullptr;
			D3DGlobal.pDevice->GetTexture(0, &tex0);
			DWORD colorOp = 0;
			D3DGlobal.pDevice->GetTextureStageState(0, D3DTSS_COLOROP, &colorOp);
			logPrintf("DIPDUMP[%d]: vp=%d verts=%d idxs=%d mode=0x%x fvf=0x%x tex0=%p colOp=%u "
					  "aTest=%u aFunc=%u aRef=%u zTest=%u zFunc=%u zW=%u lit=%u cull=%u\n",
				s_dipSeq, D3DState.EnableState.vertexProgramEnabled,
				m_lockCount, m_primitiveIndexCount, m_primitiveType, curFvf,
				tex0, colorOp,
				alphaTest, alphaFunc, alphaRef,
				depthTest, depthFunc, depthWrite, lighting, cullMode);
			{
				DWORD addrU = 0, addrV = 0, magF = 0, minF = 0;
				D3DGlobal.pDevice->GetSamplerState(0, D3DSAMP_ADDRESSU, &addrU);
				D3DGlobal.pDevice->GetSamplerState(0, D3DSAMP_ADDRESSV, &addrV);
				D3DGlobal.pDevice->GetSamplerState(0, D3DSAMP_MAGFILTER, &magF);
				D3DGlobal.pDevice->GetSamplerState(0, D3DSAMP_MINFILTER, &minF);
				UINT tw = 0, th = 0;
				if (tex0 && tex0->GetType() == D3DRTYPE_TEXTURE) {
					D3DSURFACE_DESC desc;
					if (SUCCEEDED(((IDirect3DTexture9*)tex0)->GetLevelDesc(0, &desc))) { tw = desc.Width; th = desc.Height; }
				}
				logPrintf("    tex0 %ux%u addrU=%u addrV=%u mag=%u min=%u firstVertex=%d\n", tw, th, addrU, addrV, magF, minF, s_drawFirstVertex);
				D3DState_DumpStages();
				// first few source vertices (small draws only, float arrays)
				const D3DVAInfo &vi = D3DState.ClientVertexArrayState.vertexInfo;
				const D3DVAInfo &ti = D3DState.ClientVertexArrayState.texCoordInfo[0];
				if (m_lockCount <= 16 && vi.elementType == GL_FLOAT && vi.data) {
					GLsizei vs = vi.stride ? vi.stride : vi.elementCount * sizeof(GLfloat);
					GLsizei ts = ti.stride ? ti.stride : ti.elementCount * sizeof(GLfloat);
					bool hasTC = (D3DState.ClientVertexArrayState.vertexArrayEnable & VA_ENABLE_TEXTURE0_BIT) && ti.elementType == GL_FLOAT && ti.data;
					for (int v = 0; v < m_lockCount && v < 8; ++v) {
						const float *pv = (const float*)(vi.data + (s_drawFirstVertex + v) * vs);
						const float *pt = hasTC ? (const float*)(ti.data + (s_drawFirstVertex + v) * ts) : nullptr;
						logPrintf("    v[%d] pos=(%.3f,%.3f) tc0=(%.5f,%.5f)\n", v, pv[0], pv[1], pt ? pt[0] : -1.0f, pt ? pt[1] : -1.0f);
					}
				}
			}
			if (tex0) tex0->Release();
			++s_dipSeq;
		}
	}

	if (g_bTraceLog) {
		IDirect3DBaseTexture9 *curTex = nullptr;
		D3DGlobal.pDevice->GetTexture(0, &curTex);
		DWORD colorOp = 0;
		D3DGlobal.pDevice->GetTextureStageState(0, D3DTSS_COLOROP, &colorOp);
		DWORD lighting = 0;
		D3DGlobal.pDevice->GetRenderState(D3DRS_LIGHTING, &lighting);
		tracePrintf("  DIP: d3dTex0=%p colorOp=%u lighting=%u\n", curTex, colorOp, lighting);
		if (curTex) curTex->Release();
	}

	HRESULT hr;

	// Force-visible mode: override cull/alpha/stencil for one frame (F10)
	DWORD savedCull = 0, savedAlphaTest = 0, savedStencil = 0;
	bool forceVisible = false;
	{
		extern int g_qglFrameCount;
		extern int g_qglForceVisible;
		if (g_qglForceVisible >= 0 && g_qglFrameCount == g_qglForceVisible) {
			forceVisible = true;
			D3DGlobal.pDevice->GetRenderState(D3DRS_CULLMODE, &savedCull);
			D3DGlobal.pDevice->GetRenderState(D3DRS_ALPHATESTENABLE, &savedAlphaTest);
			D3DGlobal.pDevice->GetRenderState(D3DRS_STENCILENABLE, &savedStencil);
			D3DCache_SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
			D3DCache_SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
			D3DCache_SetRenderState(D3DRS_STENCILENABLE, FALSE);
		}
	}

	// 2D draws with texcoords inside [0,1]: clamp addressing for this draw
	D3DGuiClamp guiClamp;
	{
		bool inRange = false;
		const int tmu = D3DState_GuiClampTMU();
		const D3DVAInfo &ti = D3DState.ClientVertexArrayState.texCoordInfo[tmu < 0 ? 0 : tmu];
		if (tmu >= 0 && m_lockCount <= 4096 && ti.elementType == GL_FLOAT && ti.data && ti.elementCount >= 2 &&
			(D3DState.ClientVertexArrayState.vertexArrayEnable & (1 << (VA_TEXTURE_BIT_SHIFT + tmu)))) {
			const GLsizei ts = ti.stride ? ti.stride : ti.elementCount * sizeof(GLfloat);
			const float eps = 1e-4f;
			inRange = true;
			for (int v = 0; v < m_lockCount && inRange; ++v) {
				const float *tc = (const float*)(ti.data + (s_drawFirstVertex + v) * ts);
				if (tc[0] < -eps || tc[0] > 1.0f + eps || tc[1] < -eps || tc[1] > 1.0f + eps)
					inRange = false;
			}
		}
		D3DState_BeginGuiClamp( guiClamp, inRange );
	}

	const bool gpuSkin = m_format.gpuSkin;
	if (gpuSkin)
		D3DVA_BeginGpuSkin( m_skinMaxIndex );

	// vertices sit at the start of the locked range (stream offset), indices
	// at m_startIndex; BaseVertexIndex/MinVertexIndex/NumVertices are as before
	switch (m_primitiveType)
	{
	case GL_LINES:
		hr = D3DGlobal.pDevice->DrawIndexedPrimitive(D3DPT_LINELIST, -m_lockFirst, 0, m_lockCount, m_startIndex, m_primitiveIndexCount / 2);
		break;

	case GL_LINE_STRIP:
	case GL_LINE_LOOP:
		hr = D3DGlobal.pDevice->DrawIndexedPrimitive(D3DPT_LINESTRIP, -m_lockFirst, 0, m_lockCount, m_startIndex, m_primitiveIndexCount - 1);
		break;

	case GL_QUADS:
		// quads are converted to triangles upon lock
	case GL_TRIANGLES:
		// D3DPT_TRIANGLELIST models GL_TRIANGLES when used for either a single triangle or multiple triangles
		hr = D3DGlobal.pDevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, -m_lockFirst, 0, m_lockCount, m_startIndex, m_primitiveIndexCount / 3);
		break;

	case GL_QUAD_STRIP:
		// quadstrip is EXACT the same as tristrip
	case GL_TRIANGLE_STRIP:
		// regular tristrip
		hr = D3DGlobal.pDevice->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, -m_lockFirst, 0, m_lockCount, m_startIndex, m_primitiveIndexCount - 2);
		break;

	case GL_POLYGON:
		// a GL_POLYGON has the same vertex layout and order as a trifan, and can be used interchangably in OpenGL
	case GL_TRIANGLE_FAN:
		// regular trifan
		hr = D3DGlobal.pDevice->DrawIndexedPrimitive(D3DPT_TRIANGLEFAN, -m_lockFirst, 0, m_lockCount, m_startIndex, m_primitiveIndexCount - 2);
		break;

	default:
		// unsupported mode
		hr = S_OK;
		logPrintf("WARNING: DrawPrimitive - unsupported mode 0x%x\n", m_primitiveType);
		break;
	}

	++g_d3dCalls[D3DCALL_DRAW];
	D3DState_EndGuiClamp( guiClamp );
	if (gpuSkin)
		D3DVA_EndGpuSkin();

	// Restore force-visible overrides
	if (forceVisible) {
		D3DCache_SetRenderState(D3DRS_CULLMODE, savedCull);
		D3DCache_SetRenderState(D3DRS_ALPHATESTENABLE, savedAlphaTest);
		D3DCache_SetRenderState(D3DRS_STENCILENABLE, savedStencil);
	}

	if (FAILED(hr))
		D3DGlobal.lastError = hr;
}

//------------------------------------------------------------------------------------------------------

OPENGL_API void WINAPI glColorPointer( GLint size, GLenum type, GLsizei stride, const GLvoid *pointer )
{
	D3DState.ClientVertexArrayState.colorInfo.elementCount = size;
	D3DState.ClientVertexArrayState.colorInfo.elementType = type;
	D3DState.ClientVertexArrayState.colorInfo.stride = stride;
	D3DState.ClientVertexArrayState.colorInfo.data = VBO_ResolveArrayPointer(pointer, &D3DState.ClientVertexArrayState.colorInfo.vbo);
	D3DState.ClientVertexArrayState.colorInfo._internal.compiledFirst = 0;
	D3DState.ClientVertexArrayState.colorInfo._internal.compiledLast = -1;
}
OPENGL_API void WINAPI glSecondaryColorPointer( GLint size, GLenum type, GLsizei stride, const GLvoid *pointer )
{
	D3DState.ClientVertexArrayState.color2Info.elementCount = size;
	D3DState.ClientVertexArrayState.color2Info.elementType = type;
	D3DState.ClientVertexArrayState.color2Info.stride = stride;
	D3DState.ClientVertexArrayState.color2Info.data = VBO_ResolveArrayPointer(pointer, &D3DState.ClientVertexArrayState.color2Info.vbo);
}
OPENGL_API void WINAPI glFogCoordPointer( GLenum type, GLsizei stride, const GLvoid *pointer )
{
	D3DState.ClientVertexArrayState.fogInfo.elementCount = 1;
	D3DState.ClientVertexArrayState.fogInfo.elementType = type;
	D3DState.ClientVertexArrayState.fogInfo.stride = stride;
	D3DState.ClientVertexArrayState.fogInfo.data = VBO_ResolveArrayPointer(pointer, &D3DState.ClientVertexArrayState.fogInfo.vbo);
}
OPENGL_API void WINAPI glNormalPointer( GLenum type, GLsizei stride, const GLvoid *pointer )
{
	D3DState.ClientVertexArrayState.normalInfo.elementCount = 3;
	D3DState.ClientVertexArrayState.normalInfo.elementType = type;
	D3DState.ClientVertexArrayState.normalInfo.stride = stride;
	D3DState.ClientVertexArrayState.normalInfo.data = VBO_ResolveArrayPointer(pointer, &D3DState.ClientVertexArrayState.normalInfo.vbo);
	D3DState.ClientVertexArrayState.normalInfo._internal.compiledFirst = 0;
	D3DState.ClientVertexArrayState.normalInfo._internal.compiledLast = -1;
}
OPENGL_API void WINAPI glTexCoordPointer( GLint size, GLenum type, GLsizei stride, const GLvoid *pointer )
{
	D3DState.ClientVertexArrayState.texCoordInfo[D3DState.ClientTextureState.currentClientTMU].elementCount = size;
	D3DState.ClientVertexArrayState.texCoordInfo[D3DState.ClientTextureState.currentClientTMU].elementType = type;
	D3DState.ClientVertexArrayState.texCoordInfo[D3DState.ClientTextureState.currentClientTMU].stride = stride;
	D3DState.ClientVertexArrayState.texCoordInfo[D3DState.ClientTextureState.currentClientTMU].data = VBO_ResolveArrayPointer(pointer, &D3DState.ClientVertexArrayState.texCoordInfo[D3DState.ClientTextureState.currentClientTMU].vbo);
	D3DState.ClientVertexArrayState.texCoordInfo[D3DState.ClientTextureState.currentClientTMU]._internal.compiledFirst = 0;
	D3DState.ClientVertexArrayState.texCoordInfo[D3DState.ClientTextureState.currentClientTMU]._internal.compiledLast = -1;
}
OPENGL_API void WINAPI glVertexPointer( GLint size, GLenum type, GLsizei stride, const GLvoid *pointer )
{
	D3DState.ClientVertexArrayState.vertexInfo.elementCount = size;
	D3DState.ClientVertexArrayState.vertexInfo.elementType = type;
	D3DState.ClientVertexArrayState.vertexInfo.stride = stride;
	D3DState.ClientVertexArrayState.vertexInfo.data = VBO_ResolveArrayPointer(pointer, &D3DState.ClientVertexArrayState.vertexInfo.vbo);
	D3DState.ClientVertexArrayState.vertexInfo._internal.compiledFirst = 0;
	D3DState.ClientVertexArrayState.vertexInfo._internal.compiledLast = -1;
}
OPENGL_API void WINAPI glEdgeFlagPointer( GLsizei, const GLvoid* )
{
	logPrintf("WARNING: glEdgeFlagPointer is not supported\n");
}
OPENGL_API void WINAPI glIndexPointer( GLenum, GLsizei, const GLvoid* )
{
	logPrintf("WARNING: glIndexPointer is not supported\n");
}

OPENGL_API void WINAPI glInterleavedArrays( GLenum format, GLsizei stride, const GLvoid *pointer )
{
	D3DState.ClientVertexArrayState.vertexArrayEnable = VA_ENABLE_VERTEX_BIT;
	// interleaved arrays are always client memory here
	D3DState.ClientVertexArrayState.vertexInfo.vbo = 0;
	D3DState.ClientVertexArrayState.normalInfo.vbo = 0;
	D3DState.ClientVertexArrayState.colorInfo.vbo = 0;
	D3DState.ClientVertexArrayState.texCoordInfo[0].vbo = 0;
	D3DState.ClientVertexArrayState.vertexInfo._internal.compiledFirst = 0;
	D3DState.ClientVertexArrayState.vertexInfo._internal.compiledLast = -1;

	switch (format) {
	case GL_V2F:
		{
			int realStride = stride;
			if (!realStride) realStride = sizeof(GLfloat) * 2;
			D3DState.ClientVertexArrayState.vertexInfo.elementCount = 2;
			D3DState.ClientVertexArrayState.vertexInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.vertexInfo.stride = realStride;
			D3DState.ClientVertexArrayState.vertexInfo.data = reinterpret_cast<const GLubyte*>(pointer);
		}
		break;
	case GL_V3F:
		{
			int realStride = stride;
			if (!realStride) realStride = sizeof(GLfloat) * 3;
			D3DState.ClientVertexArrayState.vertexInfo.elementCount = 3;
			D3DState.ClientVertexArrayState.vertexInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.vertexInfo.stride = realStride;
			D3DState.ClientVertexArrayState.vertexInfo.data = reinterpret_cast<const GLubyte*>(pointer);
		}
		break;
	case GL_C4UB_V2F:
		{
			int realStride = stride;
			if (!realStride) realStride = 4 + sizeof(GLfloat) * 2;
			D3DState.ClientVertexArrayState.vertexArrayEnable |= VA_ENABLE_COLOR_BIT;
			D3DState.ClientVertexArrayState.colorInfo.elementCount = 4;
			D3DState.ClientVertexArrayState.colorInfo.elementType = GL_UNSIGNED_BYTE;
			D3DState.ClientVertexArrayState.colorInfo.stride = realStride;
			D3DState.ClientVertexArrayState.colorInfo.data = reinterpret_cast<const GLubyte*>(pointer);
			D3DState.ClientVertexArrayState.colorInfo._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.colorInfo._internal.compiledLast = -1;
			D3DState.ClientVertexArrayState.vertexInfo.elementCount = 2;
			D3DState.ClientVertexArrayState.vertexInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.vertexInfo.stride = realStride;
			D3DState.ClientVertexArrayState.vertexInfo.data = reinterpret_cast<const GLubyte*>(pointer) + 4;
		}
		break;
	case GL_C4UB_V3F:
		{
			int realStride = stride;
			if (!realStride) realStride = 4 + sizeof(GLfloat) * 3;
			D3DState.ClientVertexArrayState.vertexArrayEnable |= VA_ENABLE_COLOR_BIT;
			D3DState.ClientVertexArrayState.colorInfo.elementCount = 4;
			D3DState.ClientVertexArrayState.colorInfo.elementType = GL_UNSIGNED_BYTE;
			D3DState.ClientVertexArrayState.colorInfo.stride = realStride;
			D3DState.ClientVertexArrayState.colorInfo.data = reinterpret_cast<const GLubyte*>(pointer);
			D3DState.ClientVertexArrayState.colorInfo._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.colorInfo._internal.compiledLast = -1;
			D3DState.ClientVertexArrayState.vertexInfo.elementCount = 3;
			D3DState.ClientVertexArrayState.vertexInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.vertexInfo.stride = realStride;
			D3DState.ClientVertexArrayState.vertexInfo.data = reinterpret_cast<const GLubyte*>(pointer) + 4;
		}
		break;
	case GL_C3F_V3F:
		{
			int realStride = stride;
			if (!realStride) realStride = sizeof(GLfloat) * 6;
			D3DState.ClientVertexArrayState.vertexArrayEnable |= VA_ENABLE_COLOR_BIT;
			D3DState.ClientVertexArrayState.colorInfo.elementCount = 3;
			D3DState.ClientVertexArrayState.colorInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.colorInfo.stride = realStride;
			D3DState.ClientVertexArrayState.colorInfo.data = reinterpret_cast<const GLubyte*>(pointer);
			D3DState.ClientVertexArrayState.colorInfo._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.colorInfo._internal.compiledLast = -1;
			D3DState.ClientVertexArrayState.vertexInfo.elementCount = 3;
			D3DState.ClientVertexArrayState.vertexInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.vertexInfo.stride = realStride;
			D3DState.ClientVertexArrayState.vertexInfo.data = reinterpret_cast<const GLubyte*>(pointer) + 3*sizeof(GLfloat);
		}
		break;
	case GL_N3F_V3F:
		{
			int realStride = stride;
			if (!realStride) realStride = sizeof(GLfloat) * 6;
			D3DState.ClientVertexArrayState.vertexArrayEnable |= VA_ENABLE_NORMAL_BIT;
			D3DState.ClientVertexArrayState.normalInfo.elementCount = 3;
			D3DState.ClientVertexArrayState.normalInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.normalInfo.stride = realStride;
			D3DState.ClientVertexArrayState.normalInfo.data = reinterpret_cast<const GLubyte*>(pointer);
			D3DState.ClientVertexArrayState.normalInfo._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.normalInfo._internal.compiledLast = -1;
			D3DState.ClientVertexArrayState.vertexInfo.elementCount = 3;
			D3DState.ClientVertexArrayState.vertexInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.vertexInfo.stride = realStride;
			D3DState.ClientVertexArrayState.vertexInfo.data = reinterpret_cast<const GLubyte*>(pointer) + 3*sizeof(GLfloat);
		}
		break;
	case GL_C4F_N3F_V3F:
		{
			int realStride = stride;
			if (!realStride) realStride = sizeof(GLfloat) * 10;
			D3DState.ClientVertexArrayState.vertexArrayEnable |= (VA_ENABLE_COLOR_BIT | VA_ENABLE_NORMAL_BIT);
			D3DState.ClientVertexArrayState.colorInfo.elementCount = 4;
			D3DState.ClientVertexArrayState.colorInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.colorInfo.stride = realStride;
			D3DState.ClientVertexArrayState.colorInfo.data = reinterpret_cast<const GLubyte*>(pointer);
			D3DState.ClientVertexArrayState.colorInfo._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.colorInfo._internal.compiledLast = -1;
			D3DState.ClientVertexArrayState.normalInfo.elementCount = 3;
			D3DState.ClientVertexArrayState.normalInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.normalInfo.stride = realStride;
			D3DState.ClientVertexArrayState.normalInfo.data = reinterpret_cast<const GLubyte*>(pointer) + 4*sizeof(GLfloat);
			D3DState.ClientVertexArrayState.normalInfo._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.normalInfo._internal.compiledLast = -1;
			D3DState.ClientVertexArrayState.vertexInfo.elementCount = 3;
			D3DState.ClientVertexArrayState.vertexInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.vertexInfo.stride = realStride;
			D3DState.ClientVertexArrayState.vertexInfo.data = reinterpret_cast<const GLubyte*>(pointer) + 7*sizeof(GLfloat);
		}
		break;
	case GL_T2F_V3F:
		{
			int realStride = stride;
			if (!realStride) realStride = sizeof(GLfloat) * 5;
			D3DState.ClientVertexArrayState.vertexArrayEnable |= VA_ENABLE_TEXTURE0_BIT;
			D3DState.ClientVertexArrayState.texCoordInfo[0].elementCount = 2;
			D3DState.ClientVertexArrayState.texCoordInfo[0].elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.texCoordInfo[0].stride = realStride;
			D3DState.ClientVertexArrayState.texCoordInfo[0].data = reinterpret_cast<const GLubyte*>(pointer);
			D3DState.ClientVertexArrayState.texCoordInfo[0]._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.texCoordInfo[0]._internal.compiledLast = -1;
			D3DState.ClientVertexArrayState.vertexInfo.elementCount = 3;
			D3DState.ClientVertexArrayState.vertexInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.vertexInfo.stride = realStride;
			D3DState.ClientVertexArrayState.vertexInfo.data = reinterpret_cast<const GLubyte*>(pointer) + 2*sizeof(GLfloat);
		}
		break;
	case GL_T4F_V4F:
		{
			int realStride = stride;
			if (!realStride) realStride = sizeof(GLfloat) * 8;
			D3DState.ClientVertexArrayState.vertexArrayEnable |= VA_ENABLE_TEXTURE0_BIT;
			D3DState.ClientVertexArrayState.texCoordInfo[0].elementCount = 4;
			D3DState.ClientVertexArrayState.texCoordInfo[0].elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.texCoordInfo[0].stride = realStride;
			D3DState.ClientVertexArrayState.texCoordInfo[0].data = reinterpret_cast<const GLubyte*>(pointer);
			D3DState.ClientVertexArrayState.texCoordInfo[0]._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.texCoordInfo[0]._internal.compiledLast = -1;
			D3DState.ClientVertexArrayState.vertexInfo.elementCount = 4;
			D3DState.ClientVertexArrayState.vertexInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.vertexInfo.stride = realStride;
			D3DState.ClientVertexArrayState.vertexInfo.data = reinterpret_cast<const GLubyte*>(pointer) + 4*sizeof(GLfloat);
		}
		break;
	case GL_T2F_C4UB_V3F:
		{
			int realStride = stride;
			if (!realStride) realStride = 4 + sizeof(GLfloat) * 5;
			D3DState.ClientVertexArrayState.vertexArrayEnable |= (VA_ENABLE_TEXTURE0_BIT | VA_ENABLE_COLOR_BIT);
			D3DState.ClientVertexArrayState.texCoordInfo[0].elementCount = 2;
			D3DState.ClientVertexArrayState.texCoordInfo[0].elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.texCoordInfo[0].stride = realStride;
			D3DState.ClientVertexArrayState.texCoordInfo[0].data = reinterpret_cast<const GLubyte*>(pointer);
			D3DState.ClientVertexArrayState.texCoordInfo[0]._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.texCoordInfo[0]._internal.compiledLast = -1;
			D3DState.ClientVertexArrayState.colorInfo.elementCount = 4;
			D3DState.ClientVertexArrayState.colorInfo.elementType = GL_UNSIGNED_BYTE;
			D3DState.ClientVertexArrayState.colorInfo.stride = realStride;
			D3DState.ClientVertexArrayState.colorInfo.data = reinterpret_cast<const GLubyte*>(pointer) + 2*sizeof(GLfloat);
			D3DState.ClientVertexArrayState.colorInfo._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.colorInfo._internal.compiledLast = -1;
			D3DState.ClientVertexArrayState.vertexInfo.elementCount = 3;
			D3DState.ClientVertexArrayState.vertexInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.vertexInfo.stride = realStride;
			D3DState.ClientVertexArrayState.vertexInfo.data = reinterpret_cast<const GLubyte*>(pointer) + 2*sizeof(GLfloat) + 4;
		}
		break;
	case GL_T2F_C3F_V3F:
		{
			int realStride = stride;
			if (!realStride) realStride = sizeof(GLfloat) * 8;
			D3DState.ClientVertexArrayState.vertexArrayEnable |= (VA_ENABLE_TEXTURE0_BIT | VA_ENABLE_COLOR_BIT);
			D3DState.ClientVertexArrayState.texCoordInfo[0].elementCount = 2;
			D3DState.ClientVertexArrayState.texCoordInfo[0].elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.texCoordInfo[0].stride = realStride;
			D3DState.ClientVertexArrayState.texCoordInfo[0].data = reinterpret_cast<const GLubyte*>(pointer);
			D3DState.ClientVertexArrayState.texCoordInfo[0]._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.texCoordInfo[0]._internal.compiledLast = -1;
			D3DState.ClientVertexArrayState.colorInfo.elementCount = 3;
			D3DState.ClientVertexArrayState.colorInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.colorInfo.stride = realStride;
			D3DState.ClientVertexArrayState.colorInfo.data = reinterpret_cast<const GLubyte*>(pointer) + 2*sizeof(GLfloat);
			D3DState.ClientVertexArrayState.colorInfo._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.colorInfo._internal.compiledLast = -1;
			D3DState.ClientVertexArrayState.vertexInfo.elementCount = 3;
			D3DState.ClientVertexArrayState.vertexInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.vertexInfo.stride = realStride;
			D3DState.ClientVertexArrayState.vertexInfo.data = reinterpret_cast<const GLubyte*>(pointer) + 5*sizeof(GLfloat);
		}
		break;
	case GL_T2F_N3F_V3F:
		{
			int realStride = stride;
			if (!realStride) realStride = sizeof(GLfloat) * 8;
			D3DState.ClientVertexArrayState.vertexArrayEnable |= (VA_ENABLE_TEXTURE0_BIT | VA_ENABLE_NORMAL_BIT);
			D3DState.ClientVertexArrayState.texCoordInfo[0].elementCount = 2;
			D3DState.ClientVertexArrayState.texCoordInfo[0].elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.texCoordInfo[0].stride = realStride;
			D3DState.ClientVertexArrayState.texCoordInfo[0].data = reinterpret_cast<const GLubyte*>(pointer);
			D3DState.ClientVertexArrayState.texCoordInfo[0]._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.texCoordInfo[0]._internal.compiledLast = -1;
			D3DState.ClientVertexArrayState.normalInfo.elementCount = 3;
			D3DState.ClientVertexArrayState.normalInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.normalInfo.stride = realStride;
			D3DState.ClientVertexArrayState.normalInfo.data = reinterpret_cast<const GLubyte*>(pointer) + 2*sizeof(GLfloat);
			D3DState.ClientVertexArrayState.normalInfo._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.normalInfo._internal.compiledLast = -1;
			D3DState.ClientVertexArrayState.vertexInfo.elementCount = 3;
			D3DState.ClientVertexArrayState.vertexInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.vertexInfo.stride = realStride;
			D3DState.ClientVertexArrayState.vertexInfo.data = reinterpret_cast<const GLubyte*>(pointer) + 5*sizeof(GLfloat);
		}
		break;
	case GL_T2F_C4F_N3F_V3F:
		{
			int realStride = stride;
			if (!realStride) realStride = sizeof(GLfloat) * 12;
			D3DState.ClientVertexArrayState.vertexArrayEnable |= (VA_ENABLE_TEXTURE0_BIT | VA_ENABLE_NORMAL_BIT | VA_ENABLE_COLOR_BIT);
			D3DState.ClientVertexArrayState.texCoordInfo[0].elementCount = 2;
			D3DState.ClientVertexArrayState.texCoordInfo[0].elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.texCoordInfo[0].stride = realStride;
			D3DState.ClientVertexArrayState.texCoordInfo[0].data = reinterpret_cast<const GLubyte*>(pointer);
			D3DState.ClientVertexArrayState.texCoordInfo[0]._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.texCoordInfo[0]._internal.compiledLast = -1;
			D3DState.ClientVertexArrayState.colorInfo.elementCount = 4;
			D3DState.ClientVertexArrayState.colorInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.colorInfo.stride = realStride;
			D3DState.ClientVertexArrayState.colorInfo.data = reinterpret_cast<const GLubyte*>(pointer) + 2*sizeof(GLfloat);
			D3DState.ClientVertexArrayState.colorInfo._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.colorInfo._internal.compiledLast = -1;
			D3DState.ClientVertexArrayState.normalInfo.elementCount = 3;
			D3DState.ClientVertexArrayState.normalInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.normalInfo.stride = realStride;
			D3DState.ClientVertexArrayState.normalInfo.data = reinterpret_cast<const GLubyte*>(pointer) + 6*sizeof(GLfloat);
			D3DState.ClientVertexArrayState.normalInfo._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.normalInfo._internal.compiledLast = -1;
			D3DState.ClientVertexArrayState.vertexInfo.elementCount = 3;
			D3DState.ClientVertexArrayState.vertexInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.vertexInfo.stride = realStride;
			D3DState.ClientVertexArrayState.vertexInfo.data = reinterpret_cast<const GLubyte*>(pointer) + 9*sizeof(GLfloat);
		}
		break;
	case GL_T4F_C4F_N3F_V4F:
		{
			int realStride = stride;
			if (!realStride) realStride = sizeof(GLfloat) * 14;
			D3DState.ClientVertexArrayState.vertexArrayEnable |= (VA_ENABLE_TEXTURE0_BIT | VA_ENABLE_NORMAL_BIT | VA_ENABLE_COLOR_BIT);
			D3DState.ClientVertexArrayState.texCoordInfo[0].elementCount = 4;
			D3DState.ClientVertexArrayState.texCoordInfo[0].elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.texCoordInfo[0].stride = realStride;
			D3DState.ClientVertexArrayState.texCoordInfo[0].data = reinterpret_cast<const GLubyte*>(pointer);
			D3DState.ClientVertexArrayState.texCoordInfo[0]._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.texCoordInfo[0]._internal.compiledLast = -1;
			D3DState.ClientVertexArrayState.colorInfo.elementCount = 4;
			D3DState.ClientVertexArrayState.colorInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.colorInfo.stride = realStride;
			D3DState.ClientVertexArrayState.colorInfo.data = reinterpret_cast<const GLubyte*>(pointer) + 4*sizeof(GLfloat);
			D3DState.ClientVertexArrayState.colorInfo._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.colorInfo._internal.compiledLast = -1;
			D3DState.ClientVertexArrayState.normalInfo.elementCount = 3;
			D3DState.ClientVertexArrayState.normalInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.normalInfo.stride = realStride;
			D3DState.ClientVertexArrayState.normalInfo.data = reinterpret_cast<const GLubyte*>(pointer) + 8*sizeof(GLfloat);
			D3DState.ClientVertexArrayState.normalInfo._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.normalInfo._internal.compiledLast = -1;
			D3DState.ClientVertexArrayState.vertexInfo.elementCount = 3;
			D3DState.ClientVertexArrayState.vertexInfo.elementType = GL_FLOAT;
			D3DState.ClientVertexArrayState.vertexInfo.stride = realStride;
			D3DState.ClientVertexArrayState.vertexInfo.data = reinterpret_cast<const GLubyte*>(pointer) + 11*sizeof(GLfloat);
		}
		break;
	default:
		logPrintf("WARNING: glInterleavedArrays: unsupported format 0x%x\n", format);
		break;
	}
}

OPENGL_API void WINAPI glArrayElement( GLint i )
{
	assert( D3DGlobal.pIMBuffer != nullptr );
	if (!(D3DState.ClientVertexArrayState.vertexArrayEnable & VA_ENABLE_VERTEX_BIT)) {
		logPrintf("WARNING: glArrayElement: vertex array is disabled\n");
		return;
	}

	if (D3DState.ClientVertexArrayState.vertexArrayEnable & VA_ENABLE_NORMAL_BIT) {
		D3DVA_CopyArrayToFloats( &D3DState.ClientVertexArrayState.normalInfo, i, D3DState.CurrentState.currentNormal );
	}
	if (D3DState.ClientVertexArrayState.vertexArrayEnable & VA_ENABLE_COLOR_BIT) {
		GLubyte color[4] = { 255, 255, 255, 255 };
		D3DVA_CopyArrayToUBytes( &D3DState.ClientVertexArrayState.colorInfo, i, color );
		D3DState.CurrentState.currentColor = D3DCOLOR_ARGB( color[3], color[0], color[1], color[2] );
	}
	if (D3DState.ClientVertexArrayState.vertexArrayEnable & VA_ENABLE_COLOR2_BIT) {
		GLubyte color[4] = { 0, 0, 0, 0 };
		D3DVA_CopyArrayToUBytes( &D3DState.ClientVertexArrayState.color2Info, i, color );
		D3DState.CurrentState.currentColor2 = D3DCOLOR_ARGB( color[3], color[0], color[1], color[2] );
	}
	if (D3DState.ClientVertexArrayState.vertexArrayEnable & VA_ENABLE_FOG_BIT) {
		GLubyte fogCoord;
		D3DVA_CopyArrayToUBytes( &D3DState.ClientVertexArrayState.fogInfo, i, &fogCoord );
		D3DState.CurrentState.currentColor2 &= (fogCoord << 24);
		D3DState.CurrentState.currentColor2 |= (fogCoord << 24);
	}
	for ( int j = 0; j < D3DGlobal.maxActiveTMU; ++j ) {
		DWORD vaTextureBit = 1 << (VA_TEXTURE_BIT_SHIFT + j);
		if (D3DState.ClientVertexArrayState.vertexArrayEnable & vaTextureBit) {
			GLfloat tc[4] = { 0, 0, 0, 1 };
			D3DVA_CopyArrayToFloats( &D3DState.ClientVertexArrayState.texCoordInfo[j], i, tc );
			if (D3DState.TransformState.texcoordFixEnabled) {
				tc[0] += D3DState.TransformState.texcoordFix[0];
				tc[1] += D3DState.TransformState.texcoordFix[1];
			}
			memcpy( D3DState.CurrentState.currentTexCoord[j], tc, sizeof(tc) );
		}
	}

	GLfloat vertex[4] = { 0, 0, 0, 1 };
	D3DVA_CopyArrayToFloats( &D3DState.ClientVertexArrayState.vertexInfo, i, vertex );

	if (D3DState.ClientVertexArrayState.vertexInfo.elementCount == 4) 
		D3DGlobal.pIMBuffer->AddVertex( vertex[0], vertex[1], vertex[2], vertex[3] );
	else
		D3DGlobal.pIMBuffer->AddVertex( vertex[0], vertex[1], vertex[2] );
}

static void internal_DrawArrays( GLenum mode, GLint first, GLsizei count )
{
#if defined(VA_USE_IMMEDIATE_MODE)
	assert( D3DGlobal.pIMBuffer != nullptr );
	D3DGlobal.pIMBuffer->Begin( mode );

	for (int i = 0; i < count; ++i)
		glArrayElement( first + i );

	D3DGlobal.pIMBuffer->End();
#else
	if ( mode == GL_POINTS ) {
		//points are not supported within DIP, so use immediate mode
		assert( D3DGlobal.pIMBuffer != nullptr );
		D3DGlobal.pIMBuffer->Begin( mode );
		for (int i = 0; i < count; ++i) {
			glArrayElement( first + i );
		}
		D3DGlobal.pIMBuffer->End();
	} else {
		//use vertex array mode
		assert( D3DGlobal.pVABuffer != nullptr );
		D3DGlobal.pVABuffer->SetIndices<GLushort>( mode, first, first + count - 1, count, nullptr );
		D3DGlobal.pVABuffer->DrawPrimitive();
		D3DGlobal.pVABuffer->Unlock();
	}
#endif

//	if (D3DState.ClientVertexArrayState.vertexArrayEnable & VA_ENABLE_COLOR_BIT)
//		D3DState.CurrentState.currentColor = 0xFFFFFFFF;
}
static void internal_DrawElements( GLenum mode, GLuint start, GLuint end, GLsizei count, GLenum type,  const GLvoid *indices, GLuint ibo = 0 )
{
#if defined(VA_USE_IMMEDIATE_MODE)
	assert( D3DGlobal.pIMBuffer != nullptr );
	D3DGlobal.pIMBuffer->Begin( mode );

	switch (type) {
	case GL_UNSIGNED_BYTE:
		{
			const GLubyte *myindices = reinterpret_cast<const GLubyte*>(indices);
			for (int i = 0; i < count; ++i)
				glArrayElement( myindices[i] );
		}
		break;
	case GL_UNSIGNED_SHORT:
		{
			const GLushort *myindices = reinterpret_cast<const GLushort*>(indices);
			for (int i = 0; i < count; ++i)
				glArrayElement( myindices[i] );
		}
		break;
	case GL_UNSIGNED_INT:
		{
			const GLuint *myindices = reinterpret_cast<const GLuint*>(indices);
			for (int i = 0; i < count; ++i)
				glArrayElement( myindices[i] );
		}
		break;
	default:
		logPrintf("WARNING: DrawElements: unsupported index type 0x%x\n", type);
		break;
	}

	D3DGlobal.pIMBuffer->End();
#else
	if ( mode == GL_POINTS ) {
		//points are not supported within DIP, so use immediate mode
		assert( D3DGlobal.pIMBuffer != nullptr );
		D3DGlobal.pIMBuffer->Begin( mode );

		switch (type) {
		case GL_UNSIGNED_BYTE:
			{
				const GLubyte *myindices = reinterpret_cast<const GLubyte*>(indices);
				for (int i = 0; i < count; ++i)
					glArrayElement( myindices[i] );
			}
			break;
		case GL_UNSIGNED_SHORT:
			{
				const GLushort *myindices = reinterpret_cast<const GLushort*>(indices);
				for (int i = 0; i < count; ++i)
					glArrayElement( myindices[i] );
			}
			break;
		case GL_UNSIGNED_INT:
			{
				const GLuint *myindices = reinterpret_cast<const GLuint*>(indices);
				for (int i = 0; i < count; ++i)
					glArrayElement( myindices[i] );
			}
			break;
		default:
			logPrintf("WARNING: DrawElements: unsupported index type 0x%x\n", type);
			break;
		}

		D3DGlobal.pIMBuffer->End();
	} else {
		//use vertex array mode
		assert( D3DGlobal.pVABuffer != nullptr );
		
		switch (type) {
		case GL_UNSIGNED_BYTE:
			D3DGlobal.pVABuffer->SetIndices<GLubyte>( mode, start, end, count, (const GLubyte*)indices, ibo );
			break;
		case GL_UNSIGNED_SHORT:
			D3DGlobal.pVABuffer->SetIndices<GLushort>( mode, start, end, count, (const GLushort*)indices, ibo );
			break;
		case GL_UNSIGNED_INT:
			D3DGlobal.pVABuffer->SetIndices<GLuint>( mode, start, end, count, (const GLuint*)indices, ibo );
			break;
		default:
			logPrintf("WARNING: DrawElements: unsupported index type 0x%x\n", type);
			break;
		}

		D3DGlobal.pVABuffer->DrawPrimitive();
		D3DGlobal.pVABuffer->Unlock();
	}
#endif

//	if (D3DState.ClientVertexArrayState.vertexArrayEnable & VA_ENABLE_COLOR_BIT)
//		D3DState.CurrentState.currentColor = 0xFFFFFFFF;
}

OPENGL_API void WINAPI glDrawArrays( GLenum mode, GLint first, GLsizei count )
{
	D3DDrawTimer drawTimer;
	++s_drawApiCalls;
	tracePrintf("glDrawArrays(mode=0x%x, first=%d, count=%d)\n", mode, first, count);
	D3DState_Check();
	D3DState_AssureBeginScene();
	internal_DrawArrays( mode, first, count );
}
OPENGL_API void WINAPI glDrawElements( GLenum mode, GLsizei count, GLenum type, const GLvoid *indices )
{
	D3DDrawTimer drawTimer;
	++s_drawApiCalls;
	tracePrintf("glDrawElements(mode=0x%x, count=%d, type=0x%x)\n", mode, count, type);
	D3DState_Check();
	D3DState_AssureBeginScene();
	GLuint ibo = 0;
	const GLvoid *resolvedIndices = (const GLvoid*)VBO_ResolveElementPointer(indices, &ibo);
	internal_DrawElements( mode, ~0u, 0, count, type, resolvedIndices, ibo );
}

OPENGL_API void WINAPI glDrawRangeElements( GLenum mode, GLuint start, GLuint end, GLsizei count, GLenum type, const GLvoid *indices )
{
	D3DDrawTimer drawTimer;
	D3DState_Check();
	D3DState_AssureBeginScene();
	GLuint ibo = 0;
	const GLvoid *resolvedIndices = (const GLvoid*)VBO_ResolveElementPointer(indices, &ibo);
	internal_DrawElements( mode, start, end, count, type, resolvedIndices, ibo );
}

OPENGL_API void WINAPI glMultiDrawArrays( GLenum mode, const GLint *first, const GLsizei *count, GLsizei primcount )
{
	D3DState_Check();
	D3DState_AssureBeginScene();
	for (int i = 0; i < primcount; ++i)
		if (count[i] > 0) internal_DrawArrays( mode, first[i], count[i] );
}

OPENGL_API void WINAPI glMultiDrawElements( GLenum mode, GLsizei *count, GLenum type, const GLvoid **indices, GLsizei primcount )
{
	D3DState_Check();
	D3DState_AssureBeginScene();
	for (int i = 0; i < primcount; ++i)
		if (count[i] > 0) internal_DrawElements( mode, ~0u, 0, count[i], type, indices[i] );
}

template<typename T>
static inline bool CheckCompiledArraySize( T **arr, GLsizei *curSize, GLsizei reqSize )
{
	if (*curSize >= reqSize) 
		return true;

	*curSize = reqSize;

	if (!(*arr))
		*arr = (T*)UTIL_Alloc( reqSize * sizeof(T) );
	else
		*arr = (T*)UTIL_Realloc( *arr, reqSize * sizeof(T) );

	return (*arr != nullptr);
}

OPENGL_API void WINAPI glUnlockArrays( void )
{
	if (D3DState.ClientVertexArrayState.vertexInfo._internal.compiledLast >= 0) {
		D3DState.ClientVertexArrayState.vertexInfo._internal.compiledFirst = 0;
		D3DState.ClientVertexArrayState.vertexInfo._internal.compiledLast = -1;
	}
	if (D3DState.ClientVertexArrayState.normalInfo._internal.compiledLast >= 0) {
		D3DState.ClientVertexArrayState.normalInfo._internal.compiledFirst = 0;
		D3DState.ClientVertexArrayState.normalInfo._internal.compiledLast = -1;
	}
	if (D3DState.ClientVertexArrayState.colorInfo._internal.compiledLast >= 0) {
		D3DState.ClientVertexArrayState.colorInfo._internal.compiledFirst = 0;
		D3DState.ClientVertexArrayState.colorInfo._internal.compiledLast = -1;
	}
	for (int i = 0; i < MAX_D3D_TMU; ++i) {
		if (D3DState.ClientVertexArrayState.texCoordInfo[i]._internal.compiledLast >= 0) {
			D3DState.ClientVertexArrayState.texCoordInfo[i]._internal.compiledFirst = 0;
			D3DState.ClientVertexArrayState.texCoordInfo[i]._internal.compiledLast = -1;
		}
	}
}

OPENGL_API void WINAPI glLockArrays( GLint first, GLsizei count )
{
	//compile vertex, normal, texcoord and color arrays
	//secondary color and fog coord arrays are NOT compiled

	//compile vertex array
	if (D3DState.ClientVertexArrayState.vertexInfo._internal.compiledLast >= 0) {
		if (D3DState.ClientVertexArrayState.vertexArrayEnable & VA_ENABLE_VERTEX_BIT) {
			GLfloat **ppdata = &D3DGlobal.compiledVertexArray.compiledVertexData;
			GLint elemCount;
			if (D3DState.ClientVertexArrayState.vertexInfo.elementCount == 4)
				elemCount = 4;
			else
				elemCount = 3;
	
			if (!CheckCompiledArraySize<GLfloat>( ppdata, &D3DGlobal.compiledVertexArray.compiledVertexDataSize, count * elemCount )) {
				D3DGlobal.lastError = E_OUTOFMEMORY;
				return;
			}

			GLfloat *pdata = *ppdata;
			for (int i = 0; i < count; ++i) {
				D3DVA_CopyArrayToFloats( &D3DState.ClientVertexArrayState.vertexInfo, first + i, pdata );
				if (D3DState.ClientVertexArrayState.vertexInfo.elementCount == 2)
					pdata[2] = 0.0f;
				pdata += elemCount;
			}

			D3DState.ClientVertexArrayState.vertexInfo._internal.compiledFirst = first;
			D3DState.ClientVertexArrayState.vertexInfo._internal.compiledLast = first + count - 1;
		}
	}

	//compile normal array
	if (D3DState.ClientVertexArrayState.normalInfo._internal.compiledLast >= 0) {
		if (D3DState.ClientVertexArrayState.vertexArrayEnable & VA_ENABLE_NORMAL_BIT) {
			GLfloat **ppdata = &D3DGlobal.compiledVertexArray.compiledNormalData;
		
			if (!CheckCompiledArraySize<GLfloat>( ppdata, &D3DGlobal.compiledVertexArray.compiledNormalDataSize, count * 3 )) {
				D3DGlobal.lastError = E_OUTOFMEMORY;
				return;
			}

			GLfloat *pdata = *ppdata;
			for (int i = 0; i < count; ++i) {
				D3DVA_CopyArrayToFloats( &D3DState.ClientVertexArrayState.normalInfo, first + i, pdata );
				pdata += 3;
			}

			D3DState.ClientVertexArrayState.normalInfo._internal.compiledFirst = first;
			D3DState.ClientVertexArrayState.normalInfo._internal.compiledLast = first + count - 1;
		}
	}

	//compile color array
	if (D3DState.ClientVertexArrayState.colorInfo._internal.compiledLast >= 0) {
		if (D3DState.ClientVertexArrayState.vertexArrayEnable & VA_ENABLE_COLOR_BIT) {
			DWORD **ppdata = &D3DGlobal.compiledVertexArray.compiledColorData;
		
			if (!CheckCompiledArraySize<DWORD>( ppdata, &D3DGlobal.compiledVertexArray.compiledColorDataSize, count )) {
				D3DGlobal.lastError = E_OUTOFMEMORY;
				return;
			}

			DWORD *pdata = *ppdata;
			for (int i = 0; i < count; ++i) {
				GLubyte color[4] = { 255, 255, 255, 255 };
				D3DVA_CopyArrayToUBytes( &D3DState.ClientVertexArrayState.colorInfo, first + i, color );
				*pdata = D3DCOLOR_ARGB( color[3], color[0], color[1], color[2] );
				++pdata;
			}

			D3DState.ClientVertexArrayState.colorInfo._internal.compiledFirst = first;
			D3DState.ClientVertexArrayState.colorInfo._internal.compiledLast = first + count - 1;
		}
	}

	//compile texcoord arrays
	for ( int j = 0; j < D3DGlobal.maxActiveTMU; ++j ) {
		if (D3DState.ClientVertexArrayState.texCoordInfo[j]._internal.compiledLast >= 0) {
			DWORD vaTextureBit = 1 << (VA_TEXTURE_BIT_SHIFT + j);
			if (D3DState.ClientVertexArrayState.vertexArrayEnable & vaTextureBit) {
				GLfloat **ppdata = &D3DGlobal.compiledVertexArray.compiledTexCoordData[j];
		
				if (!CheckCompiledArraySize<GLfloat>( ppdata, &D3DGlobal.compiledVertexArray.compiledTexCoordDataSize[j], count * 4 )) {
					D3DGlobal.lastError = E_OUTOFMEMORY;
					return;
				}

				GLfloat *pdata = *ppdata;
				for (int i = 0; i < count; ++i) {
					GLfloat tc[4] = { 0, 0, 0, 1 };
					D3DVA_CopyArrayToFloats( &D3DState.ClientVertexArrayState.texCoordInfo[j], first + i, tc );
					if (D3DState.TransformState.texcoordFixEnabled) {
						tc[0] += D3DState.TransformState.texcoordFix[0];
						tc[1] += D3DState.TransformState.texcoordFix[1];
					}
					memcpy( pdata, tc, sizeof(tc) );
					pdata += 4;
				}

				D3DState.ClientVertexArrayState.texCoordInfo[j]._internal.compiledFirst = first;
				D3DState.ClientVertexArrayState.texCoordInfo[j]._internal.compiledLast = first + count - 1;
			}
		}
	}
}