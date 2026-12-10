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
#ifndef	QINDIEGL_D3D_ARRAY_H
#define QINDIEGL_D3D_ARRAY_H

#include <unordered_map>

//---------------------------------------------------
// D3DDynBuffer: one dynamic vertex or index buffer
// used as an append-only ring. Writes go after the
// previous ones with D3DLOCK_NOOVERWRITE; the buffer
// is discarded only when it runs out of space.
//---------------------------------------------------
struct D3DDynBuffer
{
	IDirect3DVertexBuffer9	*vb;
	IDirect3DIndexBuffer9	*ib;
	D3DFORMAT				indexFormat;	// D3DFMT_UNKNOWN for vertex buffers
	UINT					size;
	UINT					cursor;
	UINT					maxSize;

	void	Init( D3DFORMAT fmt, UINT initialSize, UINT maxBytes );
	void	Release();
	void	Grow();
	// returns nullptr on failure; *pWrapped is set when previous contents were discarded
	void*	Lock( UINT bytes, UINT align, UINT *pOffset, bool *pWrapped );
	void	Unlock();
};

//---------------------------------------------------
// Vertex layout of the current draw
//---------------------------------------------------
struct D3DVAFormat
{
	DWORD	fvf;
	GLsizei	vertexSize;			// in floats
	int		numVertexCoords;
	int		texCoordSizes[MAX_D3D_TMU];
	bool	skinning;
	bool	gpuSkin;			// skinning by indexed vertex blending: bind-pose vertices + blend data
	int		skinNormalSource;	// GPU skinning: 0 = +Z, 1 = normal array, 2 = attribute 14 (tangent-space normal)
};

//---------------------------------------------------
// Draw cache key: everything the converted vertex
// and index data depends on. VBO (name, version)
// pins the source contents.
//---------------------------------------------------
struct D3DVAKeyComp
{
	const void	*data;
	GLuint		vbo;
	unsigned	version;
	GLsizei		stride;
	GLenum		type;
	GLint		count;
	unsigned	hashHi;		// content-hashed source: version holds the low half
};

enum { VAKEY_VERTEX = 0, VAKEY_NORMAL, VAKEY_COLOR, VAKEY_WEIGHT, VAKEY_BONEIDX, VAKEY_TEX0, VAKEY_MAX = VAKEY_TEX0 + MAX_D3D_TMU };

// why a draw was streamed instead of replayed from the cache (title-bar stats)
enum { VAREJ_NONE = 0, VAREJ_SKIN, VAREJ_SPECULAR, VAREJ_CLIENT, VAREJ_DYNAMIC, VAREJ_TEXGEN, VAREJ_NEW, VAREJ_MAX };

struct D3DDrawKey
{
	GLenum			mode;
	GLsizei			count;
	GLuint			start;
	GLuint			end;
	GLuint			indexType;		// 0 = generated (glDrawArrays), else sizeof index
	const void		*indexData;
	GLuint			ibo;
	unsigned		iboVersion;
	unsigned		indexHashHi;
	DWORD			fvf;
	DWORD			vaEnable;
	DWORD			texEnabledMask;
	DWORD			constColor;
	DWORD			tcFixEnabled;
	float			tcFix[2];
	float			boneScale;		// GPU skinning: bone index scale, maps indices to palette slots
	D3DVAKeyComp	comp[VAKEY_MAX];
};

struct D3DDrawCacheEntry
{
	D3DDrawKey	key;
	UINT		vbOffset;
	UINT		stride;
	UINT		startIndex;
	int			ibType;			// 0 = 16-bit, 1 = 32-bit
	GLint		lockFirst;
	GLsizei		lockCount;
	GLsizei		primitiveIndexCount;
	int			skinMaxIndex;	// GPU skinning: highest blend index in the vertices
};

