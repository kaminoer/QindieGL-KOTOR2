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
#include "d3d_lists.hpp"

//==================================================================================
// Misc functions
//==================================================================================

static bool D3DAccum_EnsureBuffer();

OPENGL_API void WINAPI glClear( GLbitfield mask )
{
	tracePrintf("glClear(mask=0x%x)\n", mask);
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_CLEAR; e.bits = mask;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	if (!D3DGlobal.initialized) {
		D3DGlobal.lastError = E_FAIL;
		return;
	}
	DWORD clearMask = 0;
	if (mask & GL_COLOR_BUFFER_BIT) clearMask |= D3DCLEAR_TARGET;
	if (mask & GL_DEPTH_BUFFER_BIT) clearMask |= D3DCLEAR_ZBUFFER;
	if (mask & GL_STENCIL_BUFFER_BIT) clearMask |= D3DCLEAR_STENCIL;

	HRESULT hr = D3DGlobal.pDevice->Clear( 0, nullptr, clearMask & ~(D3DGlobal.ignoreClearMask), D3DState.ColorBufferState.clearColor, D3DState.DepthBufferState.clearDepth, D3DState.StencilBufferState.clearStencil );
	if (FAILED(hr)) D3DGlobal.lastError = hr;

	if (mask & GL_ACCUM_BUFFER_BIT) {
		if (D3DAccum_EnsureBuffer()) {
			int total = D3DGlobal.accumBuffer.width * D3DGlobal.accumBuffer.height;
			GLfloat *buf = D3DGlobal.accumBuffer.buffer;
			for (int i = 0; i < total; ++i) {
				buf[i * 4 + 0] = D3DGlobal.accumBuffer.clearColor[0];
				buf[i * 4 + 1] = D3DGlobal.accumBuffer.clearColor[1];
				buf[i * 4 + 2] = D3DGlobal.accumBuffer.clearColor[2];
				buf[i * 4 + 3] = D3DGlobal.accumBuffer.clearColor[3];
			}
		}
	}
}
OPENGL_API void WINAPI glClearColor( GLclampf red, GLclampf green, GLclampf blue, GLclampf alpha )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_CLEAR_COLOR; e.f[0] = red; e.f[1] = green; e.f[2] = blue; e.f[3] = alpha;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	DWORD da = (DWORD)(alpha * 255);
	DWORD dr = (DWORD)(red * 255);
	DWORD dg = (DWORD)(green * 255);
	DWORD db = (DWORD)(blue * 255);
	D3DState.ColorBufferState.clearColor = D3DCOLOR_ARGB( da, dr, dg, db );
}
OPENGL_API void WINAPI glClearDepth( GLclampd depth )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_CLEAR_DEPTH; e.f[0] = (float)depth;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3DState.DepthBufferState.clearDepth = (float)depth;
}
OPENGL_API void WINAPI glClearStencil( GLint s )
{
	tracePrintf("glClearStencil(%d)\n", s);
	D3DState.StencilBufferState.clearStencil = s;
}
OPENGL_API void WINAPI glClearIndex( GLfloat )
{
	// d3d doesn't support color index mode
}
OPENGL_API void WINAPI glClearAccum( GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha )
{
	D3DGlobal.accumBuffer.clearColor[0] = red;
	D3DGlobal.accumBuffer.clearColor[1] = green;
	D3DGlobal.accumBuffer.clearColor[2] = blue;
	D3DGlobal.accumBuffer.clearColor[3] = alpha;
}
OPENGL_API void WINAPI glColorMask( GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha )
{
	tracePrintf("glColorMask(%d, %d, %d, %d)\n", red, green, blue, alpha);
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_COLOR_MASK; e.i[0] = red; e.i[1] = green; e.i[2] = blue; e.i[3] = alpha;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	DWORD mask = 0;
	if (red) mask |= D3DCOLORWRITEENABLE_RED;
	if (green) mask |= D3DCOLORWRITEENABLE_GREEN;
	if (blue) mask |= D3DCOLORWRITEENABLE_BLUE;
	if (alpha) mask |= D3DCOLORWRITEENABLE_ALPHA;
	if (mask != D3DState.ColorBufferState.colorWriteMask) {
		D3DState.ColorBufferState.colorWriteMask = mask;
		D3DState_SetRenderState( D3DRS_COLORWRITEENABLE, mask );
	}
}
OPENGL_API void WINAPI glCullFace( GLenum mode )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_CULL_FACE; e.e[0] = mode;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	if (D3DState.PolygonState.cullMode != mode) {
		D3DState.PolygonState.cullMode = mode;
		D3DState_SetCullMode();
	}
}
OPENGL_API void WINAPI glFrontFace( GLenum mode )
{
	tracePrintf("glFrontFace(0x%x)\n", mode);
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_FRONT_FACE; e.e[0] = mode;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	if (D3DState.PolygonState.frontFace != mode) {
		D3DState.PolygonState.frontFace = mode;
		D3DState_SetCullMode();
	}
}
OPENGL_API void WINAPI glDepthFunc( GLenum func )
{
	tracePrintf("glDepthFunc(func=0x%x)\n", func);
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_DEPTH_FUNC; e.e[0] = func;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	DWORD dfunc = UTIL_GLtoD3DCmpFunc(func);
	if (dfunc != D3DState.DepthBufferState.depthTestFunc) {
		D3DState.DepthBufferState.depthTestFunc = dfunc;
		D3DState_SetRenderState( D3DRS_ZFUNC, dfunc );
	}
}
OPENGL_API void WINAPI glDepthMask( GLboolean flag )
{
	tracePrintf("glDepthMask(%d)\n", flag);
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_DEPTH_MASK; e.i[0] = flag;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	if (D3DState.DepthBufferState.depthWriteMask != flag) {
		D3DState.DepthBufferState.depthWriteMask = flag;
		D3DState_SetRenderState( D3DRS_ZWRITEENABLE, flag );
	}
}
OPENGL_API void WINAPI glDepthRange( GLclampd zNear, GLclampd zFar )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_DEPTH_RANGE; e.f[0] = (float)zNear; e.f[1] = (float)zFar;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3DState.viewport.MinZ = (float)zNear;
	D3DState.viewport.MaxZ = (float)zFar;
	if (!D3DGlobal.initialized) {
		D3DGlobal.lastError = E_FAIL;
		return;
	}
	HRESULT hr = D3DGlobal.pDevice->SetViewport(&D3DState.viewport);
	if (FAILED(hr)) D3DGlobal.lastError = hr;
}
OPENGL_API void WINAPI glIndexMask( GLuint )
{
	// d3d doesn't support color index mode
}
OPENGL_API void WINAPI glDrawBuffer( GLenum mode )
{
	tracePrintf("glDrawBuffer(0x%x)\n", mode);
	// d3d doesn't like us messing with the front buffer, so here
	// we just silently ignore requests to change the draw buffer
}
OPENGL_API void WINAPI glReadBuffer( GLenum mode )
{
	tracePrintf("glReadBuffer(0x%x)\n", mode);
	// d3d doesn't like us messing with the front buffer, so here
	// we just silently ignore requests to change the draw buffer
}
OPENGL_API void WINAPI glPolygonMode( GLenum face, GLenum mode )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_POLYGON_MODE; e.e[0] = face; e.e[1] = mode;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}

	const DWORD dmode = mode + 1 - GL_POINT;

	switch (face) {
	case GL_FRONT:
		D3DState.PolygonState.fillModeFront = dmode;
		break;
	case GL_BACK:
		D3DState.PolygonState.fillModeBack = dmode;
		break;
	case GL_FRONT_AND_BACK:
		D3DState.PolygonState.fillModeFront = dmode;
		D3DState.PolygonState.fillModeBack = dmode;
		break;
	default:
		D3DGlobal.lastError = E_INVALIDARG;
		return;
	}

	// D3D9 only supports a single fill mode. Use front face mode as the active mode.
	// When front and back differ, the front face mode takes priority.
	DWORD activeMode = D3DState.PolygonState.fillModeFront;
	if (D3DState.PolygonState.fillMode != activeMode) {
		D3DState.PolygonState.fillMode = activeMode;
		D3DState_SetRenderState( D3DRS_FILLMODE, activeMode );
	}
}
OPENGL_API void WINAPI glPolygonOffset( GLfloat factor, GLfloat units )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_POLYGON_OFFSET; e.f[0] = factor; e.f[1] = units;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3DState.PolygonState.depthBiasFactor = -factor * 0.0025f;
	D3DState.PolygonState.depthBiasUnits = units * 0.000125f;
	D3DState_SetDepthBias();
}
OPENGL_API void WINAPI glPolygonStipple( const GLubyte* )
{
	static bool warningPrinted = false;
	if (!warningPrinted) {
		warningPrinted = true;
		logPrintf("WARNING: glPolygonStipple is not supported\n");
	}
}
OPENGL_API void WINAPI glGetPolygonStipple( GLubyte* )
{
	static bool warningPrinted = false;
	if (!warningPrinted) {
		warningPrinted = true;
		logPrintf("WARNING: glGetPolygonStipple is not supported\n");
	}
}
OPENGL_API void WINAPI glLineStipple( GLint, GLushort )
{
	static bool warningPrinted = false;
	if (!warningPrinted) {
		warningPrinted = true;
		logPrintf("WARNING: glLineStipple is not supported\n");
	}
}
OPENGL_API void WINAPI glLineWidth( GLfloat width )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_LINE_WIDTH; e.f[0] = width;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	D3DState.PolygonState.lineWidth = width;
	// D3D9 does not support line widths other than 1.0
}
OPENGL_API void WINAPI glShadeModel( GLenum mode )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_SHADE_MODEL; e.e[0] = mode;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	const DWORD dmode = (mode == GL_FLAT) ? D3DSHADE_FLAT : D3DSHADE_GOURAUD;

	if (dmode != D3DState.LightingState.shadeMode) {
		D3DState.LightingState.shadeMode = dmode;
		D3DState_SetRenderState( D3DRS_SHADEMODE, dmode );
	}
}
OPENGL_API void WINAPI glPointSize( GLfloat size )
{
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_POINT_SIZE; e.f[0] = size;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	size = QINDIEGL_MAX( QINDIEGL_MIN( size, D3DGlobal.hD3DCaps.MaxPointSize ), 1.0f );
	if (D3DState.PointState.pointSize != size) {
		D3DState.PointState.pointSize = size;
		D3DState_SetRenderState( D3DRS_POINTSIZE, UTIL_FloatToDword(size) );
	}
}
static bool D3DAccum_EnsureBuffer()
{
	int w = D3DGlobal.hCurrentMode.Width;
	int h = D3DGlobal.hCurrentMode.Height;
	if (D3DGlobal.accumBuffer.buffer && D3DGlobal.accumBuffer.width == w && D3DGlobal.accumBuffer.height == h)
		return true;
	if (D3DGlobal.accumBuffer.buffer)
		free(D3DGlobal.accumBuffer.buffer);
	D3DGlobal.accumBuffer.buffer = (GLfloat*)calloc(w * h * 4, sizeof(GLfloat));
	if (!D3DGlobal.accumBuffer.buffer) return false;
	D3DGlobal.accumBuffer.width = w;
	D3DGlobal.accumBuffer.height = h;
	return true;
}

