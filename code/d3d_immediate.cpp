/***************************************************************************
* Copyright ( C ) 2011-2016, Crystice Softworks.
* 
* This file is part of QindieGL source code.
* Please note that QindieGL is not driver, it's emulator.
* 
* QindieGL source code is free software; you can redistribute it and/or 
* modify it under the terms of the GNU General Public License as 
* published by the Free Software Foundation; either version 2 of 
* the License, or ( at your option ) any later version.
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
#include "d3d_matrix_stack.hpp"
#include "d3d_lists.hpp"

//==================================================================================
// OpenGL Immediate Mode
//==================================================================================

D3DIMBuffer :: D3DIMBuffer( )
{
	m_maxVertexCount = c_IMBufferGrowSize;
	m_pBuffer = ( D3DIMBufferVertex* )UTIL_Alloc( m_maxVertexCount * sizeof( D3DIMBufferVertex ) );
	m_bBegan = false;
	m_bXYZW = false;
	for (int i = 0; i < c_MaxSwapFrame; ++i) {
		m_pVertexBuffer[i] = nullptr;
		m_vbAllocSize[i] = 0;
	}
	m_swapFrame = 0;
}

D3DIMBuffer :: ~D3DIMBuffer( )
{
	UTIL_Free( m_pBuffer );
	for (int i = 0; i < c_MaxSwapFrame; ++i) {
		if ( m_pVertexBuffer[i] ) {
			m_pVertexBuffer[i]->Release();
			m_pVertexBuffer[i] = nullptr;
		}
	}
}

void D3DIMBuffer :: EnsureBufferSize( int numVerts )
{
	if ( m_maxVertexCount >= m_vertexCount + numVerts )
		return;
	m_maxVertexCount += c_IMBufferGrowSize;
	m_pBuffer = ( D3DIMBufferVertex* )UTIL_Realloc( m_pBuffer, m_maxVertexCount * sizeof( D3DIMBufferVertex ) );
}

UINT D3DIMBuffer :: ReorderBufferToFVF( int fvf )
{
	const D3DIMBufferVertex *src = m_pBuffer;
	float *dst = ( float* )m_pBuffer;
	int vertexSize = 0;

	// Decode per-sampler texcoord float count from FVF
	auto getTexCoordFloats = []( int fvf, int samplerIdx ) -> int {
		int fmt = ( fvf >> ( samplerIdx * 2 + 16 ) ) & 3;
		// 0=2D, 1=3D, 2=4D, 3=1D
		static const int sizes[] = { 2, 3, 4, 1 };
		return sizes[fmt];
	};

	// IMPORTANT: Check XYZW before XYZ because D3DFVF_XYZW (0x4002) includes
	// the D3DFVF_XYZ (0x002) bit, so (fvf & D3DFVF_XYZ) is true for both.
	if ( fvf & 0x4000 )
		vertexSize += sizeof(FLOAT)*4;
	else if ( fvf & D3DFVF_XYZ )
		vertexSize += sizeof(FLOAT)*3;
	if ( fvf & D3DFVF_DIFFUSE )
		vertexSize += sizeof( DWORD );
	if ( fvf & D3DFVF_SPECULAR )
		vertexSize += sizeof( DWORD );
	if ( fvf & D3DFVF_NORMAL )
		vertexSize += sizeof(FLOAT)*3;

	int numSamplers = ( fvf & D3DFVF_TEXCOUNT_MASK ) >> D3DFVF_TEXCOUNT_SHIFT;
	for ( int s = 0; s < numSamplers; ++s )
		vertexSize += sizeof(FLOAT) * getTexCoordFloats( fvf, s );

	for ( int i = 0; i < m_vertexCount; ++i ) {
		if ( fvf & 0x4000 ) {
			memcpy( dst, src->position, sizeof(FLOAT)*4 );
			dst += 4;
		} else if ( fvf & D3DFVF_XYZ ) {
			memcpy( dst, src->position, sizeof(FLOAT)*3 );
			dst += 3;
		}
		if ( fvf & D3DFVF_NORMAL ) {
			memcpy( dst, src->normal, sizeof(FLOAT)*3 );
			dst += 3;
		}
		if ( fvf & D3DFVF_DIFFUSE ) {
			*( DWORD* )dst = src->color;
			++dst;
		}
		if ( fvf & D3DFVF_SPECULAR ) {
			*( DWORD* )dst = src->color2;
			++dst;
		}

		int tcIdx = 0;
		for ( int j = 0; j < D3DGlobal.maxActiveTMU; ++j ) {
			if ( m_samplerMask & ( 1 << j ) ) {
				int tcFloats = getTexCoordFloats( fvf, tcIdx );
				memcpy( dst, src->texCoord[j], sizeof(FLOAT) * tcFloats );
				dst += tcFloats;
				++tcIdx;
			}
		}
		++src;
	}

	return vertexSize;
}

UINT D3DIMBuffer :: ReorderBufferToVB( int fvf, int fvfStride, UINT *pOffset )
{
	const D3DIMBufferVertex *src = m_pBuffer;

	// immediate mode shares the vertex array ring (NOOVERWRITE appends)
	int requiredSize = m_vertexCount * fvfStride;
	float *dst = D3DGlobal.pVABuffer ? D3DGlobal.pVABuffer->LockStreamVertices( requiredSize, pOffset ) : nullptr;
	if ( !dst )
		return 0;

	// Decode per-sampler texcoord float count from FVF
	auto getTexCoordFloats = []( int fvf, int samplerIdx ) -> int {
		int fmt = ( fvf >> ( samplerIdx * 2 + 16 ) ) & 3;
		static const int sizes[] = { 2, 3, 4, 1 };
		return sizes[fmt];
	};

	for ( int i = 0; i < m_vertexCount; ++i ) {
		if ( m_bXYZW == false ) {
			memcpy( dst, src->position, sizeof(FLOAT)*3 );
			dst += 3;
		} else {
			memcpy( dst, src->position, sizeof(FLOAT)*4 );
			dst += 4;
		}
		if ( fvf & D3DFVF_NORMAL ) {
			memcpy( dst, src->normal, sizeof(FLOAT)*3 );
			dst += 3;
		}
		if ( fvf & D3DFVF_DIFFUSE ) {
			*( DWORD* )dst = src->color;
			++dst;
		}
		if ( fvf & D3DFVF_SPECULAR ) {
			*( DWORD* )dst = src->color2;
			++dst;
		}

		int tcIdx = 0;
		for ( int j = 0; j < D3DGlobal.maxActiveTMU; ++j ) {
			if ( m_samplerMask & ( 1 << j ) ) {
				int tcFloats = getTexCoordFloats( fvf, tcIdx );
				memcpy( dst, src->texCoord[j], sizeof(FLOAT) * tcFloats );
				dst += tcFloats;
				++tcIdx;
			}
		}
		++src;
	}

	D3DGlobal.pVABuffer->UnlockStreamVertices();
	return 1;
}

void D3DIMBuffer :: Begin( GLenum primType )
{
	m_primitiveType = primType;
	m_vertexCount = 0;
	m_passedVertexCount = 0;
	m_bBegan = true;
	m_bXYZW = false;
}

void D3DIMBuffer :: End( )
{
	if ( !m_vertexCount || !m_bBegan ) 
		return;

	if ( m_primitiveType == GL_LINE_LOOP ) {
		//close line
		EnsureBufferSize( 1 );
		D3DIMBufferVertex *pVertex = &m_pBuffer[m_vertexCount];
		++m_vertexCount;
		memcpy( pVertex, m_pBuffer, sizeof( D3DIMBufferVertex ) );
	}

	// Log vertex data BEFORE reorder (while it's still in D3DIMBufferVertex format)
	if ( g_bTraceLog && m_vertexCount > 0 ) {
		tracePrintf("  IMEnd: verts=%d prim=0x%x color=0x%08x lighting=%d\n",
			m_vertexCount, m_primitiveType, m_pBuffer[0].color,
			D3DState.EnableState.lightingEnabled);
		int logCount = (m_vertexCount < 8) ? m_vertexCount : 8;
		for ( int v = 0; v < logCount; ++v ) {
			tracePrintf("    v[%d] pos=(%.4f,%.4f,%.4f) tc=(%.4f,%.4f) col=0x%08x\n",
				v, m_pBuffer[v].position[0], m_pBuffer[v].position[1], m_pBuffer[v].position[2],
				m_pBuffer[v].texCoord[0][0], m_pBuffer[v].texCoord[0][1], m_pBuffer[v].color);
		}
	}

	// F9 one-frame dump (log enabled with F11): geometry, texcoords and the sampler
	// state the device actually uses, to chase GUI texture artifacts
	{
		extern int g_qglFrameCount;
		extern int g_qglDumpFrame;
		if ( g_qglFrameCount == g_qglDumpFrame && g_qglDumpFrame >= 0 ) {
			static int s_imSeq = 0;
			static int s_imDumpFrame = -1;
			if ( s_imDumpFrame != g_qglFrameCount ) {
				s_imDumpFrame = g_qglFrameCount;
				s_imSeq = 0;
				D3DXMATRIX projMtx = *D3DGlobal.projectionMatrixStack->top();
				const float *p = (const float*)&projMtx;
				logPrintf("IMDUMP frame %d: viewport %u,%u %ux%u proj row0=(%g %g %g %g) row1=(%g %g %g %g) row3=(%g %g %g %g)\n",
					g_qglFrameCount, D3DState.viewport.X, D3DState.viewport.Y, D3DState.viewport.Width, D3DState.viewport.Height,
					p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[12], p[13], p[14], p[15]);
			}
			DWORD addrU = 0, addrV = 0, magF = 0, minF = 0, mipF = 0, colorOp = 0, blend = 0, src = 0, dst = 0;
			D3DGlobal.pDevice->GetSamplerState( 0, D3DSAMP_ADDRESSU, &addrU );
			D3DGlobal.pDevice->GetSamplerState( 0, D3DSAMP_ADDRESSV, &addrV );
			D3DGlobal.pDevice->GetSamplerState( 0, D3DSAMP_MAGFILTER, &magF );
			D3DGlobal.pDevice->GetSamplerState( 0, D3DSAMP_MINFILTER, &minF );
			D3DGlobal.pDevice->GetSamplerState( 0, D3DSAMP_MIPFILTER, &mipF );
			D3DGlobal.pDevice->GetTextureStageState( 0, D3DTSS_COLOROP, &colorOp );
			D3DGlobal.pDevice->GetRenderState( D3DRS_ALPHABLENDENABLE, &blend );
			D3DGlobal.pDevice->GetRenderState( D3DRS_SRCBLEND, &src );
			D3DGlobal.pDevice->GetRenderState( D3DRS_DESTBLEND, &dst );
			IDirect3DBaseTexture9 *tex0 = nullptr;
			D3DGlobal.pDevice->GetTexture( 0, &tex0 );
			UINT tw = 0, th = 0;
			if ( tex0 && tex0->GetType() == D3DRTYPE_TEXTURE ) {
				D3DSURFACE_DESC desc;
				if ( SUCCEEDED( ((IDirect3DTexture9*)tex0)->GetLevelDesc( 0, &desc ) ) ) { tw = desc.Width; th = desc.Height; }
			}
			logPrintf("IMDUMP[%d]: prim=0x%x verts=%d tex0=%p %ux%u addrU=%u addrV=%u mag=%u min=%u mip=%u colorOp=%u blend=%u src=%u dst=%u texEnabled=%u envMode=0x%x\n",
				s_imSeq++, m_primitiveType, m_vertexCount, tex0, tw, th, addrU, addrV, magF, minF, mipF, colorOp, blend, src, dst,
				(unsigned)D3DState.EnableState.textureEnabled[0], D3DState.TextureState.TextureCombineState[0].envMode);
			if ( tex0 ) tex0->Release();
			D3DState_DumpStages();
			int logCount = (m_vertexCount < 8) ? m_vertexCount : 8;
			for ( int v = 0; v < logCount; ++v ) {
				logPrintf("    v[%d] pos=(%.3f,%.3f) tc0=(%.5f,%.5f) col=%08x\n",
					v, m_pBuffer[v].position[0], m_pBuffer[v].position[1],
					m_pBuffer[v].texCoord[0][0], m_pBuffer[v].texCoord[0][1], m_pBuffer[v].color);
			}
		}
	}

	//build FVF
	int iFVF = D3DFVF_DIFFUSE;
	if ( !D3DGlobal.settings.remixProfile || D3DState.EnableState.lightingEnabled )
		iFVF |= D3DFVF_NORMAL;
	if ( m_bXYZW )
		iFVF |= D3DFVF_XYZW;
	else
		iFVF |= D3DFVF_XYZ;

	if ( ( D3DState.EnableState.fogEnabled && D3DState.FogState.fogCoordMode ) ||
		 D3DState.EnableState.colorSumEnabled )
		iFVF |= D3DFVF_SPECULAR;

	int numSamplers = 0;
	m_samplerMask = 0;
	for ( int i = 0; i < D3DGlobal.maxActiveTMU; ++i ) {
		if ( D3DState.EnableState.textureEnabled[i] ) {
			m_samplerMask |= ( 1 << i );
			if ( D3DGlobal.settings.remixProfile )
				iFVF |= D3DFVF_TEXCOORDSIZE2( numSamplers );
			else
				iFVF |= D3DFVF_TEXCOORDSIZE4( numSamplers );
			++numSamplers;
		}
	}
	iFVF |= ( numSamplers << D3DFVF_TEXCOUNT_SHIFT );

	HRESULT hr = D3DCache_SetFVF( iFVF );
	if ( FAILED( hr ) ) {
		D3DGlobal.lastError = hr;
		tracePrintf("  IMEnd: SetFVF(0x%x) FAILED hr=0x%08x\n", iFVF, hr);
		m_vertexCount = 0;
		return;
	}

	// Determine primitive type and count
	D3DPRIMITIVETYPE d3dPrimType;
	UINT primCount = 0;
	switch ( m_primitiveType )
	{
	case GL_POINTS:
		d3dPrimType = D3DPT_POINTLIST;
		primCount = m_vertexCount;
		break;
	case GL_LINES:
		d3dPrimType = D3DPT_LINELIST;
		primCount = m_vertexCount / 2;
		break;
	case GL_LINE_STRIP:
	case GL_LINE_LOOP:
		d3dPrimType = D3DPT_LINESTRIP;
		primCount = m_vertexCount - 1;
		break;
	case GL_QUADS:
	case GL_TRIANGLES:
		d3dPrimType = D3DPT_TRIANGLELIST;
		primCount = m_vertexCount / 3;
		break;
	case GL_QUAD_STRIP:
	case GL_TRIANGLE_STRIP:
		d3dPrimType = D3DPT_TRIANGLESTRIP;
		primCount = m_vertexCount - 2;
		break;
	case GL_POLYGON:
	case GL_TRIANGLE_FAN:
		d3dPrimType = D3DPT_TRIANGLEFAN;
		primCount = m_vertexCount - 2;
		break;
	default:
		logPrintf( "WARNING: glBegin - unsupported mode 0x%x\n", m_primitiveType );
		m_bBegan = false;
		return;
	}

	if ( primCount == 0 ) {
		m_bBegan = false;
		return;
	}

	if ( D3DGlobal.settings.remixProfile )
	{
		// Compute FVF stride (must match ReorderBufferToFVF logic)
		auto getTexCoordFloats = []( int fvf, int samplerIdx ) -> int {
			int fmt = ( fvf >> ( samplerIdx * 2 + 16 ) ) & 3;
			static const int sizes[] = { 2, 3, 4, 1 };
			return sizes[fmt];
		};
		int fvfStride = 0;
		if ( iFVF & 0x4000 )
			fvfStride += sizeof(FLOAT)*4;
		else if ( iFVF & D3DFVF_XYZ )
			fvfStride += sizeof(FLOAT)*3;
		if ( iFVF & D3DFVF_NORMAL )
			fvfStride += sizeof(FLOAT)*3;
		if ( iFVF & D3DFVF_DIFFUSE )
			fvfStride += sizeof(DWORD);
		if ( iFVF & D3DFVF_SPECULAR )
			fvfStride += sizeof(DWORD);
		for ( int s = 0; s < numSamplers; ++s )
			fvfStride += sizeof(FLOAT) * getTexCoordFloats( iFVF, s );

		if ( g_bTraceLog ) {
			tracePrintf("  IMEnd: FVF=0x%x vertSize=%d texUnits=%d (VB path)\n", iFVF, fvfStride, numSamplers);
		}

		UINT streamOffset = 0;
		if ( ReorderBufferToVB( iFVF, fvfStride, &streamOffset ) ) {
			hr = D3DCache_SetStreamSource0( D3DGlobal.pVABuffer->GetStreamVertexBuffer(), streamOffset, fvfStride );
			if ( SUCCEEDED( hr ) ) {
				D3DGuiClamp gc;
				D3DState_BeginGuiClamp( gc, TexCoordsInUnitRange() );
				hr = D3DGlobal.pDevice->DrawPrimitive( d3dPrimType, 0, primCount );
				++g_d3dCalls[D3DCALL_DRAW];
				D3DState_EndGuiClamp( gc );
			}
			if ( g_bTraceLog && FAILED( hr ) ) {
				tracePrintf("  IMEnd: DrawPrimitive FAILED hr=0x%08x\n", hr);
			}
		}
	}
	else
	{
		const bool tcInRange = TexCoordsInUnitRange();
		//reorder buffer in-place for DrawPrimitiveUP
		UINT vertexSize = ReorderBufferToFVF( iFVF );

		if ( g_bTraceLog ) {
			tracePrintf("  IMEnd: FVF=0x%x vertSize=%u texUnits=%d\n", iFVF, vertexSize, numSamplers);
		}

		D3DGuiClamp gc;
		D3DState_BeginGuiClamp( gc, tcInRange );
		hr = D3DGlobal.pDevice->DrawPrimitiveUP( d3dPrimType, primCount, m_pBuffer, vertexSize );
		++g_d3dCalls[D3DCALL_DRAW];
		D3DState_EndGuiClamp( gc );
		// DrawPrimitiveUP leaves stream 0 and the index buffer unset
		D3DCache_InvalidateStreams();
		if ( g_bTraceLog && FAILED( hr ) ) {
			tracePrintf("  IMEnd: DrawPrimitiveUP FAILED hr=0x%08x\n", hr);
		}
	}

	m_bBegan = false;
}

bool D3DIMBuffer :: TexCoordsInUnitRange() const
{
	const int tmu = D3DState_GuiClampTMU();
	if (tmu < 0)
		return false;
	const float eps = 1e-4f;
	for (int v = 0; v < m_vertexCount; ++v) {
		const float *tc = m_pBuffer[v].texCoord[tmu];
		if (tc[0] < -eps || tc[0] > 1.0f + eps || tc[1] < -eps || tc[1] > 1.0f + eps)
			return false;
	}
	return true;
}

void D3DIMBuffer :: SetupTexCoords( D3DIMBufferVertex *pVertex, int stage )
{
	if ( !D3DState.EnableState.texGenEnabled[stage] ) {
		memcpy( pVertex->texCoord[stage], D3DState.CurrentState.currentTexCoord[stage], sizeof(FLOAT)*4 );
		return;
	}

	const float *in_coords = D3DState.CurrentState.currentTexCoord[stage];
	float *out_coords = pVertex->texCoord[stage];

	GLenum currentGen( ~0u );
	float tr_position[4];
	float tr_normal[3];

	for ( int i = 0; i < 4; ++i, ++in_coords, ++out_coords ) {
		if ( !( D3DState.EnableState.texGenEnabled[stage] & ( 1 << i ) ) ) {
			*out_coords = *in_coords;
		} else {
			if ( currentGen != D3DState.TextureState.TexGen[stage][i].mode ) {
				if ( D3DState.TextureState.TexGen[stage][i].trVertex )
					D3DState.TextureState.TexGen[stage][i].trVertex( pVertex->position, tr_position );
				if ( D3DState.TextureState.TexGen[stage][i].trNormal )
					D3DState.TextureState.TexGen[stage][i].trNormal( pVertex->normal, tr_normal );
				currentGen = D3DState.TextureState.TexGen[stage][i].mode;
			}
			D3DState.TextureState.TexGen[stage][i].func( stage, i, tr_position, tr_normal, out_coords );
		}
	}
}

void D3DIMBuffer :: AddVertex( float x, float y, float z )
{
	if ( !m_bBegan ) return;

	//if we finalize a quad, add two additional vertices so we will
	//be able to render it as triangles
	if ( ( m_primitiveType == GL_QUADS ) && ( ( m_passedVertexCount % 4 ) == 3 ) ) {
		EnsureBufferSize( 3 );
		memcpy( m_pBuffer + m_vertexCount, m_pBuffer + m_vertexCount - 3, sizeof( D3DIMBufferVertex ) );
		memcpy( m_pBuffer + m_vertexCount + 1, m_pBuffer + m_vertexCount - 1, sizeof( D3DIMBufferVertex ) );
		m_vertexCount += 2;
	} else {
		EnsureBufferSize( 1 );
	}

	D3DIMBufferVertex *pVertex = &m_pBuffer[m_vertexCount];
	++m_vertexCount;

	pVertex->position[0] = x;
	pVertex->position[1] = y;
	pVertex->position[2] = z;
	pVertex->position[3] = 1.0f;
	pVertex->color = D3DState.CurrentState.currentColor;
	pVertex->color2 = D3DState.CurrentState.currentColor2;
	memcpy( pVertex->normal, D3DState.CurrentState.currentNormal, sizeof( D3DState.CurrentState.currentNormal ) );

	for ( int i = 0; i < D3DGlobal.maxActiveTMU; ++i ) {
		if ( D3DState.EnableState.textureEnabled[i] ) {
			SetupTexCoords( pVertex, i );
		}
	}

	++m_passedVertexCount;
}

void D3DIMBuffer :: AddVertex( float x, float y, float z, float w )
{
	if ( !m_bBegan ) return;

	//if we finalize a quad, add two additional vertices so we will
	//be able to render it as triangles
	if ( ( m_primitiveType == GL_QUADS ) && ( ( m_passedVertexCount % 4 ) == 3 ) ) {
		EnsureBufferSize( 3 );
		memcpy( m_pBuffer + m_vertexCount, m_pBuffer + m_vertexCount - 3, sizeof( D3DIMBufferVertex ) );
		memcpy( m_pBuffer + m_vertexCount + 1, m_pBuffer + m_vertexCount - 1, sizeof( D3DIMBufferVertex ) );
		m_vertexCount += 2;
	} else {
		EnsureBufferSize( 1 );
	}

	D3DIMBufferVertex *pVertex = &m_pBuffer[m_vertexCount];
	++m_vertexCount;

	pVertex->position[0] = x;
	pVertex->position[1] = y;
	pVertex->position[2] = z;
	pVertex->position[3] = w;
	m_bXYZW = true;
	pVertex->color = D3DState.CurrentState.currentColor;
	pVertex->color2 = D3DState.CurrentState.currentColor2;
	memcpy( pVertex->normal, D3DState.CurrentState.currentNormal, sizeof( D3DState.CurrentState.currentNormal ) );

	for ( int i = 0; i < D3DGlobal.maxActiveTMU; ++i ) {
		if ( D3DState.EnableState.textureEnabled[i] ) {
			SetupTexCoords( pVertex, i );
		}
	}

	++m_passedVertexCount;
}

//=========================================
// These immediate mode functions modify
// current state and do not draw anything
//=========================================
template<typename T> inline void D3D_SetColor( T red, T green, T blue )
{
	D3DState.CurrentState.currentColor = D3DCOLOR_ARGB( 
		0xFF,
		QINDIEGL_CLAMP( ( red / std::numeric_limits<T>::max( ) ) * 255 ),
		QINDIEGL_CLAMP( ( green / std::numeric_limits<T>::max( ) ) * 255 ),
		QINDIEGL_CLAMP( ( blue / std::numeric_limits<T>::max( ) ) * 255 )
	 );
}
template<typename T> inline void D3D_SetColor( T red, T green, T blue, T alpha )
{
	D3DState.CurrentState.currentColor = D3DCOLOR_ARGB( 
		QINDIEGL_CLAMP( ( alpha / std::numeric_limits<T>::max( ) ) * 255 ),
		QINDIEGL_CLAMP( ( red / std::numeric_limits<T>::max( ) ) * 255 ),
		QINDIEGL_CLAMP( ( green / std::numeric_limits<T>::max( ) ) * 255 ),
		QINDIEGL_CLAMP( ( blue / std::numeric_limits<T>::max( ) ) * 255 )
	 );
}
inline void D3D_SetColor( GLbyte red, GLbyte green, GLbyte blue, GLbyte alpha )
{
	D3DState.CurrentState.currentColor = D3DCOLOR_ARGB( 
		( BYTE )alpha,
		( BYTE )red,
		( BYTE )green,
		( BYTE )blue
	 );
}
inline void D3D_SetColor( GLubyte red, GLubyte green, GLubyte blue, GLubyte alpha )
{
	D3DState.CurrentState.currentColor = D3DCOLOR_ARGB( 
		alpha,
		red,
		green,
		blue
	 );
}
inline void D3D_SetColor( GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha )
{
	D3DState.CurrentState.currentColor = D3DCOLOR_ARGB( 
		QINDIEGL_CLAMP( alpha * 255.0f ),
		QINDIEGL_CLAMP( red * 255.0f ),
		QINDIEGL_CLAMP( green * 255.0f ),
		QINDIEGL_CLAMP( blue * 255.0f )
	 );
}
inline void D3D_SetColor( GLdouble red, GLdouble green, GLdouble blue, GLdouble alpha )
{
	D3DState.CurrentState.currentColor = D3DCOLOR_ARGB( 
		QINDIEGL_CLAMP( (FLOAT)alpha * 255.0f ),
		QINDIEGL_CLAMP( (FLOAT)red * 255.0f ),
		QINDIEGL_CLAMP( (FLOAT)green * 255.0f ),
		QINDIEGL_CLAMP( (FLOAT)blue * 255.0f )
	 );
}
template<typename T> inline void D3D_SetColor2( T red, T green, T blue )
{
	D3DState.CurrentState.currentColor &= 0xFF000000;
	D3DState.CurrentState.currentColor |= QINDIEGL_CLAMP( ( red / std::numeric_limits<T>::max( ) ) * 255 ) << 16;
	D3DState.CurrentState.currentColor |= QINDIEGL_CLAMP( ( green / std::numeric_limits<T>::max( ) ) * 255 ) << 8;
	D3DState.CurrentState.currentColor |= QINDIEGL_CLAMP( ( blue / std::numeric_limits<T>::max( ) ) * 255 );
}
inline void D3D_SetColor2( GLbyte red, GLbyte green, GLbyte blue )
{
	D3DState.CurrentState.currentColor &= 0xFF000000;
	D3DState.CurrentState.currentColor |= ( BYTE )red << 16;
	D3DState.CurrentState.currentColor |= ( BYTE )green << 8;
	D3DState.CurrentState.currentColor |= ( BYTE )blue;
}
inline void D3D_SetColor2( GLubyte red, GLubyte green, GLubyte blue )
{
	D3DState.CurrentState.currentColor &= 0xFF000000;
	D3DState.CurrentState.currentColor |= red << 16;
	D3DState.CurrentState.currentColor |= green << 8;
	D3DState.CurrentState.currentColor |= blue;
}
inline void D3D_SetColor2( GLfloat red, GLfloat green, GLfloat blue )
{
	D3DState.CurrentState.currentColor &= 0xFF000000;
	D3DState.CurrentState.currentColor |= QINDIEGL_CLAMP( red * 255.0f ) << 16;
	D3DState.CurrentState.currentColor |= QINDIEGL_CLAMP( green * 255.0f ) << 8;
	D3DState.CurrentState.currentColor |= QINDIEGL_CLAMP( blue * 255.0f );
}
inline void D3D_SetColor2( GLdouble red, GLdouble green, GLdouble blue )
{
	D3DState.CurrentState.currentColor &= 0xFF000000;
	D3DState.CurrentState.currentColor |= QINDIEGL_CLAMP( (FLOAT)red * 255.0f ) << 16;
	D3DState.CurrentState.currentColor |= QINDIEGL_CLAMP( (FLOAT)green * 255.0f ) << 8;
	D3DState.CurrentState.currentColor |= QINDIEGL_CLAMP( (FLOAT)blue * 255.0f );
}
inline void D3D_SetFogCoord( GLfloat value )
{
	GLubyte byteValue = 255 - static_cast<GLubyte>( QINDIEGL_CLAMP( value * 255.0f ) );
	D3DState.CurrentState.currentColor2 &= ( byteValue << 24 );
	D3DState.CurrentState.currentColor2 |= ( byteValue << 24 );
}
template<typename T> inline void D3D_SetNormal( T x, T y, T z )
{
	D3DState.CurrentState.currentNormal[0] = (FLOAT)x / std::numeric_limits<T>::max( );
	D3DState.CurrentState.currentNormal[1] = (FLOAT)y / std::numeric_limits<T>::max( );
	D3DState.CurrentState.currentNormal[2] = (FLOAT)z / std::numeric_limits<T>::max( );
}
inline void D3D_SetNormal( GLfloat x, GLfloat y, GLfloat z )
{
	D3DState.CurrentState.currentNormal[0] = x;
	D3DState.CurrentState.currentNormal[1] = y;
	D3DState.CurrentState.currentNormal[2] = z;
}
inline void D3D_SetNormal( GLdouble x, GLdouble y, GLdouble z )
{
	D3DState.CurrentState.currentNormal[0] = (FLOAT)x;
	D3DState.CurrentState.currentNormal[1] = (FLOAT)y;
	D3DState.CurrentState.currentNormal[2] = (FLOAT)z;
}
template<typename T> inline void D3D_SetTexCoord( GLenum target, T s, T t, T r, T q )
{
	//HACK: workaround for Quake3: it uses targets 0 and 1 instead of GL_TEXTURE0_ARB and GL_TEXTURE1_ARB
	//HACK: it seems that drivers were fixed after Carmack's code, not vise versa : )
	int stage = target;
	if ( stage >= GL_TEXTURE0_ARB ) stage -= GL_TEXTURE0_ARB;
	if ( stage < 0 || stage >= D3DGlobal.maxActiveTMU ) return;

	D3DState.CurrentState.currentTexCoord[stage][0] = (FLOAT)s;
	D3DState.CurrentState.currentTexCoord[stage][1] = (FLOAT)t;
	D3DState.CurrentState.currentTexCoord[stage][2] = (FLOAT)r;
	D3DState.CurrentState.currentTexCoord[stage][3] = (FLOAT)q;

	if ( D3DState.TransformState.texcoordFixEnabled ) {
		D3DState.CurrentState.currentTexCoord[stage][0] += D3DState.TransformState.texcoordFix[0];
		D3DState.CurrentState.currentTexCoord[stage][1] += D3DState.TransformState.texcoordFix[1];
	}
}

OPENGL_API void WINAPI glColor3b( GLbyte red, GLbyte green, GLbyte blue )
{
	D3D_SetColor( red, green, blue, SCHAR_MAX );
}
OPENGL_API void WINAPI glColor3bv( const GLbyte *v )
{
	D3D_SetColor( v[0], v[1], v[2], SCHAR_MAX );
}
OPENGL_API void WINAPI glColor3d( GLdouble red, GLdouble green, GLdouble blue )
{
	D3D_SetColor( red, green, blue, 1.0 );
}
OPENGL_API void WINAPI glColor3dv( const GLdouble *v )
{
	D3D_SetColor( v[0], v[1], v[2], 1.0 );
}
OPENGL_API void WINAPI glColor3f( GLfloat red, GLfloat green, GLfloat blue )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_COLOR4F; e.f[0] = red; e.f[1] = green; e.f[2] = blue; e.f[3] = 1.0f;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3D_SetColor( red, green, blue, 1.0f );
}
OPENGL_API void WINAPI glColor3fv( const GLfloat *v )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_COLOR4F; e.f[0] = v[0]; e.f[1] = v[1]; e.f[2] = v[2]; e.f[3] = 1.0f;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3D_SetColor( v[0], v[1], v[2], 1.0f );
}
OPENGL_API void WINAPI glColor3i( GLint red, GLint green, GLint blue )
{
	D3D_SetColor( red, green, blue );
}
OPENGL_API void WINAPI glColor3iv( const GLint *v )
{
	D3D_SetColor( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glColor3s( GLshort red, GLshort green, GLshort blue )
{
	D3D_SetColor( red, green, blue );
}
OPENGL_API void WINAPI glColor3sv( const GLshort *v )
{
	D3D_SetColor( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glColor3ub( GLubyte red, GLubyte green, GLubyte blue )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_COLOR4F; e.f[0] = red/255.0f; e.f[1] = green/255.0f; e.f[2] = blue/255.0f; e.f[3] = 1.0f;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3D_SetColor( red, green, blue, 0xFF );
}
OPENGL_API void WINAPI glColor3ubv( const GLubyte *v )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_COLOR4F; e.f[0] = v[0]/255.0f; e.f[1] = v[1]/255.0f; e.f[2] = v[2]/255.0f; e.f[3] = 1.0f;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3D_SetColor( v[0], v[1], v[2], 0xFF );
}
OPENGL_API void WINAPI glColor3ui( GLuint red, GLuint green, GLuint blue )
{
	D3D_SetColor( red, green, blue );
}
OPENGL_API void WINAPI glColor3uiv( const GLuint *v )
{
	D3D_SetColor( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glColor3us( GLushort red, GLushort green, GLushort blue )
{
	D3D_SetColor( red, green, blue );
}
OPENGL_API void WINAPI glColor3usv( const GLushort *v )
{
	D3D_SetColor( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glColor4b( GLbyte red, GLbyte green, GLbyte blue, GLbyte alpha )
{
	D3D_SetColor( red, green, blue, alpha );
}
OPENGL_API void WINAPI glColor4bv( const GLbyte *v )
{
	D3D_SetColor( v[0], v[1], v[2], v[3] );
}
OPENGL_API void WINAPI glColor4d( GLdouble red, GLdouble green, GLdouble blue, GLdouble alpha )
{
	D3D_SetColor( red, green, blue, alpha );
}
OPENGL_API void WINAPI glColor4dv( const GLdouble *v )
{
	D3D_SetColor( v[0], v[1], v[2], v[3] );
}
OPENGL_API void WINAPI glColor4f( GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_COLOR4F; e.f[0] = red; e.f[1] = green; e.f[2] = blue; e.f[3] = alpha;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3D_SetColor( red, green, blue, alpha );
}
OPENGL_API void WINAPI glColor4fv( const GLfloat *v )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_COLOR4F; e.f[0] = v[0]; e.f[1] = v[1]; e.f[2] = v[2]; e.f[3] = v[3];
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3D_SetColor( v[0], v[1], v[2], v[3] );
}
OPENGL_API void WINAPI glColor4i( GLint red, GLint green, GLint blue, GLint alpha )
{
	D3D_SetColor( red, green, blue, alpha );
}
OPENGL_API void WINAPI glColor4iv( const GLint *v )
{
	D3D_SetColor( v[0], v[1], v[2], v[3] );
}
OPENGL_API void WINAPI glColor4s( GLshort red, GLshort green, GLshort blue, GLshort alpha )
{
	D3D_SetColor( red, green, blue, alpha );
}
OPENGL_API void WINAPI glColor4sv( const GLshort *v )
{
	D3D_SetColor( v[0], v[1], v[2], v[3] );
}
OPENGL_API void WINAPI glColor4ub( GLubyte red, GLubyte green, GLubyte blue, GLubyte alpha )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_COLOR4F; e.f[0] = red/255.0f; e.f[1] = green/255.0f; e.f[2] = blue/255.0f; e.f[3] = alpha/255.0f;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3D_SetColor( red, green, blue, alpha );
}
OPENGL_API void WINAPI glColor4ubv( const GLubyte *v )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_COLOR4F; e.f[0] = v[0]/255.0f; e.f[1] = v[1]/255.0f; e.f[2] = v[2]/255.0f; e.f[3] = v[3]/255.0f;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3D_SetColor( v[0], v[1], v[2], v[3] );
}
OPENGL_API void WINAPI glColor4ui( GLuint red, GLuint green, GLuint blue, GLuint alpha )
{
	D3D_SetColor( red, green, blue, alpha );
}
OPENGL_API void WINAPI glColor4uiv( const GLuint *v )
{
	D3D_SetColor( v[0], v[1], v[2], v[3] );
}
OPENGL_API void WINAPI glColor4us( GLushort red, GLushort green, GLushort blue, GLushort alpha )
{
	D3D_SetColor( red, green, blue, alpha );
}
OPENGL_API void WINAPI glColor4usv( const GLushort *v )
{
	D3D_SetColor( v[0], v[1], v[2], v[3] );
}
OPENGL_API void WINAPI glSecondaryColor3b( GLbyte red, GLbyte green, GLbyte blue )
{
	D3D_SetColor2( red, green, blue );
}
OPENGL_API void WINAPI glSecondaryColor3bv( const GLbyte *v )
{
	D3D_SetColor2( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glSecondaryColor3d( GLdouble red, GLdouble green, GLdouble blue )
{
	D3D_SetColor2( red, green, blue );
}
OPENGL_API void WINAPI glSecondaryColor3dv( const GLdouble *v )
{
	D3D_SetColor2( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glSecondaryColor3f( GLfloat red, GLfloat green, GLfloat blue )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_SECONDARY_COLOR3F; e.f[0] = red; e.f[1] = green; e.f[2] = blue;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3D_SetColor2( red, green, blue );
}
OPENGL_API void WINAPI glSecondaryColor3fv( const GLfloat *v )
{
	D3D_SetColor2( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glSecondaryColor3i( GLint red, GLint green, GLint blue )
{
	D3D_SetColor2( red, green, blue );
}
OPENGL_API void WINAPI glSecondaryColor3iv( const GLint *v )
{
	D3D_SetColor2( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glSecondaryColor3s( GLshort red, GLshort green, GLshort blue )
{
	D3D_SetColor2( red, green, blue );
}
OPENGL_API void WINAPI glSecondaryColor3sv( const GLshort *v )
{
	D3D_SetColor2( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glSecondaryColor3ub( GLubyte red, GLubyte green, GLubyte blue )
{
	D3D_SetColor2( red, green, blue );
}
OPENGL_API void WINAPI glSecondaryColor3ubv( const GLubyte *v )
{
	D3D_SetColor2( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glSecondaryColor3ui( GLuint red, GLuint green, GLuint blue )
{
	D3D_SetColor2( red, green, blue );
}
OPENGL_API void WINAPI glSecondaryColor3uiv( const GLuint *v )
{
	D3D_SetColor2( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glSecondaryColor3us( GLushort red, GLushort green, GLushort blue )
{
	D3D_SetColor2( red, green, blue );
}
OPENGL_API void WINAPI glSecondaryColor3usv( const GLushort *v )
{
	D3D_SetColor2( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glNormal3b( GLbyte nx, GLbyte ny, GLbyte nz )
{
	D3D_SetNormal( nx, ny, nz );
}
OPENGL_API void WINAPI glNormal3bv( const GLbyte *v )
{
	D3D_SetNormal( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glNormal3d( GLdouble nx, GLdouble ny, GLdouble nz )
{
	D3D_SetNormal( nx, ny, nz );
}
OPENGL_API void WINAPI glNormal3dv( const GLdouble *v )
{
	D3D_SetNormal( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glNormal3f( GLfloat nx, GLfloat ny, GLfloat nz )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_NORMAL3F; e.f[0] = nx; e.f[1] = ny; e.f[2] = nz;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3D_SetNormal( nx, ny, nz );
}
OPENGL_API void WINAPI glNormal3fv( const GLfloat *v )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_NORMAL3F; e.f[0] = v[0]; e.f[1] = v[1]; e.f[2] = v[2];
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3D_SetNormal( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glNormal3i( GLint nx, GLint ny, GLint nz )
{
	D3D_SetNormal( nx, ny, nz );
}
OPENGL_API void WINAPI glNormal3iv( const GLint *v )
{
	D3D_SetNormal( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glNormal3s( GLshort nx, GLshort ny, GLshort nz )
{
	D3D_SetNormal( nx, ny, nz );
}
OPENGL_API void WINAPI glNormal3sv( const GLshort *v )
{
	D3D_SetNormal( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glTexCoord1d( GLdouble s )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, s, 0.0, 0.0, 1.0 );
}
OPENGL_API void WINAPI glTexCoord1dv( const GLdouble *v )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, v[0], 0.0, 0.0, 1.0 );
}
OPENGL_API void WINAPI glTexCoord1f( GLfloat s )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, s, 0.0f, 0.0f, 1.0f );
}
OPENGL_API void WINAPI glTexCoord1fv( const GLfloat *v )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, v[0], 0.0f, 0.0f, 1.0f );
}
OPENGL_API void WINAPI glTexCoord1i( GLint s )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, s, 0, 0, 1 );
}
OPENGL_API void WINAPI glTexCoord1iv( const GLint *v )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, v[0], 0, 0, 1 );
}
OPENGL_API void WINAPI glTexCoord1s( GLshort s )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, s, (GLshort)0, (GLshort)0, (GLshort)1 );
}
OPENGL_API void WINAPI glTexCoord1sv( const GLshort *v )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, v[0], (GLshort)0, (GLshort)0, (GLshort)1 );
}
OPENGL_API void WINAPI glTexCoord2d( GLdouble s, GLdouble t )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, s, t, 0.0, 1.0 );
}
OPENGL_API void WINAPI glTexCoord2dv( const GLdouble *v )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, v[0], v[1], 0.0, 1.0 );
}
OPENGL_API void WINAPI glTexCoord2f( GLfloat s, GLfloat t )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_TEXCOORD4F; e.f[0] = s; e.f[1] = t; e.f[2] = 0.0f; e.f[3] = 1.0f;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3D_SetTexCoord( GL_TEXTURE0_ARB, s, t, 0.0f, 1.0f );
}
OPENGL_API void WINAPI glTexCoord2fv( const GLfloat *v )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_TEXCOORD4F; e.f[0] = v[0]; e.f[1] = v[1]; e.f[2] = 0.0f; e.f[3] = 1.0f;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3D_SetTexCoord( GL_TEXTURE0_ARB, v[0], v[1], 0.0f, 1.0f );
}
OPENGL_API void WINAPI glTexCoord2i( GLint s, GLint t )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, s, t, 0, 1 );
}
OPENGL_API void WINAPI glTexCoord2iv( const GLint *v )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, v[0], v[1], 0, 1 );
}
OPENGL_API void WINAPI glTexCoord2s( GLshort s, GLshort t )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, s, t, (GLshort)0, (GLshort)1 );
}
OPENGL_API void WINAPI glTexCoord2sv( const GLshort *v )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, v[0], v[1], (GLshort)0, (GLshort)1 );
}
OPENGL_API void WINAPI glTexCoord3d( GLdouble s, GLdouble t, GLdouble r )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, s, t, r, 1.0 );
}
OPENGL_API void WINAPI glTexCoord3dv( const GLdouble *v )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, v[0], v[1], v[2], 1.0 );
}
OPENGL_API void WINAPI glTexCoord3f( GLfloat s, GLfloat t, GLfloat r )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, s, t, r, 1.0f );
}
OPENGL_API void WINAPI glTexCoord3fv( const GLfloat *v )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, v[0], v[1], v[2], 1.0f );
}
OPENGL_API void WINAPI glTexCoord3i( GLint s, GLint t, GLint r )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, s, t, r, 1 );
}
OPENGL_API void WINAPI glTexCoord3iv( const GLint *v )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, v[0], v[1], v[2], 1 );
}
OPENGL_API void WINAPI glTexCoord3s( GLshort s, GLshort t, GLshort r )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, s, t, r, (GLshort)1 );
}
OPENGL_API void WINAPI glTexCoord3sv( const GLshort *v )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, v[0], v[1], v[2], (GLshort)1 );
}
OPENGL_API void WINAPI glTexCoord4d( GLdouble s, GLdouble t, GLdouble r, GLdouble q )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, s, t, r, q );
}
OPENGL_API void WINAPI glTexCoord4dv( const GLdouble *v )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, v[0], v[1], v[2], v[3] );
}
OPENGL_API void WINAPI glTexCoord4f( GLfloat s, GLfloat t, GLfloat r, GLfloat q )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_TEXCOORD4F; e.f[0] = s; e.f[1] = t; e.f[2] = r; e.f[3] = q;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3D_SetTexCoord( GL_TEXTURE0_ARB, s, t, r, q );
}
OPENGL_API void WINAPI glTexCoord4fv( const GLfloat *v )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, v[0], v[1], v[2], v[3] );
}
OPENGL_API void WINAPI glTexCoord4i( GLint s, GLint t, GLint r, GLint q )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, s, t, r, q );
}
OPENGL_API void WINAPI glTexCoord4iv( const GLint *v )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, v[0], v[1], v[2], v[3] );
}
OPENGL_API void WINAPI glTexCoord4s( GLshort s, GLshort t, GLshort r, GLshort q )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, s, t, r, q );
}
OPENGL_API void WINAPI glTexCoord4sv( const GLshort *v )
{
	D3D_SetTexCoord( GL_TEXTURE0_ARB, v[0], v[1], v[2], v[3] );
}
OPENGL_API void WINAPI glEdgeFlag( GLboolean )
{
	logPrintf( "WARNING: glEdgeFlag is not implemented\n" );
}
OPENGL_API void WINAPI glEdgeFlagv( const GLboolean* )
{
	logPrintf( "WARNING: glEdgeFlagv is not implemented\n" );
}
OPENGL_API void WINAPI glIndexd( GLdouble )
{
	logPrintf( "WARNING: glIndexd is not implemented\n" );
}
OPENGL_API void WINAPI glIndexdv( const GLdouble* )
{
	logPrintf( "WARNING: glIndexdv is not implemented\n" );
}
OPENGL_API void WINAPI glIndexf( GLfloat )
{
	logPrintf( "WARNING: glIndexf is not implemented\n" );
}
OPENGL_API void WINAPI glIndexfv( const GLfloat* )
{
	logPrintf( "WARNING: glIndexfv is not implemented\n" );
}
OPENGL_API void WINAPI glIndexi( GLint )
{
	logPrintf( "WARNING: glIndexi is not implemented\n" );
}
OPENGL_API void WINAPI glIndexiv( const GLint* )
{
	logPrintf( "WARNING: glIndexiv is not implemented\n" );
}
OPENGL_API void WINAPI glIndexs( GLshort )
{
	logPrintf( "WARNING: glIndexs is not implemented\n" );
}
OPENGL_API void WINAPI glIndexsv( const GLshort* )
{
	logPrintf( "WARNING: glIndexsv is not implemented\n" );
}
OPENGL_API void WINAPI glIndexub( GLubyte )
{
	logPrintf( "WARNING: glIndexub is not implemented\n" );
}
OPENGL_API void WINAPI glIndexubv( const GLubyte* )
{
	logPrintf( "WARNING: glIndexubv is not implemented\n" );
}
OPENGL_API void WINAPI glMultiTexCoord1s( GLenum target, GLshort s )
{
	D3D_SetTexCoord( target, s, (GLshort)0, (GLshort)0, (GLshort)1 );
}
OPENGL_API void WINAPI glMultiTexCoord1i( GLenum target, GLint s )
{
	D3D_SetTexCoord( target, s, 0, 0, 1 );
}
OPENGL_API void WINAPI glMultiTexCoord1f( GLenum target, GLfloat s )
{
	D3D_SetTexCoord( target, s, 0.0f, 0.0f, 1.0f );
}
OPENGL_API void WINAPI glMultiTexCoord1d( GLenum target, GLdouble s )
{
	D3D_SetTexCoord( target, s, 0.0, 0.0, 1.0 );
}
OPENGL_API void WINAPI glMultiTexCoord2s( GLenum target, GLshort s, GLshort t )
{
	D3D_SetTexCoord( target, s, t, (GLshort)0, (GLshort)1 );
}
OPENGL_API void WINAPI glMultiTexCoord2i( GLenum target, GLint s, GLint t )
{
	D3D_SetTexCoord( target, s, t, 0, 1 );
}
OPENGL_API void WINAPI glMultiTexCoord2f( GLenum target, GLfloat s, GLfloat t )
{
	D3D_SetTexCoord( target, s, t, 0.0f, 1.0f );
}
OPENGL_API void WINAPI glMultiTexCoord2d( GLenum target, GLdouble s, GLdouble t )
{
	D3D_SetTexCoord( target, s, t, 0.0, 1.0 );
}
OPENGL_API void WINAPI glMultiTexCoord3s( GLenum target, GLshort s, GLshort t, GLshort r )
{
	D3D_SetTexCoord( target, s, t, r, (GLshort)1 );
}
OPENGL_API void WINAPI glMultiTexCoord3i( GLenum target, GLint s, GLint t, GLint r )
{
	D3D_SetTexCoord( target, s, t, r, 1 );
}
OPENGL_API void WINAPI glMultiTexCoord3f( GLenum target, GLfloat s, GLfloat t, GLfloat r )
{
	D3D_SetTexCoord( target, s, t, r, 1.0f );
}
OPENGL_API void WINAPI glMultiTexCoord3d( GLenum target, GLdouble s, GLdouble t, GLdouble r )
{
	D3D_SetTexCoord( target, s, t, r, 1.0 );
}
OPENGL_API void WINAPI glMultiTexCoord4s( GLenum target, GLshort s, GLshort t, GLshort r, GLshort q )
{
	D3D_SetTexCoord( target, s, t, r, q );
}
OPENGL_API void WINAPI glMultiTexCoord4i( GLenum target, GLint s, GLint t, GLint r, GLint q )
{
	D3D_SetTexCoord( target, s, t, r, q );
}
OPENGL_API void WINAPI glMultiTexCoord4f( GLenum target, GLfloat s, GLfloat t, GLfloat r, GLfloat q )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_MULTITEXCOORD4F; e.e[0] = target; e.f[1] = s; e.f[2] = t; e.f[3] = r; e.f[4] = q;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3D_SetTexCoord( target, s, t, r, q );
}
OPENGL_API void WINAPI glMultiTexCoord4d( GLenum target, GLdouble s, GLdouble t, GLdouble r, GLdouble q )
{
	D3D_SetTexCoord( target, s, t, r, q );
}
OPENGL_API void WINAPI glMultiTexCoord1sv( GLenum target, const GLshort *v )
{
	D3D_SetTexCoord( target, v[0], (GLshort)0, (GLshort)0, (GLshort)1 );
}
OPENGL_API void WINAPI glMultiTexCoord1iv( GLenum target, const GLint *v )
{
	D3D_SetTexCoord( target, v[0], 0, 0, 1 );
}
OPENGL_API void WINAPI glMultiTexCoord1fv( GLenum target, const GLfloat *v )
{
	D3D_SetTexCoord( target, v[0], 0.0f, 0.0f, 1.0f );
}
OPENGL_API void WINAPI glMultiTexCoord1dv( GLenum target, const GLdouble *v )
{
	D3D_SetTexCoord( target, v[0], 0.0, 0.0, 1.0 );
}
OPENGL_API void WINAPI glMultiTexCoord2sv( GLenum target, const GLshort *v )
{
	D3D_SetTexCoord( target, v[0], v[1], (GLshort)0, (GLshort)1 );
}
OPENGL_API void WINAPI glMultiTexCoord2iv( GLenum target, const GLint *v )
{
	D3D_SetTexCoord( target, v[0], v[1], 0, 1 );
}
OPENGL_API void WINAPI glMultiTexCoord2fv( GLenum target, const GLfloat *v )
{
	D3D_SetTexCoord( target, v[0], v[1], 0.0f, 1.0f );
}
OPENGL_API void WINAPI glMultiTexCoord2dv( GLenum target, const GLdouble *v )
{
	D3D_SetTexCoord( target, v[0], v[1], 0.0, 1.0 );
}
OPENGL_API void WINAPI glMultiTexCoord3sv( GLenum target, const GLshort *v )
{
	D3D_SetTexCoord( target, v[0], v[1], v[2], (GLshort)1 );
}
OPENGL_API void WINAPI glMultiTexCoord3iv( GLenum target, const GLint *v )
{
	D3D_SetTexCoord( target, v[0], v[1], v[2], 1 );
}
OPENGL_API void WINAPI glMultiTexCoord3fv( GLenum target, const GLfloat *v )
{
	D3D_SetTexCoord( target, v[0], v[1], v[2], 1.0f );
}
OPENGL_API void WINAPI glMultiTexCoord3dv( GLenum target, const GLdouble *v )
{
	D3D_SetTexCoord( target, v[0], v[1], v[2], 1.0 );
}
OPENGL_API void WINAPI glMultiTexCoord4sv( GLenum target, const GLshort *v )
{
	D3D_SetTexCoord( target, v[0], v[1], v[3], v[4] );
}
OPENGL_API void WINAPI glMultiTexCoord4iv( GLenum target, const GLint *v )
{
	D3D_SetTexCoord( target, v[0], v[1], v[3], v[4] );
}
OPENGL_API void WINAPI glMultiTexCoord4fv( GLenum target, const GLfloat *v )
{
	D3D_SetTexCoord( target, v[0], v[1], v[3], v[4] );
}
OPENGL_API void WINAPI glMultiTexCoord4dv( GLenum target, const GLdouble *v )
{
	D3D_SetTexCoord( target, v[0], v[1], v[3], v[4] );
}
OPENGL_API void WINAPI glMTexCoord2f( GLenum target, GLfloat s, GLfloat t )
{
	D3D_SetTexCoord( target + GL_TEXTURE0_ARB - GL_TEXTURE0_SGIS, s, t, 0.0f, 1.0f );
}
OPENGL_API void WINAPI glMTexCoord2fv( GLenum target, const GLfloat *v )
{
	D3D_SetTexCoord( target + GL_TEXTURE0_ARB - GL_TEXTURE0_SGIS, v[0], v[1], 0.0f, 1.0f );
}
OPENGL_API void WINAPI glFogCoordd( GLdouble coord )
{
	D3D_SetFogCoord( (FLOAT)coord );
}
OPENGL_API void WINAPI glFogCoordf( GLfloat coord )
{
	D3D_SetFogCoord( coord );
}
OPENGL_API void WINAPI glFogCoorddv( GLdouble *coord )
{
	D3D_SetFogCoord( (FLOAT)( *coord ) );
}
OPENGL_API void WINAPI glFogCoordfv( GLfloat *coord )
{
	D3D_SetFogCoord( *coord );
}

//=========================================
// Vertex* functions fill the immediate 
// buffer collecting all other current state
// values
//=========================================
template<typename T> inline void D3D_AddVertex( T x, T y, T z, T w )
{
	assert( D3DGlobal.pIMBuffer != NULL );
	D3DGlobal.pIMBuffer->AddVertex( (FLOAT)x, (FLOAT)y, (FLOAT)z, (FLOAT)w );
}
template<typename T> inline void D3D_AddVertex( T x, T y, T z )
{
	assert( D3DGlobal.pIMBuffer != NULL );
	D3DGlobal.pIMBuffer->AddVertex( (FLOAT)x, (FLOAT)y, (FLOAT)z );
}

OPENGL_API void WINAPI glVertex2d( GLdouble x, GLdouble y )
{
	D3D_AddVertex( x, y, 0.0 );
}
OPENGL_API void WINAPI glVertex2dv( const GLdouble *v )
{
	D3D_AddVertex( v[0], v[1], 0.0 );
}
OPENGL_API void WINAPI glVertex2f( GLfloat x, GLfloat y )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_VERTEX2F; e.f[0] = x; e.f[1] = y;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3D_AddVertex( x, y, 0.0f );
}
OPENGL_API void WINAPI glVertex2fv( const GLfloat *v )
{
	D3D_AddVertex( v[0], v[1], 0.0f );
}
OPENGL_API void WINAPI glVertex2i( GLint x, GLint y )
{
	D3D_AddVertex( x, y, 0 );
}
OPENGL_API void WINAPI glVertex2iv( const GLint *v )
{
	D3D_AddVertex( v[0], v[1], 0 );
}
OPENGL_API void WINAPI glVertex2s( GLshort x, GLshort y )
{
	D3D_AddVertex( x, y, (GLshort)0 );
}
OPENGL_API void WINAPI glVertex2sv( const GLshort *v )
{
	D3D_AddVertex( v[0], v[1], (GLshort)0 );
}
OPENGL_API void WINAPI glVertex3d( GLdouble x, GLdouble y, GLdouble z )
{
	D3D_AddVertex( x, y, z );
}
OPENGL_API void WINAPI glVertex3dv( const GLdouble *v )
{
	D3D_AddVertex( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glVertex3f( GLfloat x, GLfloat y, GLfloat z )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_VERTEX3F; e.f[0] = x; e.f[1] = y; e.f[2] = z;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3D_AddVertex( x, y, z );
}
OPENGL_API void WINAPI glVertex3fv( const GLfloat *v )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_VERTEX3F; e.f[0] = v[0]; e.f[1] = v[1]; e.f[2] = v[2];
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3D_AddVertex( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glVertex3i( GLint x, GLint y, GLint z )
{
	D3D_AddVertex( x, y, z );
}
OPENGL_API void WINAPI glVertex3iv( const GLint *v )
{
	D3D_AddVertex( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glVertex3s( GLshort x, GLshort y, GLshort z )
{
	D3D_AddVertex( x, y, z );
}
OPENGL_API void WINAPI glVertex3sv( const GLshort *v )
{
	D3D_AddVertex( v[0], v[1], v[2] );
}
OPENGL_API void WINAPI glVertex4d( GLdouble x, GLdouble y, GLdouble z, GLdouble w )
{
	D3D_AddVertex( x, y, z, w );
}
OPENGL_API void WINAPI glVertex4dv( const GLdouble *v )
{
	D3D_AddVertex( v[0], v[1], v[2], v[3] );
}
OPENGL_API void WINAPI glVertex4f( GLfloat x, GLfloat y, GLfloat z, GLfloat w )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_VERTEX4F; e.f[0] = x; e.f[1] = y; e.f[2] = z; e.f[3] = w;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3D_AddVertex( x, y, z, w );
}
OPENGL_API void WINAPI glVertex4fv( const GLfloat *v )
{
	D3D_AddVertex( v[0], v[1], v[2], v[3] );
}
OPENGL_API void WINAPI glVertex4i( GLint x, GLint y, GLint z, GLint w )
{
	D3D_AddVertex( x, y, z, w );
}
OPENGL_API void WINAPI glVertex4iv( const GLint *v )
{
	D3D_AddVertex( v[0], v[1], v[2], v[3] );
}
OPENGL_API void WINAPI glVertex4s( GLshort x, GLshort y, GLshort z, GLshort w )
{
	D3D_AddVertex( x, y, z, w );
}
OPENGL_API void WINAPI glVertex4sv( const GLshort *v )
{
	D3D_AddVertex( v[0], v[1], v[2], v[3] );
}

//=========================================
// Begin/End pair
//=========================================
OPENGL_API void WINAPI glBegin( GLenum mode )
{
	tracePrintf("glBegin(0x%x)\n", mode);
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_BEGIN; e.e[0] = mode;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3DState_Check( );
	D3DState_AssureBeginScene( );
	assert( D3DGlobal.pIMBuffer != NULL );
	D3DGlobal.pIMBuffer->Begin( mode );
}

OPENGL_API void WINAPI glEnd( )
{
	tracePrintf("glEnd()\n");
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_END;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	assert( D3DGlobal.pIMBuffer != NULL );
	LARGE_INTEGER t0, t1;
	QueryPerformanceCounter(&t0);
	D3DGlobal.pIMBuffer->End( );
	QueryPerformanceCounter(&t1);
	extern long long g_qglIMTicks;
	extern int g_qglIMDraws;
	g_qglIMTicks += t1.QuadPart - t0.QuadPart;
	++g_qglIMDraws;
}

//=========================================
// Rect specification
//=========================================
template<typename T> inline void D3D_Rect( T x1, T y1, T x2, T y2 )
{
	D3DState_Check( );
	D3DState_AssureBeginScene( );
	assert( D3DGlobal.pIMBuffer != NULL );
	D3DGlobal.pIMBuffer->Begin( GL_POLYGON );
		D3D_AddVertex( x1, y1, ( T )0 );
		D3D_AddVertex( x2, y1, ( T )0 );
		D3D_AddVertex( x2, y2, ( T )0 );
		D3D_AddVertex( x1, y2, ( T )0 );
	D3DGlobal.pIMBuffer->End( );
}

OPENGL_API void WINAPI glRectd( GLdouble x1, GLdouble y1, GLdouble x2, GLdouble y2 )
{
	D3D_Rect( x1, y1, x2, y2 );
}
OPENGL_API void WINAPI glRectdv( const GLdouble *v1, const GLdouble *v2 )
{
	D3D_Rect( v1[0], v1[1], v2[0], v2[1] );
}
OPENGL_API void WINAPI glRectf( GLfloat x1, GLfloat y1, GLfloat x2, GLfloat y2 )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_RECTF; e.f[0] = x1; e.f[1] = y1; e.f[2] = x2; e.f[3] = y2;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3D_Rect( x1, y1, x2, y2 );
}
OPENGL_API void WINAPI glRectfv( const GLfloat *v1, const GLfloat *v2 )
{
	D3D_Rect( v1[0], v1[1], v2[0], v2[1] );
}
OPENGL_API void WINAPI glRecti( GLint x1, GLint y1, GLint x2, GLint y2 )
{
	D3D_Rect( x1, y1, x2, y2 );
}
OPENGL_API void WINAPI glRectiv( const GLint *v1, const GLint *v2 )
{
	D3D_Rect( v1[0], v1[1], v2[0], v2[1] );
}
OPENGL_API void WINAPI glRects( GLshort x1, GLshort y1, GLshort x2, GLshort y2 )
{
	D3D_Rect( x1, y1, x2, y2 );
}
OPENGL_API void WINAPI glRectsv( const GLshort *v1, const GLshort *v2 )
{
	D3D_Rect( v1[0], v1[1], v2[0], v2[1] );
}
