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
#ifndef QINDIEGL_D3D_LISTS_H
#define QINDIEGL_D3D_LISTS_H

// Display list command types
enum D3DListCmd
{
	DL_CMD_BEGIN = 0,
	DL_CMD_END,
	DL_CMD_VERTEX2F,
	DL_CMD_VERTEX3F,
	DL_CMD_VERTEX4F,
	DL_CMD_NORMAL3F,
	DL_CMD_COLOR4F,
	DL_CMD_TEXCOORD4F,
	DL_CMD_MULTITEXCOORD4F,
	DL_CMD_ENABLE,
	DL_CMD_DISABLE,
	DL_CMD_BIND_TEXTURE,
	DL_CMD_TEX_ENVF,
	DL_CMD_TEX_ENVI,
	DL_CMD_TEX_PARAMETERF,
	DL_CMD_TEX_PARAMETERI,
	DL_CMD_MATRIX_MODE,
	DL_CMD_LOAD_IDENTITY,
	DL_CMD_LOAD_MATRIXF,
	DL_CMD_MULT_MATRIXF,
	DL_CMD_PUSH_MATRIX,
	DL_CMD_POP_MATRIX,
	DL_CMD_TRANSLATEF,
	DL_CMD_ROTATEF,
	DL_CMD_SCALEF,
	DL_CMD_ORTHO,
	DL_CMD_FRUSTUM,
	DL_CMD_CLEAR,
	DL_CMD_CLEAR_COLOR,
	DL_CMD_CLEAR_DEPTH,
	DL_CMD_DEPTH_FUNC,
	DL_CMD_DEPTH_MASK,
	DL_CMD_BLEND_FUNC,
	DL_CMD_ALPHA_FUNC,
	DL_CMD_SHADE_MODEL,
	DL_CMD_CULL_FACE,
	DL_CMD_FRONT_FACE,
	DL_CMD_POLYGON_MODE,
	DL_CMD_POLYGON_OFFSET,
	DL_CMD_LIGHTFV,
	DL_CMD_LIGHTF,
	DL_CMD_LIGHT_MODELFV,
	DL_CMD_LIGHT_MODELF,
	DL_CMD_MATERIALFV,
	DL_CMD_MATERIALF,
	DL_CMD_COLOR_MATERIAL,
	DL_CMD_VIEWPORT,
	DL_CMD_SCISSOR,
	DL_CMD_LINE_WIDTH,
	DL_CMD_POINT_SIZE,
	DL_CMD_STENCIL_FUNC,
	DL_CMD_STENCIL_OP,
	DL_CMD_STENCIL_MASK,
	DL_CMD_COLOR_MASK,
	DL_CMD_FOGF,
	DL_CMD_FOGFV,
	DL_CMD_FOGI,
	DL_CMD_CLIP_PLANE,
	DL_CMD_TEX_GENI,
	DL_CMD_TEX_GENFV,
	DL_CMD_PUSH_ATTRIB,
	DL_CMD_POP_ATTRIB,
	DL_CMD_SECONDARY_COLOR3F,
	DL_CMD_ACTIVE_TEXTURE,
	DL_CMD_CALL_LIST,
	DL_CMD_DEPTH_RANGE,
	DL_CMD_DRAW_ARRAYS,
	DL_CMD_RECTF,
};

// Single command entry with data
struct D3DListEntry
{
	D3DListCmd cmd;
	union {
		GLenum e[4];
		GLfloat f[16];
		GLint i[4];
		GLuint ui[4];
		GLbitfield bits;
		struct { GLenum target; GLuint id; } bind;
		struct { GLenum mode; GLint first; GLsizei count; } drawArrays;
	};
};

// A display list
struct D3DDisplayList
{
	D3DListEntry *entries;
	int count;
	int capacity;
	bool valid;
};

// Maximum number of display lists
#define IMPL_MAX_DISPLAY_LISTS 16384

// Display list manager
class D3DListManager
{
public:
	D3DListManager();
	~D3DListManager();
	
	GLuint GenLists( GLsizei range );
	void DeleteLists( GLuint list, GLsizei range );
	GLboolean IsList( GLuint list );
	void NewList( GLuint list, GLenum mode );
	void EndList();
	void CallList( GLuint list );
	void CallLists( GLsizei n, GLenum type, const GLvoid *lists );
	void SetListBase( GLuint base ) { m_listBase = base; }
	GLuint GetListBase() const { return m_listBase; }
	
	bool IsRecording() const { return m_recording; }
	bool IsExecuting() const { return m_executing > 0; }
	GLenum GetRecordMode() const { return m_recordMode; }
	void AddCommand( const D3DListEntry &entry );

private:
	void ExecuteList( const D3DDisplayList *list );
	void EnsureCapacity( D3DDisplayList *list );
	
	D3DDisplayList *m_lists;
	int m_maxLists;
	GLuint m_listBase;
	GLuint m_currentList;
	GLenum m_recordMode;
	bool m_recording;
	int m_executing;
	GLuint m_nextFreeId;
};

extern D3DListManager *g_pListManager;

// Helper to check if we should record instead of execute
inline bool D3DList_IsRecording()
{
	return g_pListManager && g_pListManager->IsRecording() && !g_pListManager->IsExecuting();
}

// Helper to check if we should also execute (GL_COMPILE_AND_EXECUTE)
inline bool D3DList_ShouldExecute()
{
	return !g_pListManager || !g_pListManager->IsRecording() || g_pListManager->GetRecordMode() == GL_COMPILE_AND_EXECUTE;
}

#endif //QINDIEGL_D3D_LISTS_H