static bool D3DAccum_ReadFramebuffer( GLfloat *tempBuf, int w, int h )
{
	if (!D3DGlobal.pDevice) return false;
	HRESULT hr;
	LPDIRECT3DSURFACE9 lpRT = nullptr;
	hr = D3DGlobal.pDevice->GetRenderTarget(0, &lpRT);
	if (FAILED(hr)) return false;

	D3DSURFACE_DESC desc;
	lpRT->GetDesc(&desc);

	LPDIRECT3DSURFACE9 lpOff = nullptr;
	hr = D3DGlobal.pDevice->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &lpOff, nullptr);
	if (FAILED(hr)) { lpRT->Release(); return false; }

	hr = D3DGlobal.pDevice->GetRenderTargetData(lpRT, lpOff);
	lpRT->Release();
	if (FAILED(hr)) { lpOff->Release(); return false; }

	D3DLOCKED_RECT lr;
	hr = lpOff->LockRect(&lr, nullptr, D3DLOCK_READONLY);
	if (FAILED(hr)) { lpOff->Release(); return false; }

	for (int y = 0; y < h; ++y) {
		const BYTE *row = (const BYTE*)lr.pBits + y * lr.Pitch;
		for (int x = 0; x < w; ++x) {
			// Assume A8R8G8B8 or X8R8G8B8 format
			BYTE b = row[x * 4 + 0];
			BYTE g = row[x * 4 + 1];
			BYTE r = row[x * 4 + 2];
			BYTE a = row[x * 4 + 3];
			int idx = (y * w + x) * 4;
			tempBuf[idx + 0] = r / 255.0f;
			tempBuf[idx + 1] = g / 255.0f;
			tempBuf[idx + 2] = b / 255.0f;
			tempBuf[idx + 3] = a / 255.0f;
		}
	}
	lpOff->UnlockRect();
	lpOff->Release();
	return true;
}