class D3DVABuffer
{
public:
	D3DVABuffer();
	~D3DVABuffer();
	void Lock( GLint first, GLint last );
	void Unlock();
	template<typename T> void SetIndices( GLenum mode, GLuint start, GLuint end, GLsizei count, const T *indices, GLuint ibo = 0 );
	void DrawPrimitive();
	void ResetSwapFrame();		// called once per frame from SwapBuffers

	GLint GetLockFirst() const { return m_lockFirst; }
	GLsizei GetLockCount() const { return m_lockCount; }

	// shared vertex ring for immediate mode
	GLfloat* LockStreamVertices( UINT bytes, UINT *pOffset );
	void UnlockStreamVertices() { m_streamVB.Unlock(); }
	IDirect3DVertexBuffer9* GetStreamVertexBuffer() const { return m_streamVB.vb; }

	struct Stats {
		int			draws;
		int			cacheHits;
		int			cacheBuilds;
		int			evictions;
		unsigned	streamedBytes;
		unsigned	cachedBytes;
		int			rejects[VAREJ_MAX];
		unsigned	hashedBytes;	// client/rewritten source data hashed for the content cache
	};
	Stats		m_stats;		// current frame
	Stats		m_lastStats;	// previous frame, for display

protected:
	void ComputeFormat( D3DVAFormat &fmt ) const;
	void FillVertices( GLfloat *pLockedVertices, GLint first, GLsizei count, const D3DVAFormat &fmt );
	void FillSkinnedVertices( GLfloat *pLockedVertices, GLint first, GLsizei count, const D3DVAFormat &fmt );
	bool FillVerticesTexGen( GLfloat *pLockedVertices, GLint first, GLsizei count, const D3DVAFormat &fmt );
	void SetupTexCoords( const float *texcoords, const float *position, const float *normal, int stage, float *out_texcoords );
	int BuildDrawKey( D3DDrawKey &key, GLenum mode, GLuint start, GLuint end, GLsizei count, GLuint indexType, const void *indices, GLuint ibo, const D3DVAFormat &fmt, bool rangeKnown );
	void OnPoolWrapped();
	template<typename T> void WriteIndices( void *pDest, GLenum mode, GLsizei count, const T *indices, bool trackRange, GLuint *pMin, GLuint *pMax ) const;

	inline void SetIndex( void *pDest, GLuint dstIndex, GLsizei srcIndex ) const
	{
		if (m_indexSize == 4)
			*((GLuint*)pDest + dstIndex) = (GLuint)srcIndex;
		else
			*((GLushort*)pDest + dstIndex) = (GLushort)srcIndex;
	}
	template<typename T>
	inline void SetIndex( void *pDest, GLuint dstIndex, T srcIndex ) const
	{
		if (m_indexSize == 4)
			*((GLuint*)pDest + dstIndex) = (GLuint)srcIndex;
		else
			*((GLushort*)pDest + dstIndex) = (GLushort)srcIndex;
	}

private:
	D3DDynBuffer				m_streamVB;
	D3DDynBuffer				m_streamIB[2];		// 16-bit, 32-bit
	D3DDynBuffer				m_poolVB;
	D3DDynBuffer				m_poolIB[2];
	std::unordered_map<unsigned long long, D3DDrawCacheEntry>	m_cache;
	std::unordered_map<unsigned long long, int>	m_seen;		// key -> frame first seen, for admission
	int							m_lastEvictFrame;

	D3DVAFormat					m_format;
	GLsizei						m_vertexSize;
	GLsizei						m_indexSize;
	GLint						m_lockFirst;
	GLsizei						m_lockCount;
	GLenum						m_primitiveType;
	GLsizei						m_primitiveIndexCount;
	UINT						m_startIndex;
	int							m_skinMaxIndex;		// GPU skinning: bones WORLDMATRIX(1..n) the draw needs
	int							m_streamReason;		// VAREJ_* of the draw being streamed, for the stats
};

#endif //QINDIEGL_D3D_ARRAY_H
