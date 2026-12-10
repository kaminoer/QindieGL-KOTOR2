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
// Stencil buffer functions
//----------------------------------------------------------------------------------
// It also implements EXT_stencil_two_side extension for single-pass shadow volumes
// This is not actually correct, because in GL, ref and write mask are also separate
// TODO: test two-side stenciling!
//==================================================================================

OPENGL_API void WINAPI glStencilMask( GLuint mask )
{
	tracePrintf("glStencilMask(0x%x)\n", mask);
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_STENCIL_MASK; e.ui[0] = mask;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	if (D3DState.StencilBufferState.stencilWriteMask != mask) {
		D3DState.StencilBufferState.stencilWriteMask = mask;
		D3DState_SetRenderState( D3DRS_STENCILWRITEMASK, mask );
	}
}

OPENGL_API void WINAPI glStencilFunc( GLenum func, GLint ref, GLuint mask )
{
	tracePrintf("glStencilFunc(0x%x, %d, 0x%x)\n", func, ref, mask);
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_STENCIL_FUNC; e.e[0] = func; e.i[1] = ref; e.ui[2] = mask;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	DWORD dfunc = UTIL_GLtoD3DCmpFunc(func);
	if (!D3DState.EnableState.twoSideStencilEnabled || D3DState.StencilBufferState.activeStencilFace == GL_CW) {
		if (dfunc != D3DState.StencilBufferState.stencilTestFunc) {
			D3DState.StencilBufferState.stencilTestFunc = dfunc;
			D3DState_SetRenderState( D3DRS_STENCILFUNC, dfunc );
		}
	} else {
		if (dfunc != D3DState.StencilBufferState.stencilTestFuncCCW) {
			D3DState.StencilBufferState.stencilTestFuncCCW = dfunc;
			D3DState_SetRenderState( D3DRS_CCW_STENCILFUNC, dfunc );
		}
	}

	if (mask != D3DState.StencilBufferState.stencilTestMask) {
		D3DState.StencilBufferState.stencilTestMask = mask;
		D3DState_SetRenderState( D3DRS_STENCILMASK, mask );
	}
	DWORD dref = (DWORD)ref;
	if (dref != D3DState.StencilBufferState.stencilTestReference) {
		D3DState.StencilBufferState.stencilTestReference = dref;
		D3DState_SetRenderState( D3DRS_STENCILREF, dref );
	}
}

OPENGL_API void WINAPI glStencilOp( GLenum fail, GLenum zfail, GLenum zpass )
{
	tracePrintf("glStencilOp(0x%x, 0x%x, 0x%x)\n", fail, zfail, zpass);
	if (D3DList_IsRecording()) {
		D3DListEntry e; e.cmd = DL_CMD_STENCIL_OP; e.e[0] = fail; e.e[1] = zfail; e.e[2] = zpass;
		g_pListManager->AddCommand(e);
		if (!D3DList_ShouldExecute()) return;
	}
	DWORD dfunc;
	if (!D3DState.EnableState.twoSideStencilEnabled || D3DState.StencilBufferState.activeStencilFace == GL_CW) {
		dfunc = UTIL_GLtoD3DStencilFunc(fail);
		if (dfunc != D3DState.StencilBufferState.stencilTestFailFunc) {
			D3DState.StencilBufferState.stencilTestFailFunc = dfunc;
			D3DState_SetRenderState( D3DRS_STENCILFAIL, dfunc );
		}
		dfunc = UTIL_GLtoD3DStencilFunc(zfail);
		if (dfunc != D3DState.StencilBufferState.stencilTestZFailFunc) {
			D3DState.StencilBufferState.stencilTestZFailFunc = dfunc;
			D3DState_SetRenderState( D3DRS_STENCILZFAIL, dfunc );
		}
		dfunc = UTIL_GLtoD3DStencilFunc(zpass);
		if (dfunc != D3DState.StencilBufferState.stencilTestPassFunc) {
			D3DState.StencilBufferState.stencilTestPassFunc = dfunc;
			D3DState_SetRenderState( D3DRS_STENCILPASS, dfunc );
		}
	} else {
		dfunc = UTIL_GLtoD3DStencilFunc(fail);
		if (dfunc != D3DState.StencilBufferState.stencilTestFuncCCW) {
			D3DState.StencilBufferState.stencilTestFuncCCW = dfunc;
			D3DState_SetRenderState( D3DRS_CCW_STENCILFAIL, dfunc );
		}
		dfunc = UTIL_GLtoD3DStencilFunc(zfail);
		if (dfunc != D3DState.StencilBufferState.stencilTestZFailFuncCCW) {
			D3DState.StencilBufferState.stencilTestZFailFuncCCW = dfunc;
			D3DState_SetRenderState( D3DRS_CCW_STENCILZFAIL, dfunc );
		}
		dfunc = UTIL_GLtoD3DStencilFunc(zpass);
		if (dfunc != D3DState.StencilBufferState.stencilTestPassFuncCCW) {
			D3DState.StencilBufferState.stencilTestPassFuncCCW = dfunc;
			D3DState_SetRenderState( D3DRS_CCW_STENCILPASS, dfunc );
		}
	}
}

OPENGL_API void WINAPI glActiveStencilFace( GLenum face )
{
	if (face == GL_FRONT)
		D3DState.StencilBufferState.activeStencilFace = (D3DState.PolygonState.frontFace == GL_CW) ? GL_CW : GL_CCW;
	else
		D3DState.StencilBufferState.activeStencilFace = (D3DState.PolygonState.frontFace == GL_CW) ? GL_CCW : GL_CW;
}