static bool D3DAccum_WriteFramebuffer( const GLfloat *accumBuf, int w, int h, GLfloat value )
{
	if (!D3DGlobal.pDevice) return false;
	HRESULT hr;
	LPDIRECT3DSURFACE9 lpRT = nullptr;
	hr = D3DGlobal.pDevice->GetRenderTarget(0, &lpRT);
	if (FAILED(hr)) return false;

	D3DSURFACE_DESC desc;
	lpRT->GetDesc(&desc);

	LPDIRECT3DSURFACE9 lpOff = nullptr;
	hr = D3DGlobal.pDevice->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &lpOff, nullptr);
	if (FAILED(hr)) { lpRT->Release(); return false; }

	D3DLOCKED_RECT lr;
	hr = lpOff->LockRect(&lr, nullptr, 0);
	if (FAILED(hr)) { lpOff->Release(); lpRT->Release(); return false; }

	for (int y = 0; y < h; ++y) {
		BYTE *row = (BYTE*)lr.pBits + y * lr.Pitch;
		for (int x = 0; x < w; ++x) {
			int idx = (y * w + x) * 4;
			float r = accumBuf[idx + 0] * value;
			float g = accumBuf[idx + 1] * value;
			float b = accumBuf[idx + 2] * value;
			float a = accumBuf[idx + 3] * value;
			// Clamp to [0, 1]
			r = (r < 0.0f) ? 0.0f : (r > 1.0f) ? 1.0f : r;
			g = (g < 0.0f) ? 0.0f : (g > 1.0f) ? 1.0f : g;
			b = (b < 0.0f) ? 0.0f : (b > 1.0f) ? 1.0f : b;
			a = (a < 0.0f) ? 0.0f : (a > 1.0f) ? 1.0f : a;
			row[x * 4 + 0] = (BYTE)(b * 255.0f);
			row[x * 4 + 1] = (BYTE)(g * 255.0f);
			row[x * 4 + 2] = (BYTE)(r * 255.0f);
			row[x * 4 + 3] = (BYTE)(a * 255.0f);
		}
	}
	lpOff->UnlockRect();

	hr = D3DGlobal.pDevice->UpdateSurface(lpOff, nullptr, lpRT, nullptr);
	lpOff->Release();
	lpRT->Release();
	return SUCCEEDED(hr);
}

OPENGL_API void WINAPI glAccum( GLenum op, GLfloat value )
{
	if (!D3DGlobal.pDevice) return;
	if (!D3DAccum_EnsureBuffer()) return;

	int w = D3DGlobal.accumBuffer.width;
	int h = D3DGlobal.accumBuffer.height;
	GLfloat *buf = D3DGlobal.accumBuffer.buffer;
	int total = w * h * 4;

	switch (op) {
	case GL_ACCUM: {
		// accumBuffer += value * framebuffer
		GLfloat *tempBuf = (GLfloat*)malloc(total * sizeof(GLfloat));
		if (!tempBuf) return;
		if (D3DAccum_ReadFramebuffer(tempBuf, w, h)) {
			for (int i = 0; i < total; ++i)
				buf[i] += value * tempBuf[i];
		}
		free(tempBuf);
		break;
	}
	case GL_LOAD: {
		// accumBuffer = value * framebuffer
		GLfloat *tempBuf = (GLfloat*)malloc(total * sizeof(GLfloat));
		if (!tempBuf) return;
		if (D3DAccum_ReadFramebuffer(tempBuf, w, h)) {
			for (int i = 0; i < total; ++i)
				buf[i] = value * tempBuf[i];
		}
		free(tempBuf);
		break;
	}
	case GL_ADD:
		for (int i = 0; i < total; ++i)
			buf[i] += value;
		break;
	case GL_MULT:
		for (int i = 0; i < total; ++i)
			buf[i] *= value;
		break;
	case GL_RETURN:
		D3DState_AssureBeginScene();
		D3DAccum_WriteFramebuffer(buf, w, h, value);
		break;
	default:
		D3DGlobal.lastError = E_INVALIDARG;
		break;
	}
}
OPENGL_API void WINAPI glFlush()
{
	tracePrintf("glFlush()\n");
	// ignore
}
OPENGL_API void WINAPI glFinish()
{
	tracePrintf("glFinish()\n");
	// we force a Present in our SwapBuffers function so this is unneeded
}
static int s_viewportLogCount = 0;
OPENGL_API void WINAPI glViewport( GLint x, GLint y, GLsizei width, GLsizei height )
{
	tracePrintf("glViewport(%d, %d, %d, %d)\n", x, y, width, height);
	if (s_viewportLogCount < 200) {
		logPrintf("glViewport(%d, %d, %d, %d) [bb=%ux%u borderless=%d]\n",
		          x, y, width, height,
		          D3DGlobal.hCurrentMode.Width, D3DGlobal.hCurrentMode.Height,
		          D3DGlobal.settings.borderlessFullscreen);
		s_viewportLogCount++;
	}
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_VIEWPORT; e.i[0] = x; e.i[1] = y; e.i[2] = width; e.i[3] = height;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	// Borderless fullscreen: override any viewport smaller than the backbuffer.
	// KotOR's GUI system (AurGUISetupViewport) renders panels in a centered sub-
	// viewport (e.g. 800x600 centered on 3440x1440).  We expand these to fill
	// the full backbuffer so the GUI scales to the desktop resolution.
#if 0 // DISABLED — viewport override doesn't fix HUD layout; needs different approach
	if (D3DGlobal.settings.borderlessFullscreen && width > 0 && height > 0 &&
	    D3DGlobal.hCurrentMode.Width > 0 && D3DGlobal.hCurrentMode.Height > 0 &&
	    ((DWORD)width < D3DGlobal.hCurrentMode.Width || (DWORD)height < D3DGlobal.hCurrentMode.Height))
	{
		// Match two patterns:
		// a) origin viewport: glViewport(0, 0, smallW, smallH)
		// b) centered viewport: glViewport(cx, cy, w, h) where 2*cx+w==bbW && 2*cy+h==bbH
		bool atOrigin  = (x == 0 && y == 0);
		bool isCentered = (x > 0 && y >= 0 &&
		                   (DWORD)(2 * x + width) == D3DGlobal.hCurrentMode.Width &&
		                   (DWORD)(2 * y + height) == D3DGlobal.hCurrentMode.Height);
		if (atOrigin || isCentered) {
			static int s_overrideLog = 0;
			if (s_overrideLog < 20) {
				logPrintf("glViewport: borderless override (%d,%d,%d,%d) -> (0,0,%u,%u)\n",
				          x, y, width, height,
				          D3DGlobal.hCurrentMode.Width, D3DGlobal.hCurrentMode.Height);
				s_overrideLog++;
			}
			x = 0;
			y = 0;
			width  = (GLsizei)D3DGlobal.hCurrentMode.Width;
			height = (GLsizei)D3DGlobal.hCurrentMode.Height;
		}
	}
#endif
	// translate from OpenGL bottom-left to D3D top-left
	y = D3DGlobal.hCurrentMode.Height - (height + y);

	// the 2D half-pixel offset depends on the viewport size
	if (D3DState.viewport.Width != (DWORD)width || D3DState.viewport.Height != (DWORD)height)
		D3DState.projectionMatrixModified = TRUE;
	D3DState.viewport.X = x;
	D3DState.viewport.Y = y;
	D3DState.viewport.Width = width;
	D3DState.viewport.Height = height;
	if (!D3DGlobal.initialized) {
		D3DGlobal.lastError = E_FAIL;
		return;
	}
	HRESULT hr = D3DGlobal.pDevice->SetViewport(&D3DState.viewport);
	if (FAILED(hr)) D3DGlobal.lastError = hr;
}
static int s_scissorLogCount = 0;
OPENGL_API void WINAPI glScissor( GLint x, GLint y, GLsizei width, GLsizei height )
{
	if (s_scissorLogCount < 50 && D3DGlobal.settings.borderlessFullscreen) {
		logPrintf("glScissor(%d, %d, %d, %d) [bb=%ux%u]\n", x, y, width, height,
		          D3DGlobal.hCurrentMode.Width, D3DGlobal.hCurrentMode.Height);
		s_scissorLogCount++;
	}
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_SCISSOR; e.i[0] = x; e.i[1] = y; e.i[2] = width; e.i[3] = height;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	// Borderless fullscreen: expand centered/origin scissor rects to full backbuffer
#if 0 // DISABLED — scissor override disabled along with viewport override
	if (D3DGlobal.settings.borderlessFullscreen && width > 0 && height > 0 &&
	    D3DGlobal.hCurrentMode.Width > 0 && D3DGlobal.hCurrentMode.Height > 0 &&
	    ((DWORD)width < D3DGlobal.hCurrentMode.Width || (DWORD)height < D3DGlobal.hCurrentMode.Height))
	{
		bool atOrigin   = (x == 0 && y == 0);
		bool isCentered = (x > 0 && y >= 0 &&
		                   (DWORD)(2 * x + width) == D3DGlobal.hCurrentMode.Width &&
		                   (DWORD)(2 * y + height) == D3DGlobal.hCurrentMode.Height);
		if (atOrigin || isCentered) {
			x = 0; y = 0;
			width  = (GLsizei)D3DGlobal.hCurrentMode.Width;
			height = (GLsizei)D3DGlobal.hCurrentMode.Height;
		}
	}
#endif
	// translate from OpenGL bottom-left to D3D top-left
	y = D3DGlobal.hCurrentMode.Height - (height + y);

	D3DState.ScissorState.scissorRect.left = x;
	D3DState.ScissorState.scissorRect.right = x + width;
	D3DState.ScissorState.scissorRect.top = y;
	D3DState.ScissorState.scissorRect.bottom = y + height;
	if (!D3DGlobal.initialized) {
		D3DGlobal.lastError = E_FAIL;
		return;
	}
	HRESULT hr = D3DGlobal.pDevice->SetScissorRect(&D3DState.ScissorState.scissorRect);
	if (FAILED(hr)) D3DGlobal.lastError = hr;
}
OPENGL_API void WINAPI glDebugEntry( DWORD, DWORD )
{
	//what the hell is that?
}
